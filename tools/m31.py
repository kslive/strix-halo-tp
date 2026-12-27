#!/usr/bin/env python3
"""Prepare the tensor-free first shard for the pinned MiniMax M3.1 Flash GGUF."""
from pathlib import Path
import argparse
import hashlib
import os
import struct
import tempfile

import weights

MODEL = "minimax-m31-flash"
KEY = b"minimax-m3.attention.indexer.types"
SOURCE = "42bafae90287a6c2647eb161d9d4d1805ebf02fb66cf4a5af8293168375368f7"
OUTPUT = "a4eb95316250353b8632a1bd0bba774df96c7531719e425b2a33dafaac361d4d"


def add_flags(data):
    """Append one GGUF array. This shard has no tensor table or data region."""
    if len(data) < 24 or data[:4] != b"GGUF" or KEY in data:
        raise ValueError("unexpected MiniMax header or an existing indexer key")
    version, tensors, count = struct.unpack_from("<IQQ", data, 4)
    if version != 3 or tensors != 0 or not 5 < count < 300:
        raise ValueError("expected a v3 metadata-only MiniMax GGUF")
    # GGUF_TYPE_ARRAY = 9 and GGUF_TYPE_UINT32 = 4. All 60 blocks use an indexer.
    entry = struct.pack("<Q", len(KEY)) + KEY + struct.pack("<IIQ", 9, 4, 60)
    return data[:16] + struct.pack("<Q", count+1) + data[24:] + entry + struct.pack("<60I", *([1]*60))


def prepare(root):
    root = root.resolve(strict=True)
    records = list(weights.entries(MODEL, root, "target-only"))
    files = [f for _, f, _ in records]
    if len(files) != 5 or records[0][2]["sha256"] != SOURCE:
        raise ValueError("expected five pinned MiniMax M3.1 Flash target shards")
    for _, path, item in records:
        if path.resolve(strict=True) != path or not path.is_file() or path.stat().st_size != item["size"]:
            raise ValueError(f"missing, linked or unexpected shard {path.name}")
    original = files[0].read_bytes()
    if hashlib.sha256(original).hexdigest() != SOURCE:
        raise ValueError("MiniMax header does not match the pinned source")
    data = add_flags(original)
    if len(data) != 8243630 or hashlib.sha256(data).hexdigest() != OUTPUT:
        raise ValueError("unexpected MiniMax indexer metadata")
    first = weights.paths(MODEL, root, "target-only")["model"]
    out = first.parent
    if out.resolve() != out or out == files[0].parent:
        raise ValueError("use a separate, unlinked derived directory")
    out.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
    if not os.path.lexists(out):
        with tempfile.TemporaryDirectory(dir=out.parent, prefix=".m31-") as tmp:
            stage = Path(tmp) / "ready"
            stage.mkdir(mode=0o700)
            with (stage / first.name).open("xb") as f:
                f.write(data)
                f.flush()
                os.fsync(f.fileno())
            for path in files[1:]:
                # Hard links require the same filesystem and consume no second weight copy.
                os.link(path, stage / path.name)
            if os.path.lexists(out):
                raise FileExistsError("another process prepared the MiniMax directory")
            stage.rename(out)
    if not out.is_dir() or out.resolve() != out or {p.name for p in out.iterdir()} != {p.name for p in files}:
        raise ValueError("unexpected directory contents for prepared MiniMax shards")
    if (first.is_symlink() or not first.is_file() or first.stat().st_size != len(data)
            or first.read_bytes() != data):
        raise ValueError("prepared MiniMax header needs review")
    for path in files[1:]:
        entry = out / path.name
        if entry.is_symlink() or not entry.samefile(path):
            raise ValueError("MiniMax target shard changed, check the derived directory")
    return first


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    args = parser.parse_args()
    os.umask(0o077)
    try:
        path = prepare(args.root)
    except (ValueError, KeyError, OSError) as exc:
        parser.error(str(exc))
    print(path.name, path.stat().st_size, OUTPUT)
