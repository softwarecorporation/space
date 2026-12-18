# Space CI

Keep one unquoted `inauguration-ref: <40-character SHA>` line in `ci.yml`. `.agents/setup` reads it for native builds. Keep the website checkout on a revision that builds both x86_64 and i386 guests.

The shared recipe runs `test-command` as one Bash step. Keep gates as separate commands so the failure annotation names the failing check. Verify a forced failure stops the sequence with its original exit code.
