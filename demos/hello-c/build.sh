#!/bin/sh
# SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
# SPDX-License-Identifier: MIT
#
# Compile app.xhtml to C with the SDK's jinnc, build the hello program against
# the jinn SDK and run it.
#
#   JINN_SDK_DIR=/path/to/jinn-sdk-<version>-macos-arm64 sh build.sh [dynamic|static|both]
#
# The SDK is found only through JINN_SDK_DIR; the Core components are read in
# place from the SDK. Everything this script writes, including the generated
# C, goes under ./build. Exit status 0 means every requested link mode built,
# ran and passed its own checks, and (for "both") the two frames are equal.
set -eu

here=$(cd "$(dirname "$0")" && pwd)
if [ -z "${JINN_SDK_DIR:-}" ]; then
  echo "hello-c: set JINN_SDK_DIR to the unpacked jinn SDK (the directory holding bin/jinnc)" >&2
  exit 2
fi
sdk=$(cd "$JINN_SDK_DIR" && pwd)
if [ ! -x "$sdk/bin/jinnc" ] || [ ! -f "$sdk/sdk/include/jinn.h" ]; then
  echo "hello-c: $sdk does not look like a jinn SDK (no bin/jinnc or sdk/include/jinn.h)" >&2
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

# 1. The page and the Core components it uses, compiled to C.
rm -rf "$gen"
"$sdk/bin/jinnc" build "$here/app.xhtml" --target c --out "$gen" \
  --components "$sdk/sdk/share/jinn/components" >/dev/null

# 2. The program: main.c plus the generated code, linked to one library.
build_one() {
  exe="$build/hello-c-$1"
  if [ "$1" = dynamic ]; then
    $cc $cflags -I "$sdk/sdk/include" -I "$gen" "$here/main.c" "$gen"/*.c \
      -L "$sdk/sdk/lib" -ljinn -Wl,-rpath,"$sdk/sdk/lib" -o "$exe"
    otool -L "$exe" | grep -q '@rpath/libjinn.dylib' ||
      { echo "hello-c: $exe does not load libjinn.dylib" >&2; exit 1; }
  else
    $cc $cflags -I "$sdk/sdk/include" -I "$gen" "$here/main.c" "$gen"/*.c \
      "$sdk/sdk/lib/libjinn.a" -framework CoreFoundation -liconv -lm -o "$exe"
    if otool -L "$exe" | grep -q libjinn; then
      echo "hello-c: $exe should not load libjinn dynamically" >&2; exit 1
    fi
  fi
  echo "== hello-c ($1): $exe"
  "$exe" "$sdk/sdk/share/jinn/fonts" "$build/hello-$1.ppm"
}

if [ "$mode" = dynamic ] || [ "$mode" = both ]; then build_one dynamic; fi
if [ "$mode" = static ] || [ "$mode" = both ]; then build_one static; fi

if [ "$mode" = both ]; then
  cmp -s "$build/hello-dynamic.ppm" "$build/hello-static.ppm" ||
    { echo "hello-c: the dynamic and static frames differ" >&2; exit 1; }
  echo "hello-c: dynamic and static frames are identical"
fi
