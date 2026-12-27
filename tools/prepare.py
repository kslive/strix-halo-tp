#!/usr/bin/env python3
"""Check out a pinned public source tree and apply the pinned patches for one build."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
LOCK = json.loads((ROOT / "engines/lock.json").read_text())


def prepare(name, parent):
    pin = LOCK[name]
    out = parent / name
    layers = [LOCK[pin["base"]], pin] if "base" in pin else [pin]
    patches = []
    for layer in layers:
        patch = ROOT / layer["patch"]
        if (layer["commit"] != pin["commit"] or layer["upstream"] != pin["upstream"]
                or hashlib.sha256(patch.read_bytes()).hexdigest() != layer["sha256"]):
            raise ValueError(f"{name} source or patch checksum mismatch")
        patches.append(patch)
    if os.path.lexists(out):
        raise FileExistsError(f"Choose an empty destination. {out} already exists.")
    parent.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, GIT_LFS_SKIP_SMUDGE="1", GIT_TERMINAL_PROMPT="0")
    with tempfile.TemporaryDirectory(prefix=f".{name}-", dir=parent) as tmp:
        def git(*args):
            return subprocess.check_output(["git", *args], cwd=tmp, env=env, text=True)
        git("init", "--quiet")
        git("remote", "add", "origin", pin["upstream"])
        git("fetch", "--quiet", "--depth=1", "--no-tags", "origin", pin["commit"])
        git("checkout", "--quiet", "--detach", "FETCH_HEAD")
        if git("rev-parse", "HEAD").strip() != pin["commit"]:
            raise ValueError(f"{name} unexpected source commit")
        for patch in patches:
            git("apply", "--check", "--whitespace=nowarn", str(patch))
            git("apply", "--whitespace=nowarn", str(patch))
            git("apply", "--check", "--reverse", "--whitespace=nowarn", str(patch))
        Path(tmp).rename(out)
    print(f"{name}  {pin['commit']}  patched", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("names", choices=LOCK, nargs="+")
    parser.add_argument("--out", type=Path, default=ROOT / "work")
    args = parser.parse_args()
    for name in args.names:
        prepare(name, args.out.resolve())


if __name__ == "__main__":
    main()
