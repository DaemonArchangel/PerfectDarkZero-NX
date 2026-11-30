#!/usr/bin/env python3
"""Compare game-facing SDK header availability in two checked-out trees.
This is a path inventory, not proof of ABI or behavior compatibility."""
import argparse
import pathlib
import re

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("baseline", type=pathlib.Path)
parser.add_argument("candidate", type=pathlib.Path)
parser.add_argument("--game", type=pathlib.Path, default=pathlib.Path(__file__).resolve().parents[1])
args = parser.parse_args()
for path in (args.baseline, args.candidate):
    if not (path / "include/rex").is_dir():
        parser.error(f"not an SDK checkout: {path}")

headers = set()
for path in (args.game / "src").rglob("*"):
    if path.suffix not in (".cpp", ".h", ".hpp"):
        continue
    headers.update(re.findall(r'^\s*#\s*include\s*[<"](rex/[^>"]+)[>"]', path.read_text(encoding="utf-8"), re.M))

print("Header | Baseline | Candidate")
print("--- | --- | ---")
missing = []
changed = []
for header in sorted(headers):
    a = args.baseline / "include" / header
    b = args.candidate / "include" / header
    state = "missing" if not b.is_file() else "present"
    if a.is_file() and b.is_file():
        state = "identical" if a.read_bytes() == b.read_bytes() else "different"
    if a.is_file() and not b.is_file():
        missing.append(header)
    elif state == "different":
        changed.append(header)
    print(f"{header} | {'present' if a.is_file() else 'missing'} | {state}")
print(f"\nHeaders: {len(headers)}; missing from candidate: {len(missing)}; changed: {len(changed)}.")
print("Manual API, linkage and runtime review required; no build attempted.")
