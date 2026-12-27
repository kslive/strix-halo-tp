"""Compile the offline GLM Q6_K checks with the flags of the user's own Laguna build."""
import argparse
import hashlib
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
SOURCE = "src/models/deepseek_v4_flash/kernels/rocm/mmq/mmvq.hip.cpp"
EXPECTED = "874c490a1201201b8cf09cc043072697be851205bf73b48833c2704a024a24cf"
MARKER = "// Dedicated MoE multi-token kernel."


def compile_args(build, source, test, out):
    commands = subprocess.check_output(["ninja", "-t", "commands", "gufo"], cwd=build, text=True)
    matches = [shlex.split(line) for line in commands.splitlines()
               if str(source) in line and "&&" not in line]
    if len(matches) != 1 or Path(matches[0][0]).name != "clang++":
        raise RuntimeError("expected one HIP compile command in a Ninja build of laguna")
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
    return cmd + ["-UNDEBUG", "-L" + str(rocm / "lib"), "-lamdhip64", "-o", str(out)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=REPO / "work" / "laguna")
    parser.add_argument("--build", type=Path, default=REPO / "build" / "laguna")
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
        harness = (HERE / "check.cpp").read_text()
        if args.sweep:
            harness = "#define TEST_SWEEP\n" + harness
        test.write_text(code.split(MARKER)[0] + harness)
        subprocess.run(compile_args(build, source, test, exe), cwd=build, check=True)
        if args.run:
            result = subprocess.run([str(exe)], cwd=build, text=True, stdout=subprocess.PIPE, check=True)
            print(result.stdout, end="")
            expected = "CHECK 192 2764800 0" if args.sweep else "CHECK 96 1382400 0"
            if result.stdout.splitlines()[-1] != expected or result.stdout.count("MEDIAN_US ") != 32:
                raise RuntimeError("unexpected comparison totals")


if __name__ == "__main__":
    main()
