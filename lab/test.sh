#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p out
docker build --network host -t dayin-wine:bookworm lab
opts=(--init --rm --network none --cap-drop ALL --security-opt no-new-privileges -v "$PWD/lab:/lab:ro" -v "$PWD/out:/out")
docker run "${opts[@]}" dayin-wine:bookworm bash -ec '
for bits in 32 64; do
  arch=i686
  if [ $bits = 64 ]; then arch=x86_64; fi
  $arch-w64-mingw32-gcc -O2 -s -Wall -mno-avx -mno-avx2 -static check.c -lwinmm -o /out/check$bits.exe
done'
for mode in win7 win10; do
  timeout 150 docker run "${opts[@]}" --memory 2g --memory-swap 2g --cpus 2 -e MODE="$mode" dayin-wine:bookworm xvfb-run -a bash -ec '
    mkdir -p "$HOME"
    wineboot -i
    winecfg -v "$MODE"
    case "$MODE" in win7) ver=6.1;; win10) ver=10.0;; esac
    for bits in 32 64; do
      file=/out/$MODE-$bits.txt
      wine /out/check$bits.exe > "$file"
      cat "$file"
      grep -Fq "Windows=$ver." "$file"
      grep -Fq "process=$bits " "$file"
    done
    wineserver -w'
done
