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


def assemble(root):
    out = root / "derived/q397-standalone.gguf"
    out.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
    if os.path.lexists(out):
        raise FileExistsError(out)
    draft = source(root, DRAFT)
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
    parts = [(draft, first_tensor, DRAFT[1] - first_tensor)]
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
        if hashlib.file_digest(temp.file, "sha256").hexdigest() != EXPECTED:
            raise ValueError("standalone draft differs from the measured file")
        os.link(temp.name, out)
    print("verified", out.name, out.stat().st_size, "bytes")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("weight_root", type=Path)
    assemble(cli.parse_args().weight_root.resolve())
