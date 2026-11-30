#!/usr/bin/env python3
"""Check individual patch file sections against the pristine PDZ SDK."""
import pathlib
import re
import subprocess
import sys
sdk, patches = map(pathlib.Path, sys.argv[1:])
print("# Horizon overlay applicability")
print("Independent checks against the pristine SDK; later patches may require earlier hunks.")
print("| Patch | File | Result |")
print("|---|---|---|")
for p in sorted((patches / "patches/rexglue-sdk").glob("000[34]-*.patch")):
    for part in re.split(rb"(?m)(?=^diff --git )", p.read_bytes()):
        if not part.startswith(b"diff --git "):
            continue
        file = part.splitlines()[0].decode().split(" b/", 1)[1]
        r = subprocess.run(["git", "-C", str(sdk), "apply", "--check", "-"], input=part, capture_output=True)
        print(f"| {p.name} | `{file}` | {'clean' if r.returncode == 0 else 'needs merge or prerequisite'} |")
print("\nNo patches applied. Clean applicability is not build or hardware verification.")
