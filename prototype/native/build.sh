#!/bin/bash
set -eu
cd "$(dirname "$0")"
case "${1:-small}" in
 small) build=(-o dayin.exe);;
 base) build=(-DDAYIN_BASE -o dayin-base.exe);;
 *) exit 2;;
esac
docker run --rm --network none -v "$PWD:/src" -w /src dayin-wine:bookworm x86_64-w64-mingw32-gcc -Wall -O3 -municode -static -s -D_Frees_ptr_opt_= dayin.c "${build[@]}" -lpsapi
