#!/bin/sh
# SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
# SPDX-License-Identifier: MIT
#
# Build the render tool against the jinn SDK (once against the shared library,
# once against the static one) and run it over the sample documents, checking
# the frames it writes and the diagnostics it prints.
#
#   JINN_SDK_DIR=/path/to/jinn-sdk-<version>-macos-arm64 sh build.sh [dynamic|static|both]
#
# The SDK is found only through JINN_SDK_DIR. Everything this script writes
# goes under ./build. Exit status 0 means every requested link mode built and
# every check passed and, for "both", the two builds wrote identical frames and
# printed identical output.
set -eu

here=$(cd "$(dirname "$0")" && pwd)
name=render
if [ -z "${JINN_SDK_DIR:-}" ]; then
  echo "$name: set JINN_SDK_DIR to the unpacked jinn SDK (the directory holding bin/jinnc)" >&2
  exit 2
fi
sdk=$(cd "$JINN_SDK_DIR" && pwd)
if [ ! -x "$sdk/bin/jinnc" ] || [ ! -f "$sdk/sdk/include/jinn.h" ]; then
  echo "$name: $sdk does not look like a jinn SDK (no bin/jinnc or sdk/include/jinn.h)" >&2
  exit 2
fi
build="$here/build"
cc=${CC:-cc}
cflags="-std=c99 -Wall -Wextra -Werror -pedantic -O2"
mode=${1:-both}
case $mode in
  dynamic|static|both) ;;
  *) echo "usage: sh build.sh [dynamic|static|both]" >&2; exit 2 ;;
esac

mkdir -p "$build"
echo "== $("$sdk/bin/jinnc" --version)"

# The compiled-page sample: jinnc writes the flat document (initial state,
# components expanded, styles merged) that the tool then renders.
rm -rf "$build/static"
"$sdk/bin/jinnc" build "$here/samples/page.xhtml" --out "$build/static" \
  --components "$sdk/sdk/share/jinn/components" >/dev/null
[ -f "$build/static/page.xhtml" ] || { echo "$name: jinnc wrote no page.xhtml" >&2; exit 1; }

fail() { echo "$name: FAIL: $1" >&2; exit 1; }

# A frame file must be a P6 PPM whose size matches its header and whose
# pixels are not all one colour.
check_frame() { # check_frame <file> <width> <height> <tool output>
  want=$(printf 'P6\n%s %s\n255\n' "$2" "$3" | wc -c)
  want=$((want + $2 * $3 * 3))
  got=$(wc -c < "$1")
  [ "$got" -eq "$want" ] || fail "$1 is $got bytes, expected $want for $2x$3"
  [ "$(head -c 2 "$1")" = P6 ] || fail "$1 is not a P6 PPM"
  printf '%s\n' "$4" | grep -q "frame: $2x$3 pixels" || fail "the tool did not report a $2x$3 frame"
  if printf '%s\n' "$4" | grep -q ', 1 colours'; then fail "$1 is a blank frame"; fi
}

run_checks() { # run_checks <exe> <outdir>
  exe=$1
  out=$2
  rm -rf "$out"
  mkdir -p "$out"
  cd "$out"
  out=.
  log="$out/session.log"
  : > "$log"
  say() { printf '%s\n' "$*" >> "$log"; }

  # 1. A plain document at the default size.
  res=$("$exe" "$here/samples/hello.xhtml" --out "$out/hello.ppm" 2>&1) || fail "hello failed: $res"
  say "== hello.xhtml"; say "$res"
  check_frame "$out/hello.ppm" 480 640 "$res"
  printf '%s\n' "$res" | grep -q 'diagnostics: 0' || fail "hello.xhtml should render without diagnostics"

  # 2. Size and scale: 240x200 CSS px at scale 2 is a 480x400 frame.
  res=$("$exe" "$here/samples/hello.xhtml" --width 240 --height 200 --scale 2 --out "$out/hello2x.ppm" 2>&1) ||
    fail "scaled render failed: $res"
  say "== hello.xhtml --width 240 --height 200 --scale 2"; say "$res"
  check_frame "$out/hello2x.ppm" 480 400 "$res"

  # 3. A deliberately wrong document: it still renders, and says what was wrong.
  res=$("$exe" "$here/samples/wrong-style.xhtml" --width 320 --height 160 --out "$out/wrong.ppm" 2>&1) ||
    fail "wrong-style failed: $res"
  say "== wrong-style.xhtml"; say "$res"
  check_frame "$out/wrong.ppm" 320 160 "$res"
  printf '%s\n' "$res" | grep -q 'diagnostic: unknown_property .*property="colr"' ||
    fail "the misspelt property colr was not reported"
  printf '%s\n' "$res" | grep -q 'diagnostic: invalid_value' || fail "the invalid padding value was not reported"
  printf '%s\n' "$res" | grep -q 'diagnostics: 2' || fail "expected exactly two diagnostics"
  status=0
  "$exe" "$here/samples/wrong-style.xhtml" --width 320 --height 160 --strict --out "$out/strict.ppm" >/dev/null 2>&1 || status=$?
  [ "$status" -eq 3 ] || fail "--strict should exit 3 on diagnostics, exited $status"
  say "--strict exits 3 on diagnostics"

  # 4. A compiled page (jinnc's static output), with the Kit's look.
  res=$("$exe" "$build/static/page.xhtml" --width 480 --height 260 --kit --theme cupertino --scheme light \
        --out "$out/page-light.ppm" 2>&1) || fail "page (light) failed: $res"
  say "== page.xhtml (compiled) --theme cupertino --scheme light"; say "$res"
  check_frame "$out/page-light.ppm" 480 260 "$res"
  printf '%s\n' "$res" | grep -q 'diagnostics: 0' || fail "the compiled page should render without diagnostics"
  res=$("$exe" "$build/static/page.xhtml" --width 480 --height 260 --theme cupertino --scheme dark \
        --out "$out/page-dark.ppm" 2>&1) || fail "page (dark) failed: $res"
  say "== page.xhtml (compiled) --theme cupertino --scheme dark"; say "$res"
  check_frame "$out/page-dark.ppm" 480 260 "$res"
  cmp -s "$out/page-light.ppm" "$out/page-dark.ppm" && fail "light and dark frames of the page are identical"
  res=$("$exe" "$build/static/page.xhtml" --width 480 --height 260 --out "$out/page-nokit.ppm" 2>&1) ||
    fail "page without --kit failed: $res"
  say "== page.xhtml (compiled), no Kit"; say "$res"
  cmp -s "$out/page-nokit.ppm" "$out/page-light.ppm" && fail "the Kit stylesheet changed nothing in the page"

  # 5. A document that does not parse: exit 1, line and column named.
  printf '<main xmlns="jinn:document:1">\n  <p>caf&eacute;</p>\n</main>\n' > "$out/broken.xhtml"
  status=0
  res=$("$exe" "$out/broken.xhtml" --out "$out/broken.ppm" 2>&1) || status=$?
  say "== broken.xhtml"; say "$res"
  [ "$status" -eq 1 ] || fail "a document that does not parse should exit 1, exited $status"
  printf '%s\n' "$res" | grep -q 'line 2, column' || fail "the parse error did not name its line"
  printf '%s\n' "$res" | grep -q unknown_entity || fail "the parse error did not name its code"
  [ ! -e "$out/broken.ppm" ] || fail "a frame was written for a document that does not parse"

  # 6. Usage errors exit 2 and a missing file exits 1.
  status=0; "$exe" >/dev/null 2>&1 || status=$?
  [ "$status" -eq 2 ] || fail "no document should exit 2, exited $status"
  status=0; "$exe" "$here/samples/hello.xhtml" --width 0 >/dev/null 2>&1 || status=$?
  [ "$status" -eq 2 ] || fail "--width 0 should exit 2, exited $status"
  status=0; "$exe" "$out/missing.xhtml" >/dev/null 2>&1 || status=$?
  [ "$status" -eq 1 ] || fail "a missing file should exit 1, exited $status"
  say "usage errors and a missing file are reported"
  echo "$name: all checks passed ($3 build)"
}

build_one() {
  exe="$build/$name-$1"
  if [ "$1" = dynamic ]; then
    $cc $cflags -I "$sdk/sdk/include" "$here/render.c" \
      -L "$sdk/sdk/lib" -ljinn -Wl,-rpath,"$sdk/sdk/lib" -o "$exe"
    otool -L "$exe" | grep -q '@rpath/libjinn.dylib' ||
      { echo "$name: $exe does not load libjinn.dylib" >&2; exit 1; }
  else
    $cc $cflags -I "$sdk/sdk/include" "$here/render.c" \
      "$sdk/sdk/lib/libjinn.a" -framework CoreFoundation -liconv -lm -o "$exe"
    if otool -L "$exe" | grep -q libjinn; then
      echo "$name: $exe should not load libjinn dynamically" >&2; exit 1
    fi
  fi
  echo "== $name ($1): $exe"
  # The tool finds the fonts through JINN_SDK_DIR when --fonts is not given.
  JINN_SDK_DIR="$sdk" run_checks "$exe" "$build/out-$1" "$1"
}

if [ "$mode" = dynamic ] || [ "$mode" = both ]; then build_one dynamic; fi
if [ "$mode" = static ] || [ "$mode" = both ]; then build_one static; fi

if [ "$mode" = both ]; then
  cmp -s "$build/out-dynamic/session.log" "$build/out-static/session.log" ||
    { echo "$name: the output differs between dynamic and static builds" >&2; exit 1; }
  for f in "$build"/out-dynamic/*.ppm; do
    cmp -s "$f" "$build/out-static/$(basename "$f")" ||
      { echo "$name: $(basename "$f") differs between dynamic and static builds" >&2; exit 1; }
  done
  echo "$name: dynamic and static runs produced identical frames and output"
fi
