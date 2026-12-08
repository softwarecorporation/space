"""Run on macOS; only a completed launch with exact output is a pass."""

from pathlib import Path
import subprocess
import sys

here = Path(__file__).resolve().parent
try:
    run = subprocess.run([here / "dispatch-worker.macho"], stdin=subprocess.DEVNULL,
                         capture_output=True, timeout=10)
except subprocess.TimeoutExpired:
    sys.exit("dispatch worker: no completion before the host deadline")
if (run.returncode, run.stdout, run.stderr) != (0, (here / "expected.txt").read_bytes(), b""):
    sys.exit(f"dispatch worker: exit {run.returncode}, stdout {run.stdout!r}, stderr {run.stderr!r}")
print("dispatch worker: exact output and exit 0")
