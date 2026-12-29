set -eu
cd "$(dirname "$0")/.."
for f in player/fault.exe player/safety.exe out/base-titles.txt out/small-titles.txt; do
bash player/windows.sh put "$f" "$(basename "$f")"
done
bash player/windows.sh run 'safety.exe'
