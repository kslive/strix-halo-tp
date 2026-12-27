"""Make the metadata-only DBlaze FT copy required by the Qwen4 tool path."""

import hashlib
import os
import pathlib
import struct
import sys

P = pathlib.Path


def ggmeta(p):
    f = open(p, "rb")
    d = {}

    def r(fmt):
        return struct.unpack("<" + fmt, f.read(struct.calcsize("<" + fmt)))[0]

    def string():
        n = r("Q")
        assert n < 100000000
        return f.read(n).decode(errors="replace")

    def take(t, keep=False):
        if t == 8:
            if not keep:
                f.seek(r("Q"), 1)
                return
            return string()
        if t == 9:
            tt, n = r("I"), r("Q")
            if keep and n <= 12:
                return [take(tt, True) for _ in range(n)]
            if tt in (8, 9):
                for _ in range(n):
                    take(tt, False)
            else:
                f.seek(n * struct.calcsize("<" + formats[tt]), 1)
            return n
        return r(formats[t])

    formats = ["B", "b", "H", "h", "I", "i", "f", "?", "", "", "Q", "q", "d"]
    assert f.read(4) == b"GGUF" and r("I") in (2, 3)
    nt, nkv = r("Q"), r("Q")
    d["tensors"] = nt
    for _ in range(nkv):
        k = string()
        t = r("I")
        keep = k in (
            "general.architecture",
            "general.name",
            "general.file_type",
            "split.count",
            "general.alignment",
        ) or k.split(".")[0] not in ("general", "quantize", "tokenizer", "split")
        val = take(t, keep)
        if keep or k == "tokenizer.ggml.mask_token_id":
            d[k] = val
    tensors = []
    for i in range(nt):
        k = string()
        nd = r("I")
        assert nd <= 6
        dims = [r("Q") for _ in range(nd)]
        t = r("I")
        off = r("Q")
        tensors.append([k, dims, t, off])
    end = f.tell()
    f.close()
    return d, tensors, end, nkv


# DBlaze FT uses the mixed read entering the attention block.
# Gufo calls the same feature hc_mixed; add just that spelling, no tensor edits.
if not __debug__ or len(sys.argv) != 2:
    raise SystemExit("usage: python3 tools/dblaze.py WEIGHT_ROOT (no -O)")
os.umask(0o077)
B = P(sys.argv[1]).resolve()
os.chdir(B)
src = P("large/db4/DBlaze-FT-Qwen4-35B-A3B-q4_k_m.gguf")


def digest(p, off=0):
    with p.open("rb") as f:
        f.seek(off)
        return hashlib.file_digest(f, "sha256").hexdigest()


assert src.is_file() and src.resolve() == B / src and src.stat().st_size == 240358144
assert digest(src) == "0089733ebf50360f4fa25348019d5408300bfe17fa53ab07659d7f93c9575792"
d, t, end, n = ggmeta(src)
assert (
    d["general.architecture"] == "dflash"
    and d["tensors"] == 81
    and len(t) == 81
    and d.get("general.alignment", 32) == 32
)
assert (
    d["dflash.target_layers"] == [20, 24, 28, 32, 36]
    and d["dflash.context_length"] == 1048576
)
assert (
    d["tokenizer.ggml.mask_token_id"] == 248077 and d["dflash.attention.causal"] is True
)
assert d["dflash.target_feature_tap"] == "attn_input" and d["dflash.logit_scale"] == 1
k = "dflash.target_feature"
v = "hc_mixed"
assert k not in d
flag = (
    struct.pack("<Q", len(k))
    + k.encode("ascii")
    + struct.pack("<IQ", 8, len(v))
    + v.encode("ascii")
)
offset = (end + 31) // 32 * 32
offset2 = (end + len(flag) + 31) // 32 * 32
out = P("derived/db4")
out.mkdir(mode=0o700, exist_ok=True, parents=True)
assert out.resolve() == B / out
dst = out / "DBlazeFT-Qwen4-Q4_K_M.gguf"
tmp = out / "DBlazeFT-Qwen4.tmp"
assert (
    not dst.exists()
    and not tmp.exists()
    and not dst.is_symlink()
    and not tmp.is_symlink()
)
tensorhash = hashlib.sha256()
with src.open("rb") as f, tmp.open("xb") as g:
    g.write(f.read(16))
    assert struct.unpack("<Q", f.read(8))[0] == n
    g.write(struct.pack("<Q", n + 1))
    g.write(flag)
    g.write(f.read(end - 24))
    g.write(bytes(offset2 - g.tell()))
    assert g.tell() == offset2
    f.seek(offset)
    while buf := f.read(4 * 1024 * 1024):
        tensorhash.update(buf)
        g.write(buf)
    g.flush()
    os.fsync(g.fileno())
d2, t2, end2, n2 = ggmeta(tmp)
assert n2 == n + 1 and d2 == {**d, k: v} and t2 == t and end2 == end + len(flag)
assert (end2 + 31) // 32 * 32 == offset2
assert tmp.stat().st_size == src.stat().st_size + offset2 - offset
assert digest(tmp, offset2) == tensorhash.hexdigest()
assert digest(tmp) == "d48d6c0e9017f06154c803cd8c03704c7919f0f9a4849f8823f40896f913af72"
os.link(tmp, dst)
tmp.unlink()
print("verified", dst.name, dst.stat().st_size, "bytes")
