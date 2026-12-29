#!/bin/bash
# Run from a development environment containing the i686 MinGW POSIX toolchain.
set -eu
cd "$(dirname "$0")"
d=../out/engine-dev
mkdir -p "$d"
cc=i686-w64-mingw32
$cc-gcc -D_WIN32_WINNT=0x0601 -O2 -c audio.c -o "$d/audio.o"
$cc-g++ -O2 -DPUGIXML_WCHAR_MODE -c pugixml.cpp -o "$d/pugixml.o"
resources=()
if [[ -d art && -d prompts ]]; then
    "$cc-windres" prompts.rc "$d/prompts.o"
    resources+=("$d/prompts.o")
elif [[ -d art || -d prompts ]]; then
    echo "Incomplete resource directories: supply both art and prompts." >&2
    exit 1
else
    echo "Developer build without artwork and voice prompts. Do not distribute." >&2
fi
$cc-g++ -std=c++17 -O2 -s -static -DUNICODE -D_UNICODE -municode -mwindows plugin-host.cpp -o "$d/DayinPlugins.exe"
flags=(-std=c++17 -DPUGIXML_WCHAR_MODE -DUNICODE -D_UNICODE -Wall -Wextra -O1 -static -s "$d/audio.o" "$d/pugixml.o")
$cc-g++ "${flags[@]}" "${resources[@]}" -municode -mwindows main.cpp -lshell32 -lole32 -lcomctl32 -lwinmm -lcomdlg32 -lgdi32 -lsapi -luuid -loleaut32 -lwindowscodecs -o "$d/Dayin.exe"
$cc-g++ "${flags[@]}" read-test.cpp -o "$d/read-test.exe"
$cc-g++ -O2 -s -static nav-test.cpp -o "$d/nav-test.exe"
cp pugixml-LICENSE.md "$d/"
$cc-g++ "${flags[@]}" -municode check-books.cpp -lshell32 -o "$d/CheckBooks.exe"
$cc-g++ "${flags[@]}" search-test.cpp -o "$d/search-test.exe"
$cc-g++ "${flags[@]}" -municode output-test.cpp -o "$d/output-test.exe"
$cc-g++ "${flags[@]}" "${resources[@]}" -municode reader-test.cpp -lshell32 -lole32 -lcomctl32 -lwinmm -lcomdlg32 -lgdi32 -lsapi -luuid -loleaut32 -lwindowscodecs -o "$d/reader-test.exe"
$cc-g++ "${flags[@]}" soak-test.cpp -lpsapi -o "$d/soak.exe"
$cc-g++ -static -O2 -s endurance.cpp -lpsapi -o "$d/endurance.exe"
$cc-g++ "${flags[@]}" profile-test.cpp -lpsapi -o "$d/profile-test.exe"
