#!/bin/sh
# SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
# SPDX-License-Identifier: MIT
#
# Compile app.xhtml to C with the SDK's jinnc, build the program against
# the jinn SDK and run its scripted session.
#
#   JINN_SDK_DIR=/path/to/jinn-sdk-<version>-macos-arm64 sh build.sh [dynamic|static|both]
#
# The SDK is found only through JINN_SDK_DIR; the Core components, fonts and
# the component stylesheet are read in place from the SDK. Everything this
# script writes, including the generated C, goes under ./build. Exit status 0
# means every requested link mode built, ran and passed its own checks, the
# generated C also compiles as C++17, and (for "both") the two runs produced
# the same transcript and the same frames.
set -eu

here=$(cd "$(dirname "$0")" && pwd)
name=lesson-14-notes-app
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
gen="$build/gen"
cc=${CC:-cc}
cflags="-std=c99 -Wall -Wextra -Werror -pedantic -O2"
mode=${1:-both}

case $mode in
  dynamic|static|both) ;;
  *) echo "usage: sh build.sh [dynamic|static|both]" >&2; exit 2 ;;
esac

mkdir -p "$build"
echo "== $("$sdk/bin/jinnc" --version)"

# 1. The page and the Core components it uses, compiled to C. The page's
# @include("jinn:core/...") reads the SDK's schema file from --components.
rm -rf "$gen"
"$sdk/bin/jinnc" build "$here/app.xhtml" --target c --out "$gen" \
  --components "$sdk/sdk/share/jinn/components" >/dev/null

# 2. The generated C is also valid C++17 (the headers declare C linkage).
if command -v c++ >/dev/null 2>&1; then
  for f in "$gen"/*.c; do
    c++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only -x c++ -I "$sdk/sdk/include" -I "$gen" "$f"
  done
  echo "$name: generated C compiles as C++17"
fi

# 3. The program: the application's own files (main.c and the handlers use jinn;
# notebook.c, json.c and storage.c are plain C99) plus the generated code,
# linked to one library.
build_one() {
  exe="$build/$name-$1"
  out="$build/out-$1"
  if [ "$1" = dynamic ]; then
    $cc $cflags -I "$sdk/sdk/include" -I "$gen" "$here/main.c" "$here/handlers.c" "$here/notebook.c" "$here/json.c" "$here/storage.c" "$gen"/*.c \
      -L "$sdk/sdk/lib" -ljinn -Wl,-rpath,"$sdk/sdk/lib" -o "$exe"
    otool -L "$exe" | grep -q '@rpath/libjinn.dylib' ||
      { echo "$name: $exe does not load libjinn.dylib" >&2; exit 1; }
  else
    $cc $cflags -I "$sdk/sdk/include" -I "$gen" "$here/main.c" "$here/handlers.c" "$here/notebook.c" "$here/json.c" "$here/storage.c" "$gen"/*.c \
      "$sdk/sdk/lib/libjinn.a" -framework CoreFoundation -liconv -lm -o "$exe"
    if otool -L "$exe" | grep -q libjinn; then
      echo "$name: $exe should not load libjinn dynamically" >&2; exit 1
    fi
  fi
  echo "== $name ($1): $exe"
  rm -rf "$out"
  mkdir -p "$out"
  if "$exe" "$sdk/sdk/share/jinn/fonts" "$out" > "$out/session.log" 2>&1; then
    cat "$out/session.log"
  else
    cat "$out/session.log" >&2
    exit 1
  fi
}

if [ "$mode" = dynamic ] || [ "$mode" = both ]; then build_one dynamic; fi
if [ "$mode" = static ] || [ "$mode" = both ]; then build_one static; fi

if [ "$mode" = both ]; then
  cmp -s "$build/out-dynamic/session.log" "$build/out-static/session.log" ||
    { echo "$name: the transcripts differ between dynamic and static builds" >&2; exit 1; }
  for f in "$build"/out-dynamic/*.ppm; do
    cmp -s "$f" "$build/out-static/$(basename "$f")" ||
      { echo "$name: $(basename "$f") differs between dynamic and static builds" >&2; exit 1; }
  done
  echo "$name: dynamic and static runs produced identical frames and transcripts"
fi
