"""Compile the offline Q8 checks with the flags of the user's own Gufo RX4 build."""
import argparse
import hashlib
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
SOURCE = "src/families/qwen/qwen4exp_mmq/mmvq.hip.cpp"
EXPECTED = "72ce7714e9d87d62460c0bba5a8e8fe9cd8f233da57c994ab88efed927f74cc7"
MARKER = "// Integer matrix products reuse"


def compile_args(build, source, test, out, sweep):
    commands = subprocess.check_output(["ninja", "-t", "commands", "gufo"], cwd=build, text=True)
    matches = [shlex.split(line) for line in commands.splitlines()
               if str(source) in line and "&&" not in line]
    if len(matches) != 1 or Path(matches[0][0]).name != "clang++":
        raise RuntimeError("expected one HIP compile command in a Ninja build of gufo-rx4")
    cmd = matches[0]
    for key in ("-MT", "-MF", "-o"):
        if key in cmd:
            pos = cmd.index(key)
            del cmd[pos:pos + 2]
    for key in ("-c", "-MD", "-MMD"):
        if key in cmd:
            cmd.remove(key)
    cmd[cmd.index(str(source))] = str(test)
    cmd.insert(1, "-I" + str(source.parent))
    rocm = Path(os.environ.get("ROCM_PATH", "/opt/rocm")).resolve()
    if sweep:
        cmd.append("-DTEST_SWEEP")
    return cmd + ["-UNDEBUG", "-L" + str(rocm / "lib"), "-lamdhip64", "-o", str(out)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=REPO / "work" / "gufo-rx4")
    parser.add_argument("--build", type=Path, default=REPO / "build" / "gufo-rx4")
    parser.add_argument("--patched-copy", type=Path, help="an exact patched copy, for out-of-tree testing")
    parser.add_argument("--sweep", action="store_true", help="test the component kernels instead of the selector")
    parser.add_argument("--run", action="store_true", help="also run on an idle gfx1151")
    args = parser.parse_args()
    build = args.build.resolve()
    source = (args.source / SOURCE).resolve()
    raw = (args.patched_copy or source).read_bytes()
    if hashlib.sha256(raw).hexdigest() != EXPECTED:
        raise ValueError("apply rows.patch to the prepared RX4 tree first")
    code = raw.decode("utf-8")
    if code.count(MARKER) != 1:
        raise ValueError("unexpected source layout")
    with tempfile.TemporaryDirectory(dir=build) as tmp:
        test = Path(tmp) / "check.hip.cpp"
        exe = Path(tmp) / "check"
        test.write_text(code.split(MARKER)[0] + (HERE / "check.cpp").read_text())
        subprocess.run(compile_args(build, source, test, exe, args.sweep), cwd=build, check=True)
        if args.run:
            result = subprocess.run([str(exe)], cwd=build, text=True, stdout=subprocess.PIPE, check=True)
            print(result.stdout, end="")
            expected = "CHECK 207 1293408 0" if args.sweep else "CHECK 99 643248 0"
            if result.stdout.splitlines()[-1] != expected or result.stdout.count("MEDIAN_US ") != 18:
                raise RuntimeError("unexpected comparison totals")


if __name__ == "__main__":
    main()
