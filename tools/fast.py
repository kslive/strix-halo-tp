"""Repack only unsupported auxiliary tensors for the Qwen3.8 GSQ-RCO profile."""

import sys

if not __debug__:
    raise RuntimeError("Run without -O so validation is active")
FILES = {
    "Qwen3.8-Flash-Next-GSQ-RCO-Q2_0-00001-of-00002.gguf": [
        37623740192,
        "69820c02ec7d0b45ef2ebb19d6620299db749fe2aded7f39f93c6b88b199b720",
    ],
    "Qwen3.8-Flash-Next-GSQ-RCO-Q2_0-00002-of-00002.gguf": [
        28800138432,
        "316b46f3a2dbd68c900f43136ab9449f9dcc3725dfd8c794847c204bc161e113",
    ],
}
from pathlib import Path as P

import collections
import ctypes as C
import fcntl
import hashlib
import json
import math
import os
import shutil
import struct
import time

os.umask(0o077)
if len(sys.argv) != 4:
    raise SystemExit("usage: fast.py inspect|build|check WEIGHT_ROOT BUILD_DIR")
B = P(sys.argv[2]).resolve()
builddir = P(sys.argv[3]).resolve()
assert sys.argv[1] in ("inspect", "build", "check")
lib = C.CDLL(str(builddir / "llama-qwen/bin/libggml-base.so"))
lib.ggml_blck_size.argtypes = [C.c_int]
lib.ggml_blck_size.restype = C.c_int64
lib.ggml_type_size.argtypes = [C.c_int]
lib.ggml_type_size.restype = C.c_size_t
fn = C.CDLL(str(builddir / "fastconvert.so")).fast_convert
fn.argtypes = [
    C.c_int,
    C.c_int,
    C.c_int64,
    C.c_void_p,
    C.c_void_p,
    C.POINTER(C.c_double),
]
fn.restype = C.c_int
src = B / "large/fast/Q2_0"
dest = B / "derived/fast"
dest.mkdir(mode=0o700, parents=True, exist_ok=True)
assert dest.resolve() == dest
lock = (dest / "transfer.lock").open("ab")
fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)


def parse(p):
    with p.open("rb") as f:

        def num(fmt):
            return struct.unpack("<" + fmt, f.read(struct.calcsize("<" + fmt)))[0]

        def string():
            n = num("Q")
            assert n < 100000000
            return f.read(n)

        sizes = [1, 1, 2, 2, 4, 4, 4, 1, 0, 0, 8, 8, 8]

        def skip(t):
            if t == 8:
                f.seek(num("Q"), 1)
            elif t == 9:
                a = num("I")
                n = num("Q")
                if a in (8, 9):
                    for i in range(n):
                        skip(a)
                else:
                    f.seek(sizes[a] * n, 1)
            else:
                f.seek(sizes[t], 1)

        assert f.read(4) == b"GGUF" and num("I") == 3
        nt, nkv = num("Q"), num("Q")
        align = 32
        meta = []
        for i in range(nkv):
            k = string().decode("ascii")
            t = num("I")
            meta.append(k)
            if k == "general.alignment":
                assert t == 4
                align = num("I")
            else:
                skip(t)
        assert align == 32 and not any("hadamard" in k for k in meta)
        tensors = []
        for i in range(nt):
            name = string().decode("ascii")
            nd = num("I")
            assert 1 <= nd <= 4
            dims = tuple(num("Q") for _ in range(nd))
            pos = f.tell()
            typ = num("I")
            off = num("Q")
            assert off % align == 0 and 0 <= typ <= 42
            assert dims[0] % lib.ggml_blck_size(typ) == 0
            tensors.append([name, dims, typ, off, pos])
        start = (f.tell() + 31) // 32 * 32
        f.seek(0)
        return bytearray(f.read(start)), sorted(tensors, key=lambda t: t[3])


def target(k, t):
    if k.endswith("_exps.weight"):
        assert t == 42
        return t
    if k == "per_layer_token_embd.weight":
        assert t == 20
        return t
    if k.endswith(
        (
            "ffn_gate_inp.weight",
            "ffn_gate_inp_shexp.weight",
            "ssm_alpha.weight",
            "ssm_beta.weight",
        )
    ):
        return 0
    if k.endswith(
        (
            "attn_k.weight",
            "attn_q.weight",
            "attn_v.weight",
            "attn_output.weight",
            "attn_qkv.weight",
            "attn_gate.weight",
            "ssm_out.weight",
            "ffn_gate_shexp.weight",
            "ffn_up_shexp.weight",
            "ffn_down_shexp.weight",
            "ple_key.weight",
        )
    ) or k in ("token_embd.weight", "output.weight"):
        return 8
    assert t in (0, 1, 30), (k, t)
    return t


def size(t, n):
    b = lib.ggml_blck_size(t)
    assert n % b == 0
    return n // b * lib.ggml_type_size(t)


def round32(n):
    return (n + 31) // 32 * 32


EXPECTED = "bb3e425e0c674c9ff1d53fbcafb2ca4c59598a3e5679bee635c8f7b7fbc6261e"


def run():
    started = time.time()
    if sys.argv[1] == "build":
        assert shutil.disk_usage(B).free > 70000000000
    stats = collections.defaultdict(lambda: [0, 0, 0])
    for i, (name, (n, digest)) in enumerate(FILES.items()):
        inp = src / name
        assert inp.is_file() and inp.stat().st_size == n
        out = dest / name
        part = out.with_suffix(".partial")
        assert not out.is_symlink() and not part.is_symlink()
        with inp.open("rb") as h:
            assert hashlib.file_digest(h, "sha256").hexdigest() == digest
        header, rows = parse(inp)
        off = 0
        plans = []
        for k, shape, t, addr, pos in rows:
            y = target(k, t)
            values = math.prod(shape)
            assert addr + size(t, values) + len(header) <= n
            stats[t, y][0] += 1
            stats[t, y][1] += values
            stats[t, y][2] += size(y, values)
            struct.pack_into("<IQ", header, pos, y, off)
            plans.append([k, t, y, values, addr, off])
            off += round32(size(y, values))
        print("shard", i, len(rows), len(header), n, off + len(header), flush=True)
        if sys.argv[1] == "inspect":
            continue
        if sys.argv[1] == "check":
            assert out.stat().st_size == len(header) + off and parse(out)[0] == header
            with out.open("rb") as f:
                got = hashlib.file_digest(f, "sha256").hexdigest()
            assert got == (digest if i else EXPECTED)
            print("verified", i, got, flush=True)
            continue
        if i == 1:
            assert (
                len(rows) == 1
                and rows[0][0] == "per_layer_token_embd.weight"
                and header == parse(inp)[0]
            )
            assert not out.exists() and not inp.is_symlink()
            with inp.open("rb") as f, part.open("xb") as g:
                shutil.copyfileobj(f, g, length=4 << 20)
                g.flush()
                os.fsync(g.fileno())
            with part.open("rb") as f:
                assert hashlib.file_digest(f, "sha256").hexdigest() == digest
            os.link(part, out)
            part.unlink()
            print("copied", i, digest, flush=True)
            continue
        assert not out.exists() and not part.exists()
        assert len([r for r in plans if r[1] == 42 and r[2] == 42]) == 144
        errors = collections.defaultdict(lambda: (C.c_double * 3)())
        last = time.time()
        done = 0
        hash_out = hashlib.sha256()
        hash_exp = hashlib.sha256()
        with part.open("xb", buffering=0) as g, inp.open("rb", buffering=0) as f:

            def write(x):
                assert g.write(x) == len(x)
                hash_out.update(x)

            write(header)
            for k, t, y, count, addr, offset in plans:
                assert g.tell() == len(header) + offset
                f.seek(len(header) + addr)
                for it in range(0, count, 4 * 1024**2):
                    v = min(4 * 1024**2, count - it)
                    raw = f.read(size(t, v))
                    assert len(raw) == size(t, v)
                    if t == y:
                        if k.endswith("_exps.weight"):
                            hash_exp.update(raw)
                        write(raw)
                    else:
                        outbuf = C.create_string_buffer(size(y, v))
                        rc = fn(t, y, v, raw, outbuf, errors[t, y])
                        assert rc == 0, (k, t, y, v, rc)
                        write(outbuf.raw)
                    if g.tell() - done >= 256 * 1024**2:
                        os.fdatasync(g.fileno())
                        for fd in (g.fileno(), f.fileno()):
                            os.posix_fadvise(fd, 0, 0, os.POSIX_FADV_DONTNEED)
                        done = g.tell()
                        assert shutil.disk_usage(B).free > 256 * 2**20
                        if time.time() - last >= 12:
                            print("doneMiB", done >> 20, flush=True)
                            last = time.time()
                write(bytes((-g.tell()) % 32))
            os.fsync(g.fileno())
        assert part.stat().st_size == off + len(header) and parse(part)[0] == header
        summary = {
            "source_digest": digest,
            "sha256": hash_out.hexdigest(),
            "expert_digest": hash_exp.hexdigest(),
            "errors": {
                str(k): [
                    round(math.sqrt(v[1] / v[0]), 8) if v[0] else 0,
                    round(v[2], 8),
                ]
                for k, v in errors.items()
            },
        }
        assert hash_out.hexdigest() == EXPECTED
        with (dest / "proof.json").open("x") as f:
            json.dump(summary, f)
        os.link(part, out)
        part.unlink()
        print(
            "built", i, hash_out.hexdigest(), round(time.time() - started), flush=True
        )
    print("types", {str(k): [v[0], round(v[2] / 1e6, 1)] for k, v in stats.items()})


run()
