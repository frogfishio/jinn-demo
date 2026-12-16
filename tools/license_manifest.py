#!/usr/bin/env python3
# SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
# SPDX-License-Identifier: MIT
"""Regenerate or verify LICENSE-MANIFEST.json.

The manifest lists, by path and SHA-256, every file in this repository that
the MIT License in LICENSE covers. A file that is not listed is not covered.

    python3 tools/license_manifest.py generate   # rewrite the manifest
    python3 tools/license_manifest.py verify     # exit 1 on any problem
    python3 tools/license_manifest.py list       # the MIT-covered files that must be listed
    python3 tools/license_manifest.py list --all # those plus the named third-party files

The set of files is what git would track (tracked plus untracked files that
are not ignored), or, outside a git checkout, every file except .git/ and
build/ directories. The manifest itself is not listed.

THIRD_PARTY below is the only exception to "everything here is MIT": a fixed
allowlist of named files (never a pattern or a directory) that keep their own
licence. They are listed in the manifest's separate "third_party" section with
their SHA-256, licence identifier, licence-text path and origin, and are not
in the MIT "files" list. verify fails if one is missing, changed, has no
licence file, is listed on the wrong side, or if any other file of a type with
no marking rule (another font, say) is present.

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


# Named third-party files: path -> (licence id, licence-text path, origin).
# Exactly these paths; extend by adding a path, never a pattern.
THIRD_PARTY = {
    "demos/guest-checkin/fonts/NotoSansArabic.ttf": (
        "OFL-1.1", "demos/guest-checkin/fonts/OFL.txt",
        "Noto Sans Arabic, The Noto Project Authors (https://github.com/notofonts/arabic)"),
    "demos/guest-checkin/fonts/OFL.txt": (
        "OFL-1.1", "demos/guest-checkin/fonts/OFL.txt",
        "SIL Open Font License 1.1, the licence text shipped with Noto Sans Arabic"),
}


def all_files():
    """Every path git would track, MIT-covered or third-party, sorted."""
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


def repo_files():
    """Paths (sorted) that the MIT `files` list must cover."""
    return [p for p in all_files() if p not in THIRD_PARTY]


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
    missing = [p for p in sorted(THIRD_PARTY) if p not in all_files()]
    if missing:
        print("\n".join(f"{p}: allowlisted third-party file is missing" for p in missing),
              file=sys.stderr)
        print(f"refusing to write {MANIFEST}: third-party file(s) missing", file=sys.stderr)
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
                 "is not part of this repository and is not covered. "
                 "Files in the \"third_party\" section are not covered by the MIT License; "
                 "each carries the licence named in its entry.",
        "files": entries,
        "third_party": [
            {"path": p, "sha256": sha256(p), "licence": THIRD_PARTY[p][0],
             "licence_file": THIRD_PARTY[p][1], "origin": THIRD_PARTY[p][2]}
            for p in sorted(THIRD_PARTY)
        ],
    }
    with open(os.path.join(ROOT, MANIFEST), "w", encoding="utf-8", newline="\n") as f:
        json.dump(manifest, f, indent=2)
        f.write("\n")
    print(f"wrote {MANIFEST}: {len(entries)} files, {len(THIRD_PARTY)} third-party")
    return 0


def third_party_problems(manifest, listed):
    """Check the "third_party" section against THIRD_PARTY and the tree."""
    problems = []
    on_disk = set(all_files())
    section = manifest.get("third_party", [])
    entries = {e.get("path"): e for e in section}
    if len(entries) != len(section):
        problems.append('third_party: a path is listed twice')
    for path in sorted(entries):
        if path not in THIRD_PARTY:
            problems.append(f"{path}: in third_party but not on the allowlist in tools/license_manifest.py")
    for path in sorted(listed):
        if path in THIRD_PARTY:
            problems.append(f"{path}: third-party file listed under the MIT files")
    for path, (licence, licence_file, origin) in sorted(THIRD_PARTY.items()):
        if path not in on_disk:
            problems.append(f"{path}: allowlisted third-party file is missing")
        if licence_file not in on_disk:
            problems.append(f"{path}: its licence file {licence_file} is missing")
        entry = entries.get(path)
        if entry is None:
            problems.append(f"{path}: allowlisted third-party file is not in {MANIFEST} third_party")
            continue
        if path in on_disk and sha256(path) != entry.get("sha256"):
            problems.append(f"{path}: SHA-256 does not match {MANIFEST} third_party")
        for key, want in (("licence", licence), ("licence_file", licence_file), ("origin", origin)):
            if entry.get(key) != want:
                problems.append(f"{path}: third_party {key} is {entry.get(key)!r}, expected {want!r}")
    return problems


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
    problems.extend(third_party_problems(manifest, listed))
    if problems:
        print("\n".join(problems), file=sys.stderr)
        print(f"manifest check FAILED: {len(problems)} problem(s)", file=sys.stderr)
        return 1
    print(f"manifest ok: {len(listed)} files listed, {len(THIRD_PARTY)} third-party files "
          "checked, hashes and markings match")
    return 0


def main(argv):
    if len(argv) == 3 and argv[1:] == ["list", "--all"]:
        print("\n".join(all_files()))
        return 0
    if len(argv) != 2 or argv[1] not in ("generate", "verify", "list"):
        print(__doc__.strip().splitlines()[0], file=sys.stderr)
        print("usage: license_manifest.py generate|verify|list [--all]", file=sys.stderr)
        return 2
    if argv[1] == "list":
        print("\n".join(repo_files()))
        return 0
    return generate() if argv[1] == "generate" else verify()


if __name__ == "__main__":
    sys.exit(main(sys.argv))
