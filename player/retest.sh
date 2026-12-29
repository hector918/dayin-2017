set -e
cd "$(dirname "$0")/.."
tail -4 player/build.sh|bash
bash player/windows.sh put player/safety.exe safety.exe
bash player/windows.sh run safety.exe
