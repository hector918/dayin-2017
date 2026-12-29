#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
mkdir -p out/x86
docker run --rm --network none -v "$PWD:/project" -w /project/player dayin-cxx bash -ec '
cc=i686-w64-mingw32
d=../out/x86
if [[ ! -e $d/audio.o || audio.h -nt $d/audio.o || audio.c -nt $d/audio.o || miniaudio.h -nt $d/audio.o ]]; then
$cc-gcc -O2 -D_WIN32_WINNT=0x0601 -c audio.c -o $d/audio.o
fi
$cc-windres prompts.rc "$d/prompts.o"
for target in Dayin safety; do
 src=safety.cpp; flags=""
 if [[ $target == Dayin ]];then src=main.cpp;flags="$d/prompts.o -municode -mwindows -DPUGIXML_WCHAR_MODE pugixml.cpp";fi
 $cc-g++ -std=c++17 -DUNICODE -D_UNICODE -Wall -Wextra -Wno-missing-field-initializers -O2 -static $flags -s "$src" $d/audio.o -o $d/$target.exe -lshell32 -lole32 -lcomctl32 -lwinmm -lcomdlg32 -lole32 -luuid -lgdi32 -lpsapi
done
$cc-g++ -std=c++17 -DUNICODE -D_UNICODE -O2 -static -s ipc32.cpp $d/audio.o -o $d/ipc32.exe -lwinmm -lole32 -luuid -lgdi32
for t in fault ui-test; do $cc-g++ -O2 -static -s $t.cpp -o $d/$t.exe; done'
