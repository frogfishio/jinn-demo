#!/bin/sh
# SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
# SPDX-License-Identifier: MIT
#
# Compile todo.xhtml and its components to C with the SDK's jinnc, build the
# todo program against the jinn SDK and run its scripted session.
#
#   JINN_SDK_DIR=/path/to/jinn-sdk-<version>-macos-arm64 sh build.sh [dynamic|static|both]
#
# The SDK is found only through JINN_SDK_DIR. Everything this script writes,
# including the generated C, goes under ./build. Exit status 0 means every
# requested link mode built, ran and passed its own checks, and (for "both")
# the two runs produced the same frames and the same patch log.
set -eu

here=$(cd "$(dirname "$0")" && pwd)
if [ -z "${JINN_SDK_DIR:-}" ]; then
  echo "todo-rc: set JINN_SDK_DIR to the unpacked jinn SDK (the directory holding bin/jinnc)" >&2
  exit 2
fi
sdk=$(cd "$JINN_SDK_DIR" && pwd)
if [ ! -x "$sdk/bin/jinnc" ] || [ ! -f "$sdk/sdk/include/jinn.h" ]; then
  echo "todo-rc: $sdk does not look like a jinn SDK (no bin/jinnc or sdk/include/jinn.h)" >&2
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

# 1. The page and its own components (found in ./components next to the page)
#    compiled to C. It uses no Core components; --components is passed anyway,
#    as the SDK recommends for every build.
rm -rf "$gen"
"$sdk/bin/jinnc" build "$here/todo.xhtml" --target c --out "$gen" \
  --components "$sdk/sdk/share/jinn/components" >/dev/null

# 2. The program: main.c plus the generated code, linked to one library.
build_one() {
  exe="$build/todo-rc-$1"
  out="$build/out-$1"
  if [ "$1" = dynamic ]; then
    $cc $cflags -I "$sdk/sdk/include" -I "$gen" "$here/main.c" "$gen"/*.c \
      -L "$sdk/sdk/lib" -ljinn -Wl,-rpath,"$sdk/sdk/lib" -o "$exe"
    otool -L "$exe" | grep -q '@rpath/libjinn.dylib' ||
      { echo "todo-rc: $exe does not load libjinn.dylib" >&2; exit 1; }
  else
    $cc $cflags -I "$sdk/sdk/include" -I "$gen" "$here/main.c" "$gen"/*.c \
      "$sdk/sdk/lib/libjinn.a" -framework CoreFoundation -liconv -lm -o "$exe"
    if otool -L "$exe" | grep -q libjinn; then
      echo "todo-rc: $exe should not load libjinn dynamically" >&2; exit 1
    fi
  fi
  echo "== todo-rc ($1): $exe"
  rm -rf "$out"
  "$exe" "$out" "$sdk/sdk/share/jinn/fonts/NotoSans-Regular.ttf"
}

if [ "$mode" = dynamic ] || [ "$mode" = both ]; then build_one dynamic; fi
if [ "$mode" = static ] || [ "$mode" = both ]; then build_one static; fi

if [ "$mode" = both ]; then
  cmp -s "$build/out-dynamic/patches.jsonl" "$build/out-static/patches.jsonl" ||
    { echo "todo-rc: the patch logs differ between dynamic and static builds" >&2; exit 1; }
  for f in "$build"/out-dynamic/step-*.ppm; do
    cmp -s "$f" "$build/out-static/$(basename "$f")" ||
      { echo "todo-rc: $(basename "$f") differs between dynamic and static builds" >&2; exit 1; }
  done
  echo "todo-rc: dynamic and static runs produced identical frames and patch logs"
fi
