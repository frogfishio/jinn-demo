#!/bin/sh
# SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
# SPDX-License-Identifier: MIT
#
# Build the C todo app against the jinn SDK and run its scripted session.
#
#   JINN_SDK_DIR=/path/to/jinn-sdk-<version>-macos-arm64 sh build.sh [dynamic|static|both]
#
# The SDK is found only through JINN_SDK_DIR. Everything this script writes
# goes under ./build. Exit status 0 means every requested link mode built, ran
# and passed its own checks, and (for "both") the two final frames are equal.
set -eu

here=$(cd "$(dirname "$0")" && pwd)
if [ -z "${JINN_SDK_DIR:-}" ]; then
  echo "todo-c: set JINN_SDK_DIR to the unpacked jinn SDK (the directory holding bin/jinnc)" >&2
  exit 2
fi
sdk=$(cd "$JINN_SDK_DIR" && pwd)
if [ ! -f "$sdk/sdk/include/jinn.h" ] || [ ! -f "$sdk/sdk/lib/libjinn.a" ]; then
  echo "todo-c: $sdk does not look like a jinn SDK (no sdk/include/jinn.h or sdk/lib/libjinn.a)" >&2
  exit 2
fi
build="$here/build"
cc=${CC:-cc}
cflags="-std=c99 -Wall -Wextra -Werror -pedantic -O2"
mode=${1:-both}
font="$sdk/sdk/share/jinn/fonts/NotoSans-Regular.ttf"

case $mode in
  dynamic|static|both) ;;
  *) echo "usage: sh build.sh [dynamic|static|both]" >&2; exit 2 ;;
esac

mkdir -p "$build"

build_one() {
  exe="$build/todo-c-$1"
  out="$build/out-$1"
  if [ "$1" = dynamic ]; then
    $cc $cflags -I "$sdk/sdk/include" "$here/main.c" \
      -L "$sdk/sdk/lib" -ljinn -Wl,-rpath,"$sdk/sdk/lib" -o "$exe"
    otool -L "$exe" | grep -q '@rpath/libjinn.dylib' ||
      { echo "todo-c: $exe does not load libjinn.dylib" >&2; exit 1; }
  else
    $cc $cflags -I "$sdk/sdk/include" "$here/main.c" \
      "$sdk/sdk/lib/libjinn.a" -framework CoreFoundation -liconv -lm -o "$exe"
    if otool -L "$exe" | grep -q libjinn; then
      echo "todo-c: $exe should not load libjinn dynamically" >&2; exit 1
    fi
  fi
  echo "== todo-c ($1): $exe"
  rm -rf "$out"
  "$exe" "$here/todo.xhtml" "$font" "$out"
}

if [ "$mode" = dynamic ] || [ "$mode" = both ]; then build_one dynamic; fi
if [ "$mode" = static ] || [ "$mode" = both ]; then build_one static; fi

if [ "$mode" = both ]; then
  # Rendering is deterministic: both link modes must produce the same frames.
  for f in "$build"/out-dynamic/step-*.ppm; do
    cmp -s "$f" "$build/out-static/$(basename "$f")" ||
      { echo "todo-c: $(basename "$f") differs between dynamic and static builds" >&2; exit 1; }
  done
  echo "todo-c: dynamic and static frames are identical"
fi
