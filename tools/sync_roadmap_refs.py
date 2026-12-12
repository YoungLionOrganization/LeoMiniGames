#!/usr/bin/env python3
# SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
"""Synchronize numbered architecture ranges in the granular roadmap."""
import argparse
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ARCH = ROOT / "ARCHITECTURE.md"
ROAD = ROOT / "ROADMAP.md"
HEADING = re.compile(r"^#{2,6} (\d+(?:\.\d+)+)\s+")
ITEM = re.compile(r"^(\s*- \[[ xX]\] (\d+(?:\.\d+)+) .+?)(?: — \[Architecture L\d+[–-]L\d+\]\(ARCHITECTURE\.md#L\d+-L\d+\))?$")
PREAMBLE = re.compile(r"\[the shared architecture preamble\]\(ARCHITECTURE\.md#L1-L\d+\)")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    lines = ARCH.read_text(encoding="utf-8").splitlines()
    headings = [(i, m.group(1)) for i, line in enumerate(lines, 1)
                if (m := HEADING.match(line))]
    ranges = {}
    for index, (start, req) in enumerate(headings):
        if req in ranges:
            parser.error(f"duplicate architecture ID: {req}")
        end = headings[index + 1][0] - 1 if index + 1 < len(headings) else len(lines)
        while end > start and not lines[end - 1].strip():
            end -= 1
        ranges[req] = (start, end)
    if not headings:
        parser.error("no architecture requirements")
    old = ROAD.read_text(encoding="utf-8")
    updated = []
    seen = set()
    states = {}
    for line in old.splitlines():
        match = ITEM.match(line)
        if match:
            prefix, req = match.groups()
            if req not in ranges or req in seen:
                parser.error(f"unknown or duplicate roadmap ID: {req}")
            seen.add(req)
            states[req] = prefix.lstrip()[3].lower() == "x"
            start, end = ranges[req]
            line = f"{prefix} — [Architecture L{start}–L{end}](ARCHITECTURE.md#L{start}-L{end})"
        updated.append(line)
    if seen != set(ranges):
        parser.error(f"missing roadmap IDs: {sorted(set(ranges) - seen)}")
    for req, checked in states.items():
        if req.endswith(".0"):
            stem = req[:-1]
            children = [v for key, v in states.items()
                        if key.startswith(stem) and key != req and key.count(".") == req.count(".")]
        else:
            stem = req + "."
            children = [v for key, v in states.items()
                        if key.startswith(stem) and key.count(".") == req.count(".") + 1]
        if children and checked != all(children):
            parser.error(f"parent checkbox disagrees with children: {req}")
    result = "\n".join(updated) + "\n"
    result = PREAMBLE.sub(f"[the shared architecture preamble](ARCHITECTURE.md#L1-L{headings[0][0]-1})", result)
    if args.check:
        if result != old:
            parser.exit(1, "stale roadmap references; run tools/sync_roadmap_refs.py\n")
        print(f"Verified {len(seen)} architecture references.")
    elif result != old:
        ROAD.write_text(result, encoding="utf-8")

if __name__ == "__main__":
    main()
