#!/bin/bash
# Run from the project root with a Debian liblouis 3.24.0 upstream tarball.
# Requires make, gcc, libc development files and i686 MinGW-w64.
set -euo pipefail
src=${1:?supply liblouis_3.24.0.orig.tar.gz}
out=${2:-reader/braille}
echo "02360230cf5c1fe7dcec59c41a3e74bc283548b0de637963760fa8fad9cd0c39  $src" | sha256sum -c -
mkdir -p "$out"
out=$(realpath "$out")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
tar xzf "$src" -C "$tmp"
cd "$tmp/liblouis-3.24.0"
./configure --host=i686-w64-mingw32 --disable-static --enable-shared --disable-ucs4
make -j2 -C gnulib
make -j2 -C liblouis compileTranslationTable.lo lou_translateString.lo lou_backTranslateString.lo \
    commonTranslationFunctions.lo metadata.lo pattern.lo logging.lo utils.lo maketable.lo
i686-w64-mingw32-gcc -shared -static-libgcc -s -Wl,--add-stdcall-alias -o "$out/liblouis.dll" \
    liblouis/.libs/*.o gnulib/.libs/libgnu.a
cp COPYING COPYING.LESSER tables/{zhcn-cbs.ctb,braille-patterns.cti,en-ueb-chardefs.uti,en-ueb-g1.ctb,en-ueb-math.ctb,latinLetterDef6Dots.uti,latinUppercaseComp6.uti,spaces.uti} "$out/"
