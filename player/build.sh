#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
docker run --rm --network none -v "$PWD:/project" -w /project/player dayin-cxx bash -ec '
cc=x86_64-w64-mingw32
if [[ ! -e audio.o || audio.h -nt audio.o || audio.c -nt audio.o || miniaudio.h -nt audio.o ]]; then
$cc-gcc -O2 -c audio.c -o audio.o
fi
for model in base small; do
  flags=""
  if [ $model = base ]; then flags=-DDAYIN_BASE; fi
  $cc-gcc -O3 -static -s -municode -D_Frees_ptr_opt_= $flags ../prototype/native/dayin.c -o $model.exe -lpsapi
done
if test -f main.cpp; then
$cc-windres prompts.rc prompts.o
$cc-g++ -std=c++17 -DUNICODE -D_UNICODE -Wall -Wextra -Wno-missing-field-initializers -O2 -static -municode -mwindows -s -DPUGIXML_WCHAR_MODE main.cpp prompts.o pugixml.cpp audio.o -lshell32 -lole32 -lcomctl32 -lwinmm -lcomdlg32 -o Dayin.exe -lwinmm -lole32 -luuid -lgdi32 -lpsapi
fi'
docker run --rm --network none -v "$PWD:/project" -w /project/player dayin-cxx bash -ec '
cc=x86_64-w64-mingw32-g++
$cc -static -O2 -s fault.cpp -o fault.exe
$cc -std=c++17 -DUNICODE -D_UNICODE -Wall -Wextra -O2 -static -s safety.cpp audio.o -o safety.exe -lwinmm -lole32 -luuid -lgdi32 -lpsapi'
