"""Offline checks for the launch plans and source manifest, using no GPUs or model files."""

from argparse import Namespace
import hashlib
import struct
from unittest import mock
import m31
from pathlib import Path
import tempfile
import unittest

import launch
import weights


def config(model, role):
    return Namespace(model=model, role=role, root=Path("/example/data"), build=Path("/example/build"),
                     rocm=Path("/opt/rocm"), rail="rdma0", nic="eth0", local="fe80::1", peer="fe80::2")


class TestManifests(unittest.TestCase):
    def test_digest_formats(self):
        with tempfile.TemporaryDirectory() as folder:
            f = Path(folder) / "toy"
            f.write_bytes(b"abc")
            weights.verify(f, {"size": 3, "git_blob": "f2ba8f84ab5c1bce84a7b441cb1959cfc7093b7f"})
            item = {"size": 3, "sha256": hashlib.sha256(f.read_bytes()).hexdigest()}
            weights.verify(f, item)
            f.write_bytes(b"abd")
            with self.assertRaises(ValueError):
                weights.verify(f, item)
            f.unlink()
            with self.assertRaises(ValueError):
                weights.verify(f, item)

    def test_invalid_filenames(self):
        for name in ("..", "../outside", "repo//file", "/root", "file\n", "--token"):
            with self.assertRaises(ValueError):
                weights.relative(name)

    def test_all_entries(self):
        folder = Path("/data")
        for name in weights.models():
            files = list(weights.entries(name, folder))
            self.assertTrue(files)
            self.assertTrue(all(path.is_relative_to(folder / "large") for _, path, _ in files))
            self.assertTrue(all(item.is_relative_to(folder) for item in weights.paths(name, folder).values()))

    def test_glimmer_uses_folders(self):
        root = Path("/data")
        paths = weights.paths("muse-glimmer-15-30b", root)
        self.assertEqual(paths["model"], root / "large/muse/INT4")
        self.assertEqual(paths["draft"], root / "large/muse/assistant")

    def test_writable_directory(self):
        with tempfile.TemporaryDirectory() as folder:
            p = Path(folder)
            p.chmod(0o755)
            with self.assertRaises(ValueError):
                launch.prepare_sockets(p)
            p.chmod(0o700)
            self.assertEqual(len(launch.prepare_sockets(p)), 2)


class TestM31(unittest.TestCase):
    def test_metadata_entry(self):
        data = struct.pack("<4sIQQ", b"GGUF", 3, 0, 58) + b"opaque metadata"
        out = m31.add_flags(data)
        self.assertEqual(len(out), len(data)+298)
        self.assertEqual(struct.unpack_from("<4sIQQ", out), (b"GGUF", 3, 0, 59))
        self.assertEqual(out[24:len(data)], data[24:])
        entry = out[len(data):]
        self.assertEqual(struct.unpack_from("<Q", entry)[0], len(m31.KEY))
        self.assertEqual(entry[8:8+len(m31.KEY)], m31.KEY)
        self.assertEqual(struct.unpack_from("<IIQ60I", entry, 8+len(m31.KEY)), (9, 4, 60) + (1,)*60)
        for bad in [out, b"", data[:8]+struct.pack("<Q", 1)+data[16:], data[5:]]:
            with self.assertRaises(ValueError):
                m31.add_flags(bad)

    def test_m31_shards(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            data = struct.pack("<4sIQQ", b"GGUF", 3, 0, 58) + bytes(8243332-24)
            digest = hashlib.sha256(data).hexdigest()
            converted = hashlib.sha256(m31.add_flags(data)).hexdigest()
            records = list(weights.entries(m31.MODEL, root, "target-only"))
            for k, (_, path, item) in enumerate(records):
                path.parent.mkdir(parents=True, exist_ok=True)
                payload = bytes([k]) if k else data
                path.write_bytes(payload)
                item.update(size=len(payload), sha256=hashlib.sha256(payload).hexdigest())
            with mock.patch.object(weights, "entries", return_value=records), \
                    mock.patch.object(m31, "SOURCE", digest), mock.patch.object(m31, "OUTPUT", converted):
                out = m31.prepare(root)
                self.assertEqual(out, m31.prepare(root))
                self.assertEqual(records[0][1].read_bytes(), data)
                self.assertEqual(out.read_bytes(), m31.add_flags(data))
                for _, f, item in records[1:]:
                    self.assertTrue((out.parent / f.name).samefile(f))
                second = out.parent / records[1][1].name
                second.unlink()
                second.symlink_to(records[1][1])
                with self.assertRaises(ValueError):
                    m31.prepare(root)
                out.write_bytes(b"bad")
                with self.assertRaises(ValueError):
                    m31.prepare(root)
                self.assertEqual(out.read_bytes(), b"bad")

    def test_coordinator_paths(self):
        for draft in (None, "dspark", "dflash2", "target-only"):
            args = config(m31.MODEL, "http")
            args.minimax_draft = draft
            root, _, cmd, _ = launch.resolve(args)
            self.assertEqual(Path(cmd[cmd.index("--model")+1]).parent, root / "derived/mx31")
            self.assertEqual(len(list(weights.entries(m31.MODEL, root, "target-only"))), 5)


class TestRoles(unittest.TestCase):
    def test_endpoints(self):
        self.assertEqual(launch.endpoints("lan", "fe80::01", "fe80::2"), "lan fe80::1 fe80::2")
        for pair in [("fe80::1", "fe80::1"), ("fe80::1%lan", "fe80::2"), ("::1", "::2"), ("", "fe80::2")]:
            with self.assertRaises(ValueError):
                launch.endpoints("lan", *pair)

    def test_all_roles(self):
        for name in weights.models():
            if not (weights.MODELS / name / "preset.json").exists():
                with self.assertRaises(ValueError):
                    launch.profile(name)
                continue
            spec = launch.profile(name)
            for role in spec["processes"]:
                with self.subTest(model=name, role=role):
                    root, engine, cmd, env = launch.resolve(config(name, role))
                    self.assertTrue(Path(cmd[0]).is_absolute())
                    self.assertNotIn("{", " ".join(cmd + list(env.values())))
                    self.assertIn("127.0.0.1", cmd)
                    self.assertNotIn("0.0.0.0", cmd)
                    if role in ("rank0", "rank1", "http"):
                        self.assertEqual(cmd[cmd.index("--model") + 1], str(weights.paths(name, root)["model"]))
                    if role.startswith("rpc"):
                        self.assertTrue(engine.startswith("llama-"))
                        self.assertEqual(env["MS_PAIR_ROLE"], "local" if role == "rpc0" else "remote")

    def test_special_inputs(self):
        for name, role, fragment in [
            ("qwen4-35b-a3b", "rank1", weights.DB4),
            (weights.FAST, "rank0", "derived/fast/"),
            ("qwen35-397b-a17b", "http", weights.Q397)
        ]:
            _, _, cmd, env = launch.resolve(config(name, role))
            self.assertIn(fragment, " ".join(cmd + list(env.values())))
        _, _, _, env = launch.resolve(config("qwen4-35b-a3b-uncensored", "rank1"))
        self.assertNotIn("GUFO_MS_TP_TOOL42", env)

    def test_dense_checksum(self):
        with tempfile.TemporaryDirectory() as tmp:
            x = Path(tmp) / "a"
            y = Path(tmp) / "link"
            x.write_bytes(b"overlay")
            y.symlink_to(x)
            h = hashlib.sha256(x.read_bytes()).hexdigest()
            launch.verify_dense(x, 7, h)
            for path, n, sha in [(x, 6, h), (x, 7, "0"*64), (y, 7, h), (Path(tmp)/"absent", 1, h)]:
                with self.assertRaises(ValueError):
                    launch.verify_dense(path, n, sha)

    def test_q397_weights(self):
        import q397_draft
        name = "qwen35-397b-a17b"
        root = Path("/example/data")
        self.assertEqual(weights.manifest(name), weights.manifest(name, q397_draft="q4_k_m"))
        for kind, expected in (("q4_k_m", q397_draft.DRAFT), ("q8_0", q397_draft.Q8_DRAFT)):
            items = list(weights.entries(name, root, q397_draft=kind))
            self.assertEqual(len(items), 6)
            _, path, item = next(i for i in items if i[1].name.endswith(expected[0].split("/")[-1]))
            self.assertEqual((str(path.relative_to(root)), item["size"], item["sha256"]), expected)
        self.assertEqual(q397_draft.Q8_EXPECTED, launch.Q8_DRAFT[1])
        self.assertEqual(len(list(weights.entries(name, root, q397_draft="target-only"))), 5)
        self.assertNotIn("draft", weights.paths(name, root, q397_draft="target-only"))
        for mod, draft in ((name, "unknown"), ("minimax-m31-flash", "q8_0")):
            with self.assertRaises(ValueError):
                weights.manifest(mod, q397_draft=draft)

    def test_q397_variants(self):
        name = "qwen35-397b-a17b"
        original = launch.resolve(config(name, "http"))
        for draft in (None, "q4_k_m", "q8_0"):
            for router in (None, "bf16"):
                q = config(name, "http")
                q.q397_draft, q.q397_router = draft, router
                root, _, argv, env = launch.resolve(q)
                actual = argv[argv.index("--spec-draft-model") + 1]
                target = "q397-q8-draft.gguf" if draft == "q8_0" else "q397-standalone.gguf"
                self.assertEqual(actual, str(root / "derived" / target))
                self.assertEqual("STRIX_Q397_ROUTER" in env, bool(router))
                self.assertEqual("GGML_MS_ALIAS106" in env, bool(router or draft))
                if router:
                    self.assertEqual(env["STRIX_Q397_ROUTER"], str(root / "derived/q397-router.gguf"))
                if draft != "q8_0":
                    self.assertEqual(original[2], argv)
                q.q397_dense = "q4_0"
                self.assertIn("STRIX_Q397_DENSE", launch.resolve(q)[3])

    def test_invalid_q397_variants(self):
        name = "qwen35-397b-a17b"
        for mod, role, draft, router, graphs in [
            (name, "http", "q8", None, None), (name, "http", None, "fp16", None),
            (name, "http", "q4_k_m", None, "shared"), (name, "http", None, "bf16", "per-width"),
            (name, "rpc0", "q8_0", None, None), (name, "rpc1", None, "bf16", None),
            ("minimax-m31-flash", "http", "q8_0", None, None),
        ]:
            q = config(mod, role)
            q.q397_draft, q.q397_router, q.experimental_graphs = draft, router, graphs
            with self.assertRaises(ValueError):
                launch.resolve(q)

    def test_q397_dense(self):
        name = "qwen35-397b-a17b"
        q = config(name, "http")
        default = launch.resolve(q)
        self.assertNotIn("STRIX_Q397_DENSE", default[3])
        self.assertNotIn("GGML_MS_ALIAS106", default[3])
        for kind in ("reference", "q4_0", "q5_0"):
            for scope in ([None] if kind == "reference" else [None, "all", "mixer", "mixed"]):
                q.q397_dense, q.q397_scope = kind, scope
                root, runtime, argv, env = launch.resolve(q)
                self.assertEqual(default[:3], (root, runtime, argv))
                self.assertEqual(env["GGML_MS_ALIAS106"], "1")
                if kind != "reference":
                    self.assertEqual(env["STRIX_Q397_DENSE"], str(root / "derived" / f"q397-{kind}.gguf"))
                    self.assertEqual(env["STRIX_Q397_SCOPE"], scope or "all")
                else:
                    self.assertNotIn("STRIX_Q397_DENSE", env)
        for mod, rank, kind, scope, policy in [
            (name, "rpc0", "q5_0", None, None), (name, "http", "q5", None, None),
            (name, "http", None, "mixed", None), (name, "http", "reference", "mixer", None),
            (name, "http", "q5_0", "mixer", "shared"), (name, "http", "q4_0", "other", None),
            ("minimax-m31-flash", "http", "q5_0", None, None),
        ]:
            q = config(mod, rank)
            q.q397_dense, q.q397_scope, q.experimental_graphs = kind, scope, policy
            with self.assertRaises(ValueError):
                launch.resolve(q)

    def test_minimax_graphs(self):
        name = "minimax-m31-flash"
        p = config(name, "http")
        default = launch.resolve(p)
        for k in (1, 2, 3, 4, 5, 6):
            p.minimax_dspark_width = k
            _, _, cmd, env = launch.resolve(p)
            self.assertEqual(cmd[cmd.index("--spec-draft-n-max") + 1], str(k))
            self.assertNotIn("--spec-draft-p-min", cmd)
            if k == 2:
                self.assertEqual(default, launch.resolve(p))
        p.minimax_dspark_width = None
        for mode in ("shared", "per-width"):
            p.minimax_graphs = mode
            _, _, cmd, env = launch.resolve(p)
            self.assertEqual(cmd[cmd.index("--spec-draft-n-max") + 1], "4")
            self.assertEqual(cmd[-2:], ["--spec-draft-p-min", "0.45"])
            self.assertEqual(env["GGML_MS_TIME118"], "1")
            for flag in ("GGML_MS_BANK126", "GGML_MS_WIDTH167"):
                self.assertEqual(env.get(flag), "1" if mode == "per-width" else None)
        for model, role, draft, n in [(name, "http", "target-only", None),
                                      (name, "http", "dflash2", None),
                                      (name, "http", None, 2),
                                      (name, "rpc0", None, None),
                                      ("qwen35-397b-a17b", "http", None, None)]:
            p = config(model, role)
            p.minimax_graphs, p.minimax_draft, p.minimax_dspark_width = "shared", draft, n
            with self.assertRaises(ValueError):
                launch.resolve(p)
        for width in (0, True, 7, "2"):
            p = config(name, "http")
            p.minimax_dspark_width = width
            with self.assertRaises(ValueError):
                launch.resolve(p)

    def test_minimax_target_only(self):
        name = "minimax-m31-flash"
        p = config(name, "http")
        default = launch.resolve(p)
        p.minimax_draft = "target-only"
        root, engine, cmd, env = launch.resolve(p)
        self.assertEqual((root, engine, env), (default[0], default[1], default[3]))
        self.assertEqual(cmd, default[2][:default[2].index("--spec-type")])
        self.assertFalse(any(x.startswith("--spec") for x in cmd))
        self.assertEqual(launch.source_selection(p), "target-only")
        self.assertEqual(len(list(weights.entries(name, root, launch.source_selection(p)))), 5)
        for role in ("rpc0", "rpc1"):
            r = config(name, role)
            expected = launch.resolve(r)
            r.minimax_draft = "target-only"
            self.assertEqual(expected, launch.resolve(r))
        other = config("qwen35-397b-a17b", "http")
        other.minimax_draft = "target-only"
        with self.assertRaises(ValueError):
            launch.resolve(other)

    def test_minimax_drafts(self):
        name = "minimax-m31-flash"
        p = config(name, "http")
        default = launch.resolve(p)
        for choice, n, folder in (("dspark", "2", "mx31dsp"), ("dflash2", "4", "mx31dfl")):
            p.minimax_draft = choice
            root, engine, cmd, env = launch.resolve(p)
            if choice == "dspark":
                self.assertEqual(default, (root, engine, cmd, env))
            self.assertEqual(cmd[cmd.index("--spec-draft-n-max") + 1], n)
            self.assertEqual(cmd[cmd.index("--spec-type") + 1], "draft-" + choice)
            path = Path(cmd[cmd.index("--spec-draft-model") + 1])
            self.assertEqual(path.parent.name, folder)
            self.assertEqual(path, weights.paths(name, root, choice)["draft"])
            self.assertIn(path, [f for _, f, _ in weights.entries(name, root, choice)])
            for role in ("rpc0", "rpc1"):
                rpc = config(name, role)
                rpc.minimax_draft = choice
                self.assertEqual(launch.resolve(rpc), launch.resolve(config(name, role)))
                selected = launch.source_selection(rpc)
                self.assertEqual(selected, "target-only")
                self.assertEqual(len(list(weights.entries(name, root, selected))), 5)
                self.assertEqual(set(weights.paths(name, root, selected)), {"model"})
            self.assertEqual(launch.source_selection(p), choice)
        other = config("qwen35-397b-a17b", "http")
        other.minimax_draft = "dflash2"
        with self.assertRaises(ValueError):
            launch.resolve(other)
        with self.assertRaises(ValueError):
            weights.manifest(name, "unknown")

    def test_transport_builds(self):
        for model in ["qwen4-35b-a3b", "qwen38-flash-next-q2", "qwen38-flash-next-q4",
                      "qwen4-35b-a3b-uncensored", "qwen38-27b", "muse-glimmer-15-30b"]:
            rx4 = model == "qwen4-35b-a3b" or model.startswith("qwen38-flash-next")
            for role in ["rank0", "rank1"]:
                _, _, argv, _ = launch.resolve(config(model, role))
                self.assertEqual(Path(argv[0]).parent.name, "gufo-rx4" if rx4 else "gufo")

    def test_dflash_experiment(self):
        args = config("qwen35-397b-a17b", "http")
        for mode, count in [(None, "3"), ("shared", "6"), ("per-width", "6")]:
            args.experimental_graphs = mode
            _, _, argv, env = launch.resolve(args)
            self.assertEqual(argv[argv.index("--spec-draft-n-max") + 1], count)
            self.assertEqual("GGML_MS_WIDTH167" in env, mode == "per-width")
            self.assertEqual("GGML_MS_DYN166" in env, mode is not None)
        for model, role in (("qwen35-397b-a17b", "rpc1"), ("minimax-m31-flash", "http"),
                            ("qwen4-35b-a3b", "rank0")):
            args = config(model, role)
            args.experimental_graphs = "per-width"
            with self.assertRaises(ValueError):
                launch.resolve(args)

    def test_glm_prefix_selects_only_the_glm_pair(self):
        for role in ("rank0", "rank1"):
            args = config("glm53-flash", role)
            expected = launch.resolve(args)
            self.assertNotIn("STRIX_GLM_PREFIX", expected[3])
            self.assertEqual(expected[2][expected[2].index("--port") + 1], "8080")
            for mode in range(6):
                args.experimental_glm_prefix = mode
                root, runtime, argv, env = launch.resolve(args)
                self.assertEqual(env.pop("STRIX_GLM_PREFIX"), str(mode))
                self.assertEqual(env.pop("GUFO_MS_TP_TIMING"), "1")
                p = argv.index("--port") + 1
                self.assertEqual(argv[p], "19561")
                argv[p] = "8080"
                self.assertEqual((root, runtime, argv, env), expected)
            for bad in (6, -1, "1", True):
                args.experimental_glm_prefix = bad
                with self.assertRaises(ValueError):
                    launch.resolve(args)
        for name in ("qwen4-35b-a3b", "qwen4-35b-a3b-uncensored", "qwen38-flash-next-q2"):
            args = config(name, "rank0")
            args.experimental_glm_prefix = 2
            with self.assertRaises(ValueError):
                launch.resolve(args)

    def test_glm_q6_selects_only_the_glm_pair(self):
        for role in ("rank0", "rank1"):
            args = config("glm53-flash", role)
            expected = launch.resolve(args)
            self.assertNotIn("STRIX_GLM_Q6_ROWS", expected[3])
            self.assertEqual(expected[2][expected[2].index("--port") + 1], "8080")
            for mode in range(4):
                args.experimental_glm_q6 = mode
                root, runtime, argv, env = launch.resolve(args)
                self.assertEqual(env.pop("STRIX_GLM_Q6_ROWS"), str(mode))
                self.assertEqual(env.pop("GUFO_MS_TP_TIMING"), "1")
                p = argv.index("--port") + 1
                self.assertEqual(argv[p], "19561")
                argv[p] = "8080"
                self.assertEqual((root, runtime, argv, env), expected)
            for bad in (4, -1, "1", True):
                args.experimental_glm_q6 = bad
                with self.assertRaises(ValueError):
                    launch.resolve(args)
            args.experimental_glm_q6 = 1
            args.experimental_glm_prefix = 0
            with self.assertRaises(ValueError):
                launch.resolve(args)
        for name in ("qwen4-35b-a3b", "qwen4-35b-a3b-uncensored", "qwen38-flash-next-q2"):
            args = config(name, "rank0")
            args.experimental_glm_q6 = 2
            with self.assertRaises(ValueError):
                launch.resolve(args)

    def test_prefetch_is_opt_in_and_limited_to_rx4(self):
        for role in ("rank0", "rank1"):
            p = config("qwen4-35b-a3b", role)
            expected = launch.resolve(p)
            self.assertNotIn("STRIX_Q4_PREFETCH", expected[3])
            for n in range(7):
                p.experimental_prefetch = n
                root, runtime, argv, env = launch.resolve(p)
                self.assertEqual(env.pop("STRIX_Q4_PREFETCH"), str(n))
                self.assertEqual((root, runtime, argv, env), expected)
            for bad in (7, -1, "1", True):
                p.experimental_prefetch = bad
                with self.assertRaises(ValueError):
                    launch.resolve(p)
        for name in ("qwen4-35b-a3b-uncensored", "qwen38-flash-next-q2", "qwen4-35b-a3b"):
            p = config(name, "rank0")
            p.experimental_prefetch = 2
            if name == "qwen4-35b-a3b":
                p.experimental_width = 100
            with self.assertRaises(ValueError):
                launch.resolve(p)

    def test_cover_is_opt_in_and_limited_to_rx4(self):
        for role in ("rank0", "rank1"):
            p = config("qwen4-35b-a3b", role)
            expected = launch.resolve(p)
            self.assertNotIn("STRIX_TP_COVER", expected[3])
            for n in range(7):
                p.experimental_cover = n
                root, runtime, argv, env = launch.resolve(p)
                self.assertEqual(env.pop("STRIX_TP_COVER"), str(n))
                i = argv.index("--port") + 1
                self.assertEqual(argv[i], "19561")
                argv[i] = "8080"
                self.assertEqual((root, runtime, argv, env), expected)
            for bad in (7, -1, "1", True):
                p.experimental_cover = bad
                with self.assertRaises(ValueError):
                    launch.resolve(p)
            p.experimental_cover = 2
            p.experimental_prefetch = 0
            with self.assertRaises(ValueError):
                launch.resolve(p)
        for name in ("qwen4-35b-a3b-uncensored", "qwen38-flash-next-q2", "qwen4-35b-a3b"):
            p = config(name, "rank0")
            p.experimental_cover = 2
            if name == "qwen4-35b-a3b":
                p.experimental_width = 100
            with self.assertRaises(ValueError):
                launch.resolve(p)

    def test_q8_rows_is_opt_in_and_limited_to_rx4(self):
        for role in ("rank0", "rank1"):
            p = config("qwen4-35b-a3b", role)
            expected = launch.resolve(p)
            self.assertNotIn("STRIX_Q8_ROWS", expected[3])
            for n in (0, 10, 11, 12):
                p.experimental_q8_rows = n
                root, runtime, argv, env = launch.resolve(p)
                self.assertEqual(env.pop("STRIX_Q8_ROWS"), str(n))
                i = argv.index("--port") + 1
                self.assertEqual(argv[i], "19561")
                argv[i] = "8080"
                self.assertEqual((root, runtime, argv, env), expected)
            for bad in (1, 7, 9, 13, -1, "10", True):
                p.experimental_q8_rows = bad
                with self.assertRaises(ValueError):
                    launch.resolve(p)
            p.experimental_q8_rows = 10
            p.experimental_cover = 0
            with self.assertRaises(ValueError):
                launch.resolve(p)
            p.experimental_cover = None
            p.experimental_prefetch = 0
            with self.assertRaises(ValueError):
                launch.resolve(p)
        for name in ("qwen4-35b-a3b-uncensored", "qwen38-flash-next-q2", "qwen4-35b-a3b"):
            p = config(name, "rank0")
            p.experimental_q8_rows = 10
            if name == "qwen4-35b-a3b":
                p.experimental_width = 100
            with self.assertRaises(ValueError):
                launch.resolve(p)

    def test_experimental_width_is_opt_in(self):
        args = config("qwen4-35b-a3b", "rank0")
        self.assertNotIn("GUFO_MS_TP_TEST56", launch.resolve(args)[3])
        args.experimental_width = 100
        self.assertEqual(launch.resolve(args)[3]["GUFO_MS_TP_TEST56"], "100")
        args.role = "rank1"
        with self.assertRaises(ValueError):
            launch.resolve(args)

    def test_wrong_role(self):
        with self.assertRaises(ValueError):
            launch.resolve(config("qwen35-397b-a17b", "rank1"))


if __name__ == "__main__":
    unittest.main()
