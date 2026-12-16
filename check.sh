#!/bin/sh
# SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
# SPDX-License-Identifier: MIT
#
# The repository check: licence manifest, forbidden content, then every demo
# built and run against the SDK in both link modes.
#
#   JINN_SDK_DIR=/path/to/jinn-sdk-<version>-macos-arm64 sh check.sh [--no-build]
#
# --no-build runs only the manifest and content checks. Exit status 0 means
# everything checked passed; the summary at the end lists each stage.
set -u

here=$(cd "$(dirname "$0")" && pwd)
cd "$here" || exit 2
build=1
[ "${1:-}" = --no-build ] && build=0

if [ -z "${JINN_SDK_DIR:-}" ]; then
  echo "check: set JINN_SDK_DIR to the unpacked jinn SDK (the directory holding bin/jinnc)" >&2
  exit 2
fi
sdk=$(cd "$JINN_SDK_DIR" && pwd) || exit 2
if [ ! -d "$sdk/sdk/share/jinn" ] || [ ! -x "$sdk/bin/jinnc" ]; then
  echo "check: $sdk does not look like a jinn SDK (no bin/jinnc or sdk/share/jinn)" >&2
  exit 2
fi

failed=""
summary=""
pass() { summary="$summary
  ok    $1"; }
fail() { summary="$summary
  FAIL  $1"; failed="$failed $1"; }

tmp=$(mktemp -d "${TMPDIR:-/tmp}/jinn-demo-check.XXXXXX") || exit 2
trap 'rm -rf "$tmp"' EXIT

# ---- 1. licence manifest -----------------------------------------------------
echo "== licence manifest"
if python3 tools/license_manifest.py verify; then pass "licence manifest"; else fail "licence manifest"; fi

# ---- 2. forbidden content ----------------------------------------------------
# Patterns are written with a bracket so that this file does not match itself.
# More patterns can be supplied in a file named by JINN_DEMO_PRIVATE_PATTERNS,
# one "label<TAB>extended regex" per line (# lines and blank lines ignored).
echo "== forbidden content"
# "files" is the MIT-covered set; "files-all" adds the named third-party files
# (tools/license_manifest.py), which keep their own licence. Every scan covers
# both except the licence-identifier one: a third-party licence text legitimately
# names another licence.
python3 tools/license_manifest.py list > "$tmp/files" || exit 2
python3 tools/license_manifest.py list --all > "$tmp/files-all" || exit 2
: > "$tmp/hits"
list="$tmp/files-all"
scan() { # scan <label> <extended regex>; reads the file list named by $list
  while IFS= read -r f; do
    grep -nE -- "$2" "$f" 2>/dev/null | sed "s|^|$f:|" | while IFS= read -r hit; do
      printf '%s: %s\n' "$1" "$hit"
    done
  done < "$list" >> "$tmp/hits"
}
scan "home directory path"          '/Use[r]s/|/hom[e]/[a-z]|C:\\Use[r]s'
scan "scratch path"                 '/privat[e]/tmp|/var/folder[s]/'
list="$tmp/files"
scan "other licence identifier"     'LicenseRe[f]-|SPDX-License-Identifie[r]:[[:space:]]*([^M[:space:]]|M[^I]|MI[^T])'
list="$tmp/files-all"
scan "credential"                   'BEGIN [A-Z ]*PRIVAT[E] KEY|(api|secret)_?ke[y] *[:=]|passwor[d] *[:=]'
if [ -n "${JINN_DEMO_PRIVATE_PATTERNS:-}" ]; then
  if [ ! -r "$JINN_DEMO_PRIVATE_PATTERNS" ]; then
    echo "check: cannot read JINN_DEMO_PRIVATE_PATTERNS file" >&2
    exit 2
  fi
  n=0
  tab=$(printf '\t')
  while IFS="$tab" read -r label re; do
    case $label in ''|'#'*) continue ;; esac
    [ -n "$re" ] || { echo "check: pattern line without a regex: $label" >&2; exit 2; }
    scan "$label" "$re"
    n=$((n + 1))
  done < "$JINN_DEMO_PRIVATE_PATTERNS"
  echo "additional content patterns: $n applied"
else
  echo "additional content patterns: not supplied"
fi
# Generated output or build products must never be part of the tree.
grep -nE '(^|/)(build|gen)/|[.](ppm|o|a|dylib)$' "$tmp/files-all" | sed 's/^/generated or build output: /' >> "$tmp/hits"
# No file may be a byte-identical copy of anything in the SDK (component
# templates, schemas, stylesheets, fonts, headers, samples).
# (The SDK's LICENSES/MIT.txt is the standard MIT text, which is also this
# repository's LICENSE, so it is left out of the comparison.)
find "$sdk" -type f -size +0 ! -path "$sdk/LICENSES/*" -exec shasum -a 256 {} + | awk '{print $1}' | sort -u > "$tmp/sdk-hashes"
while IFS= read -r f; do
  [ -s "$f" ] || continue
  h=$(shasum -a 256 "$f" | awk '{print $1}')
  if grep -qx "$h" "$tmp/sdk-hashes"; then
    echo "copy of an SDK file: $f" >> "$tmp/hits"
  fi
done < "$tmp/files-all"
if [ -s "$tmp/hits" ]; then
  cat "$tmp/hits" >&2
  fail "forbidden content ($(wc -l < "$tmp/hits" | tr -d ' ') hit(s))"
else
  echo "no forbidden content in $(wc -l < "$tmp/files-all" | tr -d ' ') files"
  pass "forbidden content"
fi

# ---- 3. every demo, dynamic and static ---------------------------------------
if [ $build = 1 ]; then
  for d in demos/todo-c demos/hello-c demos/components demos/todo-rc \
           demos/lesson-01-first-app demos/lesson-02-actions demos/lesson-03-text-entry \
           demos/lesson-04-choices demos/lesson-05-keyed-lists demos/lesson-06-tabs \
           demos/lesson-07-dialogs demos/lesson-08-numbers demos/lesson-09-sliders \
           demos/lesson-10-calendar demos/lesson-11-suggestions demos/lesson-12-workspace \
           demos/lesson-13-theme-switching demos/lesson-14-notes-app demos/forms \
           demos/render demos/gallery demos/notebook demos/trip-planner \
           demos/workshop-signup demos/home-climate demos/phone-support-desk \
           demos/guest-checkin; do
    echo "== $d"
    if JINN_SDK_DIR="$sdk" sh "$d/build.sh" both > "$tmp/log" 2>&1; then
      tail -n 1 "$tmp/log"
      pass "$d (dynamic and static)"
    else
      tail -n 40 "$tmp/log" >&2
      fail "$d"
    fi
  done
fi

echo
echo "summary:$summary"
if [ -n "$failed" ]; then
  echo "check FAILED"
  exit 1
fi
echo "check passed"
