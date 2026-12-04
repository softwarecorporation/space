"""Check ppt's exit status and both output streams against literal paper tape."""

from pathlib import Path
import subprocess
import sys


exe = Path(sys.argv[1]).resolve()
edge = b"___________\n"
cases = [
    ([], b"", b""),
    (["A", "", "B"], b"ignored", b"| o   .  o|\n| o   . o |\n"),
    ([" "], b"", b"|  o  .   |\n"),
    ([], b"\x00\xff", b"|     .   |\n|ooooo.ooo|\n"),
]
for args, stdin, rows in cases:
    run = subprocess.run([exe, *args], input=stdin, capture_output=True, timeout=5)
    actual = (run.returncode, run.stdout, run.stderr)
    expected = (0, edge + rows + edge, b"")
    if actual != expected:
        sys.exit(f"{args=}, {stdin=}: expected {expected!r}, got {actual!r}")
print(f"{exe.name}: {len(cases)} paper-tape cases passed")
