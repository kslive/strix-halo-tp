"""Assemble the standalone DFlash GGUF from two exact, hash-checked files."""

import argparse
import hashlib
import os
import struct
import tempfile
from pathlib import Path

DRAFT = (
    "large/df397/Qwen3.5-397B-A17B-DFlash-Q4_K_M.gguf",
    765960512,
    "7594a92f273578b535f28933373b86f594cebd4ed801f5e8bddc1df08d5c2033",
)
BASE = (
    "large/qw397/UD-IQ4_XS/Qwen3.5-397B-A17B-UD-IQ4_XS-00002-of-00005.gguf",
    48989443648,
    "6949311b811b994474c0322ddbdbc4c7b46ffe54dd4c4266d7fb1decb11313aa",
)
EXPECTED = "97facd26f4d7d738889b6bdf0c1dcf11738cbf1af79e3d1501b2cb643c4c4316"


Q8_DRAFT = (
    "large/df397/Qwen3.5-397B-A17B-DFlash-Q8_0.gguf",
    1_383_768_384,
    "8e62fe5f759646fa0d3d693b9c99793090791f2b66b4328af047ed013e3cd270",
)
Q8_EXPECTED = "af22e173b0dcebdcea21373ee01d3c82c3e09b2feab1fff867da56059fe6a0e5"


def source(root, info):
    name, size, digest = info
    p = root / name
    if not p.is_file() or p.stat().st_size != size:
        raise ValueError(f"missing or incorrect file: {name}")
    with p.open("rb") as f:
        if hashlib.file_digest(f, "sha256").hexdigest() != digest:
            raise ValueError(f"digest mismatch: {name}")
    return p


def copy_block(path, start, length, dest):
    with path.open("rb") as f:
        f.seek(start)
        while length:
            buf = f.read(min(4 << 20, length))
            if not buf or dest.write(buf) != len(buf):
                raise IOError("short tensor transfer")
            length -= len(buf)


def assemble(root, draft_type="q4_k_m"):
    if draft_type not in ("q4_k_m", "q8_0"):
        raise ValueError("use q4_k_m or q8_0")
    use_q8 = draft_type == "q8_0"
    details = Q8_DRAFT if use_q8 else DRAFT
    expected = Q8_EXPECTED if use_q8 else EXPECTED
    out = root / ("derived/q397-q8-draft.gguf" if use_q8 else "derived/q397-standalone.gguf")
    out.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
    if os.path.lexists(out):
        raise FileExistsError(out)
    draft = source(root, details)
    base = source(root, BASE)
    # Offsets below belong only to the two exact revisions above.
    first_tensor = 10_946_880
    with draft.open("rb") as f:
        header = bytearray(f.read(first_tensor - 7))
        if f.read(7) != bytes(7) or struct.unpack_from("<4sIQ", header) != (
            b"GGUF",
            3,
            69,
        ):
            raise ValueError("unexpected GGUF header")
    struct.pack_into("<Q", header, 8, 71)
    parts = [(draft, first_tensor, details[1] - first_tensor)]
    for name, kind, offset, length in [
        (b"output.weight", 14, 0, 834_355_200),
        (b"token_embd.weight", 8, 834_371_584, 1_080_688_640),
    ]:
        pos = sum(item[2] for item in parts)
        header += struct.pack("<Q", len(name)) + name
        header += struct.pack("<IQQIQ", 2, 4096, 248320, kind, pos)
        parts.append((base, 17_984 + offset, length))
    header += bytes(-len(header) % 32)
    with tempfile.NamedTemporaryFile(dir=out.parent) as temp:
        temp.write(header)
        for part in parts:
            copy_block(*part, temp)
        temp.flush()
        os.fsync(temp.fileno())
        temp.seek(0)
        if hashlib.file_digest(temp.file, "sha256").hexdigest() != expected:
            raise ValueError("standalone draft differs from the measured file")
        os.link(temp.name, out)
    print("verified", out.name, out.stat().st_size, "bytes")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("weight_root", type=Path)
    cli.add_argument("--q397-draft", choices=("q4_k_m", "q8_0"), default="q4_k_m")
    args = cli.parse_args()
    assemble(args.weight_root.resolve(), args.q397_draft)
