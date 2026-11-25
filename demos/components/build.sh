#!/bin/sh
# SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
# SPDX-License-Identifier: MIT
#
# Compile app.xhtml with the SDK's jinnc to static output (one plain document,
# its stylesheet and a manifest), then build and run check.c, which loads that
# document into jinn, renders it and checks what the compiler produced.
#
#   JINN_SDK_DIR=/path/to/jinn-sdk-<version>-macos-arm64 sh build.sh [dynamic|static|both]
#
# The SDK is found only through JINN_SDK_DIR. Everything this script writes
# goes under ./build. Exit status 0 means jinnc succeeded and every requested
# link mode of the check built, ran and passed.
set -eu

here=$(cd "$(dirname "$0")" && pwd)
if [ -z "${JINN_SDK_DIR:-}" ]; then
  echo "components: set JINN_SDK_DIR to the unpacked jinn SDK (the directory holding bin/jinnc)" >&2
  exit 2
fi
sdk=$(cd "$JINN_SDK_DIR" && pwd)
if [ ! -x "$sdk/bin/jinnc" ] || [ ! -f "$sdk/sdk/include/jinn.h" ]; then
  echo "components: $sdk does not look like a jinn SDK (no bin/jinnc or sdk/include/jinn.h)" >&2
  exit 2
fi
build="$here/build"
out="$build/static-output"
cc=${CC:-cc}
cflags="-std=c99 -Wall -Wextra -Werror -pedantic -O2"
mode=${1:-both}

case $mode in
  dynamic|static|both) ;;
  *) echo "usage: sh build.sh [dynamic|static|both]" >&2; exit 2 ;;
esac

mkdir -p "$build"
echo "== $("$sdk/bin/jinnc" --version)"

# 1. Static output: no --target means static. The page's own components/
#    directory is searched automatically; this page uses no Core components.
"$sdk/bin/jinnc" check "$here/app.xhtml"
rm -rf "$out"
"$sdk/bin/jinnc" build "$here/app.xhtml" --out "$out"

# 2. The check program, linked to one library.
build_one() {
  exe="$build/components-check-$1"
  if [ "$1" = dynamic ]; then
    $cc $cflags -I "$sdk/sdk/include" "$here/check.c" \
      -L "$sdk/sdk/lib" -ljinn -Wl,-rpath,"$sdk/sdk/lib" -o "$exe"
    otool -L "$exe" | grep -q '@rpath/libjinn.dylib' ||
      { echo "components: $exe does not load libjinn.dylib" >&2; exit 1; }
  else
    $cc $cflags -I "$sdk/sdk/include" "$here/check.c" \
      "$sdk/sdk/lib/libjinn.a" -framework CoreFoundation -liconv -lm -o "$exe"
    if otool -L "$exe" | grep -q libjinn; then
      echo "components: $exe should not load libjinn dynamically" >&2; exit 1
    fi
  fi
  echo "== components ($1): $exe"
  "$exe" "$out" "$sdk/sdk/share/jinn/fonts" "$build/components-$1.ppm"
}

if [ "$mode" = dynamic ] || [ "$mode" = both ]; then build_one dynamic; fi
if [ "$mode" = static ] || [ "$mode" = both ]; then build_one static; fi

if [ "$mode" = both ]; then
  cmp -s "$build/components-dynamic.ppm" "$build/components-static.ppm" ||
    { echo "components: the dynamic and static frames differ" >&2; exit 1; }
  echo "components: dynamic and static frames are identical"
fi
