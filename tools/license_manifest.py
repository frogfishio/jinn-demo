#!/usr/bin/env python3
# SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
# SPDX-License-Identifier: MIT
"""Regenerate or verify LICENSE-MANIFEST.json.

The manifest lists, by path and SHA-256, every file in this repository that
the MIT License in LICENSE covers. A file that is not listed is not covered.

    python3 tools/license_manifest.py generate   # rewrite the manifest
    python3 tools/license_manifest.py verify     # exit 1 on any problem
    python3 tools/license_manifest.py list       # the files that must be listed

The set of files is what git would track (tracked plus untracked files that
are not ignored), or, outside a git checkout, every file except .git/ and
build/ directories. The manifest itself is not listed.

verify fails on: a file that is not listed, a listed file that is missing, a
hash that does not match, a file that can hold comments but lacks the MIT
licence and copyright lines (or carries another SPDX licence), and a file
type with no marking rule. generate refuses to list a file that verify would
reject for its marking. Standard library only.
"""

import hashlib
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MANIFEST = "LICENSE-MANIFEST.json"
# Spelled in two parts so that this file's own source has no other licence line.
SPDX_KEY = "SPDX-" "License-Identifier:"
LICENCE_LINE = SPDX_KEY + " MIT"
COPYRIGHT_LINE = "SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft"
HEADER_LINES = 12  # the marking must appear in the first lines of a file

# File types that can hold a comment, so must carry the two lines in-file.
COMMENT_SUFFIXES = {".c", ".h", ".css", ".sh", ".py", ".xhtml", ".xml", ".md", ".txt", ".cmake"}
COMMENT_NAMES = {".gitignore", "CMakeLists.txt"}
# Files that cannot carry the lines and are covered by this manifest alone.
MANIFEST_ONLY = {"LICENSE": "the licence text itself"}


def repo_files():
    """Paths (relative, '/'-separated, sorted) that the manifest must cover."""
    try:
        out = subprocess.run(
            ["git", "-C", ROOT, "ls-files", "-z", "--cached", "--others", "--exclude-standard"],
            check=True, capture_output=True,
        ).stdout.decode("utf-8")
        paths = [p for p in out.split("\0") if p]
        paths = [p for p in paths if os.path.isfile(os.path.join(ROOT, p))]
    except (OSError, subprocess.CalledProcessError):
        paths = []
        for dirpath, dirnames, filenames in os.walk(ROOT):
            dirnames[:] = [d for d in dirnames if d not in (".git", "build")]
            for name in filenames:
                rel = os.path.relpath(os.path.join(dirpath, name), ROOT)
                paths.append(rel.replace(os.sep, "/"))
    return sorted(p for p in paths if p != MANIFEST)


def sha256(path):
    h = hashlib.sha256()
    with open(os.path.join(ROOT, path), "rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def marking_kind(path):
    name = path.rsplit("/", 1)[-1]
    if path in MANIFEST_ONLY:
        return "manifest"
    if name in COMMENT_NAMES or os.path.splitext(name)[1] in COMMENT_SUFFIXES:
        return "in-file"
    return None


def marking_problems(path):
    """Why `path` is not correctly marked, or [] when it is."""
    kind = marking_kind(path)
    if kind is None:
        return [f"{path}: no marking rule for this file type (add one before adding the file)"]
    if kind == "manifest":
        return []
    with open(os.path.join(ROOT, path), "rb") as f:
        text = f.read().decode("utf-8", errors="replace")
    head = "\n".join(text.splitlines()[:HEADER_LINES])
    problems = []
    if LICENCE_LINE not in head:
        problems.append(f"{path}: no '{LICENCE_LINE}' in its first {HEADER_LINES} lines")
    if COPYRIGHT_LINE not in head:
        problems.append(f"{path}: no '{COPYRIGHT_LINE}' in its first {HEADER_LINES} lines")
    for line in text.splitlines():
        i = line.find(SPDX_KEY)
        if i >= 0:
            m = re.match(r"\s*([A-Za-z0-9.+-]+)", line[i + len(SPDX_KEY):])
            if not m or m.group(1) != "MIT":
                problems.append(f"{path}: carries another licence identifier: {line.strip()}")
    return problems


def generate():
    files = repo_files()
    problems = [p for path in files for p in marking_problems(path)]
    if problems:
        print("\n".join(problems), file=sys.stderr)
        print(f"refusing to write {MANIFEST}: {len(problems)} marking problem(s)", file=sys.stderr)
        return 1
    entries = []
    for path in files:
        entry = {"path": path, "sha256": sha256(path), "marking": marking_kind(path)}
        if path in MANIFEST_ONLY:
            entry["reason"] = MANIFEST_ONLY[path]
        entries.append(entry)
    manifest = {
        "licence": "MIT",
        "licence_file": "LICENSE",
        "copyright": "Copyright (C) Alexander R. Croft",
        "scope": "Only the files listed here are covered by the MIT License in LICENSE. "
                 "The jinn SDK (libraries, headers, compiler, component resources, fonts) "
                 "is not part of this repository and is not covered.",
        "files": entries,
    }
    with open(os.path.join(ROOT, MANIFEST), "w", encoding="utf-8", newline="\n") as f:
        json.dump(manifest, f, indent=2)
        f.write("\n")
    print(f"wrote {MANIFEST}: {len(entries)} files")
    return 0


def verify():
    try:
        with open(os.path.join(ROOT, MANIFEST), encoding="utf-8") as f:
            manifest = json.load(f)
    except (OSError, ValueError) as e:
        print(f"{MANIFEST}: cannot read: {e}", file=sys.stderr)
        return 1
    listed = {e["path"]: e for e in manifest.get("files", [])}
    present = repo_files()
    problems = []
    for path in present:
        if path not in listed:
            problems.append(f"{path}: not listed in {MANIFEST}")
    for path, entry in sorted(listed.items()):
        if not os.path.isfile(os.path.join(ROOT, path)):
            problems.append(f"{path}: listed in {MANIFEST} but missing")
            continue
        if path not in present:
            problems.append(f"{path}: listed in {MANIFEST} but ignored or outside the tracked set")
        if sha256(path) != entry.get("sha256"):
            problems.append(f"{path}: SHA-256 does not match {MANIFEST}")
        if entry.get("marking") != marking_kind(path):
            problems.append(f"{path}: marking in {MANIFEST} is {entry.get('marking')!r}, "
                            f"expected {marking_kind(path)!r}")
    for path in present:
        problems.extend(marking_problems(path))
    if problems:
        print("\n".join(problems), file=sys.stderr)
        print(f"manifest check FAILED: {len(problems)} problem(s)", file=sys.stderr)
        return 1
    print(f"manifest ok: {len(listed)} files listed, hashes and markings match")
    return 0


def main(argv):
    if len(argv) != 2 or argv[1] not in ("generate", "verify", "list"):
        print(__doc__.strip().splitlines()[0], file=sys.stderr)
        print("usage: license_manifest.py generate|verify|list", file=sys.stderr)
        return 2
    if argv[1] == "list":
        print("\n".join(repo_files()))
        return 0
    return generate() if argv[1] == "generate" else verify()


if __name__ == "__main__":
    sys.exit(main(sys.argv))
