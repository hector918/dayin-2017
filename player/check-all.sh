set -e
cd "$(dirname "$0")/.."
bash player/build.sh
for m in base small; do
  cp player/$m.exe out/Dayin-Reader/$m/worker.exe
  bash player/windows.sh put player/$m.exe $m/worker.exe
done
cp player/Dayin.exe out/Dayin-Reader/
bash player/windows.sh put player/Dayin.exe Dayin.exe
bash player/test.sh
