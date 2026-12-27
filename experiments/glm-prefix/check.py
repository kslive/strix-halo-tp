"""Extract and test the selector from the published patch, using a local C++20 compiler."""
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parent
lines = (root / "prefix.patch").read_text().splitlines()
start = next(i for i, t in enumerate(lines) if t.startswith("+static unsigned StrixPrefix("))
end = lines.index("+}", start) + 1
body = lines[start:end]
if not all(t.startswith("+") for t in body):
    raise ValueError("the policy must be a contiguous insertion")
with tempfile.TemporaryDirectory() as work:
    out = Path(work)
    (out / "prefix.inc").write_text("".join(t[1:] + "\n" for t in body))
    exe = out / "check"
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++20", "-O2", "-UNDEBUG",
                    "-I", str(out), str(root / "check.cpp"), "-o", str(exe)], check=True)
    for mode in range(6):
        env = dict(os.environ, STRIX_GLM_PREFIX=str(mode))
        subprocess.run([str(exe), str(mode)], env=env, check=True)
    for bad in ("", "01", "-1", "6", "4x"):
        subprocess.run([str(exe), "0"], env=dict(os.environ, STRIX_GLM_PREFIX=bad), check=True)
print("420000 seeded input cases across six policies. Invalid modes select the original policy.")
