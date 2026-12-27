#!/usr/bin/env python3
"""Print a pinned download plan or verify every file required by a model."""

import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import sys

MODELS = Path(__file__).resolve().parents[1] / "models"
DB4 = "derived/db4/DBlazeFT-Qwen4-Q4_K_M.gguf"
Q397 = "derived/q397-standalone.gguf"
FAST = "qwen38-flash-next-q2"


def relative(value):
    """Allow only literal paths present in the published manifests."""
    if not isinstance(value, str) or not re.fullmatch(r"[a-zA-Z0-9_][a-zA-Z0-9_./+-]*", value):
        raise ValueError(f"invalid manifest name {value!r}")
    if any(part in {"", ".", ".."} for part in value.split("/")):
        raise ValueError(f"invalid manifest path {value!r}")
    return value


def models():
    return sorted(f.parent.name for f in MODELS.glob("*/weights.json"))


def manifest(name, minimax_draft=None, q397_draft=None):
    if name not in models():
        raise ValueError(f"unknown model {name!r}")
    data = json.loads((MODELS / name / "weights.json").read_text())
    if minimax_draft is not None:
        if name != "minimax-m31-flash" or minimax_draft not in ("dspark", "dflash2", "target-only"):
            raise ValueError("the draft selector is only for MiniMax M3.1 Flash")
        if minimax_draft == "target-only":
            del data["draft"]
        elif minimax_draft == "dflash2":
            data["draft"] = json.loads((MODELS / name / "dflash2.json").read_text())
    if q397_draft is not None:
        if name != "qwen35-397b-a17b" or q397_draft not in ("q4_k_m", "q8_0", "target-only"):
            raise ValueError("the Qwen 397B draft selector requires qwen35-397b-a17b")
        if q397_draft == "target-only":
            del data["draft"]
        elif q397_draft == "q8_0":
            data["draft"] = json.loads((MODELS / name / "q8.json").read_text())
    return data


def entries(name, root, minimax_draft=None, q397_draft=None):
    seen = set()
    for part in manifest(name, minimax_draft, q397_draft).values():
        folder = root / "large" / relative(part["directory"])
        for f in part["files"]:
            repo = relative(f["repo"])
            if repo.count("/") != 1 or not re.fullmatch("[a-f0-9]{40}", f["revision"]):
                raise ValueError("unrecognized repository or revision")
            path = folder / relative(f["path"])
            if path in seen or f["size"] < 1:
                raise ValueError(f"duplicate or empty file {f['path']!r}")
            seen.add(path)
            if "sha256" in f:
                digest, length = f["sha256"], 64
            else:
                digest, length = f["git_blob"], 40
            if len(digest) != length or not re.fullmatch("[a-f0-9]+", digest):
                raise ValueError("invalid digest")
            yield folder, path, f


def paths(name, root, minimax_draft=None, q397_draft=None):
    locations = {}
    groups = manifest(name, minimax_draft, q397_draft)
    for role, part in groups.items():
        folder = root / "large" / relative(part["directory"])
        first = relative(part["files"][0]["path"])
        locations[role] = folder if name == "muse-glimmer-15-30b" else folder / first
    if name == "minimax-m31-flash":
        locations["model"] = root / "derived/mx31" / locations["model"].name
    if name == FAST:
        locations["model"] = root / "derived/fast" / locations["model"].name
    if name == "qwen4-35b-a3b":
        locations["tool_draft"] = root / DB4
    if name == "qwen35-397b-a17b" and "draft" in groups:
        locations["draft"] = root / ("derived/q397-q8-draft.gguf" if q397_draft == "q8_0" else Q397)
    return locations


def verify(path, item):
    if not path.is_file() or path.stat().st_size != item["size"]:
        raise ValueError("missing or wrong size")
    with path.open("rb") as stream:
        if "sha256" in item:
            digest = hashlib.file_digest(stream, "sha256")
            expected = item["sha256"]
        else:
            digest = hashlib.sha1(f"blob {item['size']}\0".encode(), usedforsecurity=False)
            while chunk := stream.read(1024 * 1024):
                digest.update(chunk)
            expected = item["git_blob"]
    if digest.hexdigest() != expected:
        raise ValueError("checksum mismatch")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["plan", "verify", "paths"])
    parser.add_argument("model", choices=models())
    parser.add_argument("root", type=Path)
    parser.add_argument("--minimax-draft", choices=("dspark", "dflash2", "target-only"),
                        help="MiniMax input on A (default DSpark) or target-only on B")
    parser.add_argument("--q397-draft", choices=("q4_k_m", "q8_0", "target-only"),
                        help="Qwen 397B DFlash precision on A or target-only on B")
    args = parser.parse_args()
    if args.q397_draft and args.model != "qwen35-397b-a17b":
        parser.error("--q397-draft requires qwen35-397b-a17b")
    if args.minimax_draft and args.model != "minimax-m31-flash":
        parser.error("--minimax-draft requires minimax-m31-flash")
    root = args.root.expanduser().resolve()
    files = list(entries(args.model, root, args.minimax_draft, args.q397_draft))
    if args.action == "paths":
        for key, path in paths(args.model, root, args.minimax_draft, args.q397_draft).items():
            print(f"{key} = {path}")
        return 0
    size = sum(f["size"] for _, _, f in files)
    print(f"# {len(files)} source files, {size:,} bytes before conversion", flush=True)
    failed = 0
    for folder, path, f in files:
        if args.action == "plan":
            print(shlex.join(["hf", "download", f["repo"], f["path"], "--revision",
                              f["revision"], "--local-dir", str(folder)]))
            continue
        try:
            verify(path, f)
        except (ValueError, OSError) as exc:
            print("FAIL", path.relative_to(root), exc, file=sys.stderr)
            failed += 1
        else:
            print("OK", path.relative_to(root), flush=True)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
