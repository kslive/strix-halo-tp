#!/usr/bin/env python3
"""Resolve a measured two-node preset. Dry run by default. Launch only on trusted, isolated hosts."""

import argparse
from contextlib import ExitStack
import hashlib
import ipaddress
import json
import os
from pathlib import Path
import re
import shlex
import socket
import stat
import sys

import weights
import m31

SOCKETS = ("link.sock", "control.sock")
BUILD = Path(__file__).resolve().parents[1] / "build"


DENSE = {
    "q4_0": (4282152448, "bc43d6f2c3c24c5c38fdabf8bc562561c3339da0bc5effdfdca8887f77b468a9"),
    "q5_0": (5233735168, "0e03131ca0ad4aa41463e5029297aee2dcc318013a7b76c4c7261d5fac8e00f4"),
}


ROUTER = (251663264, "89e17ae0159a7714889123b0fdd9d1f5fd8521fb63e6b4a28ca07e8ee53225f5")
Q8_DRAFT = (3298812352, "af22e173b0dcebdcea21373ee01d3c82c3e09b2feab1fff867da56059fe6a0e5")


def verify_dense(path, size, expected):
    if path.is_symlink() or not path.is_file() or path.stat().st_size != size:
        raise ValueError(f"missing derived input or wrong size for {path.name}")
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        while chunk := stream.read(4 << 20):
            digest.update(chunk)
    if digest.hexdigest() != expected:
        raise ValueError(f"derived input checksum failed for {path.name}")


def profile(name):
    if name not in weights.models():
        raise ValueError(f"unknown model {name!r}")
    f = weights.MODELS / name / "preset.json"
    if not f.is_file():
        raise ValueError("this model has no measured launch preset yet")
    spec = json.loads(f.read_text())
    if spec["alias"] != name:
        raise ValueError("model and preset disagree")
    return spec


def device(value):
    if not value or not re.fullmatch(r"[a-zA-Z0-9_][a-zA-Z0-9_.-]*", value):
        raise ValueError("expected a local device name")
    return value


def endpoints(nic, local, peer):
    if not all([nic, local, peer]):
        raise ValueError("Vulkan requires --nic, --local and --peer on each host")
    a, b = [ipaddress.IPv6Address(s) for s in (local, peer)]
    if not (a.is_link_local and b.is_link_local) or a == b or a.scope_id or b.scope_id:
        raise ValueError("provide two different link-local IPv6 addresses without scope IDs")
    return f"{device(nic)} {a} {b}"


def private(path, directory=False):
    st = path.lstat()
    right_type = stat.S_ISDIR(st.st_mode) if directory else stat.S_ISREG(st.st_mode)
    if not right_type or st.st_uid != os.getuid() or st.st_mode & 0o077:
        raise ValueError(f"expected a private, owner-only {'directory' if directory else 'file'} at {path}")


def prepare_sockets(folder):
    folder.mkdir(mode=0o700, exist_ok=True)
    private(folder, directory=True)
    names = [folder / leaf for leaf in SOCKETS]
    if any(len(os.fsencode(p)) > 107 for p in names):
        raise ValueError("use a shorter --sockets path")
    return names


def glm_channels(rank, folder):
    """Rank 0 listens in a private directory. Rank 1 connects via two SSH local forwards."""
    names = prepare_sockets(folder)
    clients = []
    with ExitStack() as stack:
        if rank == "rank0":
            listeners = []
            for name in names:
                sock = stack.enter_context(socket.socket(socket.AF_UNIX))
                sock.settimeout(180)
                sock.bind(str(name))
                stack.callback(name.unlink, missing_ok=True)
                sock.listen(1)
                listeners.append(sock)
            print("Waiting for the peer on the two private sockets", file=sys.stderr, flush=True)
            clients = [server.accept()[0] for server in listeners]
        else:
            for name in names:
                if not stat.S_ISSOCK(name.lstat().st_mode):
                    raise ValueError("create the Unix socket forwards first")
                sock = socket.socket(socket.AF_UNIX)
                sock.settimeout(30)
                sock.connect(str(name))
                clients.append(sock)
    for sock in clients:
        sock.setblocking(True)
        sock.set_inheritable(True)
    return clients


def resolve(args):
    p = profile(args.model)
    root = args.root.expanduser().resolve()
    build = args.build.expanduser().resolve()
    if args.role not in p["processes"]:
        raise ValueError("choose a role from " + ", ".join(p["processes"]))
    role = p["processes"][args.role]
    runtime = p["engine"]
    draft = getattr(args, "q397_draft", None)
    router = getattr(args, "q397_router", None)
    if draft is not None or router is not None:
        if (args.role != "http" or args.model != "qwen35-397b-a17b" or
                draft not in (None, "q4_k_m", "q8_0") or router not in (None, "bf16") or
                getattr(args, "experimental_graphs", None) is not None):
            raise ValueError("use Qwen3.5 397B draft/router options only with its fixed-width HTTP process")
    mapping = weights.paths(args.model, root, getattr(args, "minimax_draft", None), draft)
    mapping.update(root=root, token=root / "conf/tp.token", rail=device(args.rail))
    if runtime.startswith("llama-"):
        executable = "llama-server" if args.role == "http" else "ggml-rpc-server"
        binary = build / runtime / "bin" / executable
        mapping.update(nic=args.nic, paths=endpoints(args.nic, args.local, args.peer))
    else:
        if runtime not in ("laguna", "gufo", "muse", "gufo-rx4"):
            raise ValueError("unrecognized engine")
        binary = build / ("gufo" if runtime == "muse" else runtime) / "gufo"
    items = role["args"]
    if getattr(args, "minimax_draft", None) == "target-only" and args.role == "http":
        # The baseline ran with no speculation flags, including the draft model.
        start = items.index("--spec-type")
        if items[start::2] != ["--spec-type", "--spec-draft-n-max", "--spec-draft-model",
                              "--spec-draft-device", "--spec-draft-ngl"]:
            raise ValueError("unexpected MiniMax draft options in preset")
        items = items[:start]
    argv = [str(binary)] + [item.format_map(mapping) for item in items]
    env = {k: v.format_map(mapping) for k, v in role["env"].items()}
    if getattr(args, "minimax_draft", None) == "dflash2" and args.role == "http":
        argv[argv.index("--spec-type") + 1] = "draft-dflash2"
        argv[argv.index("--spec-draft-n-max") + 1] = "4"
    drafts = getattr(args, "minimax_dspark_width", None)
    policy = getattr(args, "minimax_graphs", None)
    if drafts is not None or policy is not None:
        if (args.role != "http" or args.model != "minimax-m31-flash" or
                getattr(args, "minimax_draft", None) not in (None, "dspark")):
            raise ValueError("use these options only on MiniMax HTTP with DSpark")
        if drafts is not None and (type(drafts) is not int or drafts not in range(1, 7)):
            raise ValueError("expected one to six proposals")
        if policy is not None:
            if drafts is not None or policy not in ("shared", "per-width"):
                raise ValueError("the graph comparison fixes the maximum at 4")
            drafts = 4
            argv += ["--spec-draft-p-min", "0.45"]
            env["GGML_MS_TIME118"] = "1"
            if policy == "per-width":
                env.update(GGML_MS_BANK126="1", GGML_MS_WIDTH167="1")
        argv[argv.index("--spec-draft-n-max") + 1] = str(drafts)
    width = getattr(args, "experimental_width", None)
    if width is not None:
        if (args.role != "rank0" or args.model not in
                ("qwen4-35b-a3b", "qwen4-35b-a3b-uncensored") or width not in (100, 180)):
            raise ValueError("the experimental width policy is for Qwen4 35B rank 0 only")
        env["GUFO_MS_TP_TEST56"] = str(width)
    prefetch = getattr(args, "experimental_prefetch", None)
    cover = getattr(args, "experimental_cover", None)
    rows = getattr(args, "experimental_q8_rows", None)
    if sum(v is not None for v in (prefetch, cover, rows)) > 1:
        raise ValueError("use one RX4 experiment at a time")
    for mode, variable, allowed in ((prefetch, "STRIX_Q4_PREFETCH", range(7)),
                                    (cover, "STRIX_TP_COVER", range(7)),
                                    (rows, "STRIX_Q8_ROWS", (0, 10, 11, 12))):
        if mode is not None:
            if (runtime != "gufo-rx4" or args.model != "qwen4-35b-a3b" or
                    args.role not in ("rank0", "rank1") or type(mode) is not int or
                    mode not in allowed or width is not None):
                raise ValueError("use one RX4 experiment by itself on the Qwen4 35B pair")
            env[variable] = str(mode)
    if cover is not None or rows is not None:
        if argv.count("--port") != 1 or argv[argv.index("--port") + 1] != "8080":
            raise ValueError("unexpected Gufo port in the preset")
        argv[argv.index("--port") + 1] = "19561"
    dense = getattr(args, "q397_dense", None)
    scope = getattr(args, "q397_scope", None)
    if draft is not None or router is not None:
        if dense is None:
            dense = "reference"
        if router is not None:
            env["STRIX_Q397_ROUTER"] = str(root / "derived" / "q397-router.gguf")
    if dense is not None or scope is not None:
        if (args.role != "http" or args.model != "qwen35-397b-a17b" or
                dense not in ("reference", "q5_0", "q4_0") or
                scope not in (None, "all", "mixed", "mixer") or
                (dense == "reference" and scope is not None) or
                getattr(args, "experimental_graphs", None) is not None):
            raise ValueError("use the Qwen3.5 397B HTTP dense experiment on its own")
        env["GGML_MS_ALIAS106"] = "1"
        if dense != "reference":
            env["STRIX_Q397_DENSE"] = str(root / "derived" / f"q397-{dense}.gguf")
            env["STRIX_Q397_SCOPE"] = scope or "all"
    graphs = getattr(args, "experimental_graphs", None)
    if graphs is not None:
        if (args.role != "http" or args.model != "qwen35-397b-a17b" or
                graphs not in ("shared", "per-width")):
            raise ValueError("the DFlash graph experiment is for the Qwen3.5 397B HTTP process")
        argv[argv.index("--spec-draft-n-max") + 1] = "6"
        env.update(GGML_MS_DYN166="all", GGML_MS_BANK126="1", GGML_MS_ALIAS106="1",
                   GGML_MS_TIME118="1")
        if graphs == "per-width":
            env["GGML_MS_WIDTH167"] = "1"
    prefix = getattr(args, "experimental_glm_prefix", None)
    glm_q6 = getattr(args, "experimental_glm_q6", None)
    if prefix is not None and glm_q6 is not None:
        raise ValueError("use one GLM experiment at a time")
    for mode, variable, count in ((prefix, "STRIX_GLM_PREFIX", 6), (glm_q6, "STRIX_GLM_Q6_ROWS", 4)):
        if mode is None:
            continue
        if (runtime != "laguna" or args.model != "glm53-flash" or
                args.role not in ("rank0", "rank1") or type(mode) is not int or
                mode not in range(count)):
            raise ValueError(f"{variable} requires the GLM-5.3 Flash pair and mode 0 to {count-1}")
        if argv.count("--port") != 1 or argv[argv.index("--port") + 1] != "8080":
            raise ValueError("unexpected GLM port in the preset")
        argv[argv.index("--port") + 1] = "19561"
        env[variable] = str(mode)
        env["GUFO_MS_TP_TIMING"] = "1"
    env["LD_LIBRARY_PATH"] = os.pathsep.join([str(binary.parent), str(build), str(args.rocm.expanduser().resolve() / "lib")])
    return root, runtime, argv, env


def source_selection(args):
    if args.model == "minimax-m31-flash" and args.role in ("rpc0", "rpc1"):
        return "target-only"
    return getattr(args, "minimax_draft", None)


def preflight(root, runtime, args, argv):
    private(root, directory=True)
    if not os.access(argv[0], os.X_OK) or not Path(argv[0]).is_file():
        raise ValueError(f"build the executable first: {argv[0]}")
    graphs = getattr(args, "experimental_graphs", None)
    if graphs is not None:
        import mmap
        required = {"libllama-common.so.1": b"GGML_MS_DYN166"}
        if graphs == "per-width":
            required.update({"libllama.so.1": b"GGML_MS_WIDTH167",
                             "libggml-base.so.1": b"GGML_MS_WIDTH167"})
        for name, marker in required.items():
            library = Path(argv[0]).parent / name
            with library.open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as image:
                if image.find(marker) < 0:
                    raise ValueError("apply experiments/dflash-graphs patches before rebuilding " + name)
    dense = getattr(args, "q397_dense", None)
    router = getattr(args, "q397_router", None)
    draft = getattr(args, "q397_draft", None)
    if draft == "q8_0":
        verify_dense(root / "derived" / "q397-q8-draft.gguf", *Q8_DRAFT)
    if dense is not None or router is not None or draft is not None:
        import mmap
        library = Path(argv[0]).parent / "libllama.so.1"
        with library.open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as image:
            if image.find(b"STRIX_Q397_DENSE") < 0:
                raise ValueError("apply experiments/q397-dense/loader.patch before rebuilding llama-qwen")
            if router is not None and image.find(b"STRIX_Q397_ROUTER") < 0:
                raise ValueError("apply experiments/q397-router/loader.patch and rebuild llama-qwen")
        if router is not None:
            verify_dense(root / "derived" / "q397-router.gguf", *ROUTER)
        if dense is not None and dense != "reference":
            verify_dense(root / "derived" / f"q397-{dense}.gguf", *DENSE[dense])
    if getattr(args, "minimax_graphs", None) is not None:
        import mmap
        for name, marker in (("libllama.so.1", b"GGML_MS_WIDTH167"),
                             ("libggml-base.so.1", b"ggml_ms126_set")):
            library = Path(argv[0]).parent / name
            with library.open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as image:
                if image.find(marker) < 0:
                    raise ValueError("apply experiments/minimax-graphs/graphs.patch before rebuilding " + name)
    if getattr(args, "experimental_glm_q6", None) is not None:
        import mmap
        with Path(argv[0]).open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as image:
            if image.find(b"STRIX_GLM_Q6_ROWS") < 0:
                raise ValueError("apply experiments/glm-q6/rows.patch and rebuild Laguna first")
    if getattr(args, "experimental_glm_prefix", None) is not None:
        import mmap
        with Path(argv[0]).open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as image:
            if image.find(b"STRIX_GLM_PREFIX") < 0:
                raise ValueError("apply experiments/glm-prefix/prefix.patch and rebuild Laguna first")
    if getattr(args, "experimental_prefetch", None) is not None:
        import mmap
        with Path(argv[0]).open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as image:
            if image.find(b"STRIX_Q4_PREFETCH") < 0:
                raise ValueError("apply experiments/gufo-prefetch/prefetch.patch and rebuild first")
    if getattr(args, "experimental_q8_rows", None) is not None:
        import mmap
        with Path(argv[0]).open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as image:
            if image.find(b"STRIX_Q8_ROWS") < 0:
                raise ValueError("apply experiments/q8-rows/rows.patch and rebuild first")
    if getattr(args, "experimental_cover", None) is not None:
        import mmap
        with Path(argv[0]).open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as image:
            if image.find(b"STRIX_TP_COVER") < 0:
                raise ValueError("apply experiments/gufo-cover/cover.patch and rebuild first")
    if getattr(args, "experimental_width", None) is not None:
        import mmap
        with Path(argv[0]).open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as image:
            if image.find(b"GUFO_MS_TP_TEST56") < 0:
                raise ValueError("apply experiments/gufo-width/width.patch and rebuild first")
    # Both RPC roles read only the five target shards. Only HTTP on A owns the drafter.
    selection = source_selection(args)
    if args.model == "qwen35-397b-a17b" and args.role in ("rpc0", "rpc1"):
        draft = "target-only"
    for _, path, item in weights.entries(args.model, root, selection, draft):
        if not path.is_file() or path.stat().st_size != item["size"]:
            raise ValueError(f"run weights.py verify on this node, missing or wrong size: {path.name}")
    if args.model == m31.MODEL and args.role == "http":
        if m31.prepare(root) != Path(argv[argv.index("--model") + 1]):
            raise ValueError("unexpected MiniMax model argument")
    for path in weights.paths(args.model, root, selection, draft).values():
        if args.model == m31.MODEL and args.role in ("rpc0", "rpc1"):
            continue
        if not path.exists():
            raise ValueError(f"prepare the derived input first: {path.name}")
    if not (Path("/sys/class/infiniband") / args.rail).is_dir():
        raise ValueError("RDMA device not found")
    if runtime == "laguna":
        return
    conf = root / "conf"
    private(conf, directory=True)
    if runtime.startswith("llama-"):
        socket.if_nametoindex(args.nic)
        private(conf / "host.key")
        for cert in ["host.pem", "peer.pem"]:
            if not (conf / cert).is_file():
                raise ValueError(f"expected {cert} under conf/")
        if (conf / "host.pem").read_bytes() == (conf / "peer.pem").read_bytes():
            raise ValueError("the two hosts must use distinct identities")
    else:
        private(conf / "tp.token")
        if (conf / "tp.token").stat().st_size != 64:
            raise ValueError("expected 64 bytes in conf/tp.token")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model", choices=weights.models())
    parser.add_argument("role", choices=["rank0", "rank1", "rpc0", "rpc1", "http"])
    parser.add_argument("--root", type=Path, required=True, help="private weight directory")
    parser.add_argument("--build", type=Path, default=BUILD)
    parser.add_argument("--rocm", type=Path, default=Path(os.environ.get("ROCM_PATH", "/opt/rocm")))
    parser.add_argument("--rail", required=True, help="local RDMA device name")
    parser.add_argument("--nic", help="local network interface for the TLS channel")
    parser.add_argument("--local", help="this host's link-local IPv6 address")
    parser.add_argument("--peer", help="other host's link-local IPv6 address")
    parser.add_argument("--sockets", type=Path, help="private GLM socket directory on this machine")
    parser.add_argument("--minimax-draft", choices=["dspark", "dflash2", "target-only"],
                        help="MiniMax HTTP process on A, use target-only to disable drafting (default DSpark)")
    parser.add_argument("--minimax-dspark-width", choices=range(1, 7), type=int,
                        help="MiniMax DSpark HTTP only, fixed proposal limit (default 2)")
    parser.add_argument("--minimax-graphs", choices=["shared", "per-width"],
                        help="MiniMax graph experiment on HTTP, fixed limit 4 and confidence cutoff 0.45")
    parser.add_argument("--experimental-glm-q6", choices=range(4), type=int,
                        help="GLM-5.3 Flash on gfx1151, match modes across ranks and use port 19561")
    parser.add_argument("--experimental-glm-prefix", choices=range(6), type=int,
                        help="GLM-5.3 Flash only, use the same policy on both ranks and benchmark on port 19561")
    parser.add_argument("--experimental-prefetch", choices=range(7), type=int,
                        help="Qwen4 35B RX4 only, apply the prefetch patch and use the same setting on both ranks")
    parser.add_argument("--experimental-q8-rows", choices=(0, 10, 11, 12), type=int,
                        help="Qwen4 35B RX4 only, use the same selection on both ranks and port 19561")
    parser.add_argument("--experimental-cover", choices=range(7), type=int,
                        help="Qwen4 35B RX4 only, apply the cover patch on both ranks and benchmark on port 19561")
    parser.add_argument("--experimental-width", choices=[100, 180], type=int,
                        help="Qwen4 rank 0 only, requires the optional width patch")
    parser.add_argument("--q397-dense", choices=["reference", "q5_0", "q4_0"],
                        help="397B HTTP only, requires the dense overlay loader patch")
    parser.add_argument("--q397-draft", choices=["q4_k_m", "q8_0"],
                        help="397B HTTP only, runs the fixed-width test with a standalone draft")
    parser.add_argument("--q397-router", choices=["bf16"],
                        help="397B HTTP only, requires the router patch on top of the dense patch")
    parser.add_argument("--q397-scope", choices=["all", "mixed", "mixer"],
                        help="select which tensors to replace when loading a dense overlay")
    parser.add_argument("--experimental-graphs", choices=["shared", "per-width"],
                        help="397B HTTP only, requires the DFlash experiment patches")
    parser.add_argument("--run", action="store_true", help="execute instead of printing the launch plan")
    args = parser.parse_args()
    os.umask(0o077)
    try:
        root, runtime, argv, env = resolve(args)
        folder = args.sockets.expanduser().absolute() if args.sockets else root / "sockets"
        if not args.run:
            print("Working directory:", root)
            if runtime == "laguna":
                print("GLM sockets:", folder, *SOCKETS)
            print(shlex.join(["env", *(f"{k}={v}" for k, v in sorted(env.items())), *argv]))
            return 0
        preflight(root, runtime, args, argv)
        os.chdir(root)
        if runtime == "laguna":
            channels = glm_channels(args.role, folder)
            env["GUFO_MS_GL_LINK"] = str(channels[0].fileno())
            env["GUFO_MS_GL_CONTROL"] = str(channels[1].fileno())
        # Preserve the desktop/device runtime, without carrying over unrelated benchmark flags.
        keep = ("HOME", "PATH", "LANG", "LC_ALL", "XDG_RUNTIME_DIR", "XDG_CACHE_HOME",
                "VK_DRIVER_FILES", "VK_ICD_FILENAMES", "ROCM_PATH", "HIP_PATH", "TMPDIR")
        inherited = {key: os.environ[key] for key in keep if key in os.environ}
        os.execve(argv[0], argv, inherited | env)
    except (ValueError, KeyError, OSError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    sys.exit(main())
