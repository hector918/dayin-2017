#!/bin/bash
# Inside a disposable container with wine32, xvfb and a fresh prefix.
set -eu
export WINEARCH=win32 WINEPREFIX=$HOME/dayin32ro WINEDEBUG=-all
cd out/x86
xvfb-run -a bash -ec '
wineboot -i
winecfg -v win7
wine ../../check32.exe
wine ui-test.exe
wine ipc32.exe
wineserver -w'
