#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
mkdir -p out/x86
cd out/x86
if ! test -f ort.zip; then
curl -fSL https://api.nuget.org/v3-flatcontainer/microsoft.ml.onnxruntime/1.12.1/microsoft.ml.onnxruntime.1.12.1.nupkg -o ort.zip
fi
echo "6b68578479f71221b120d84ab148267ee0b0b84faced002869a25287aa2fdac4  ort.zip" | sha256sum -c -
unzip -jo ort.zip 'runtimes/win-x86/native/onnxruntime.dll' 'build/native/include/onnxruntime_c_api.h'
sed 's/L"onnxruntime.dll"/L"ort32.dll"/' ../../prototype/native/dayin.c >worker32.c
cd ../..
docker run --rm --network none -v "$PWD:/project" -w /project/out/x86 dayin-cxx bash -ec '
for m in base small;do
flags=""
if [[ $m == base ]];then flags=-DDAYIN_BASE;fi
i686-w64-mingw32-gcc -I../../prototype/native -municode -O3 -static -s -D_Frees_ptr_opt_= $flags worker32.c -o $m.exe -lpsapi
done'
cd out/x86
unzip -jo ort.zip LICENSE.txt ThirdPartyNotices.txt -d licenses32
for m in base small; do
 mkdir -p "$m"
 cp "$m.exe" "$m/worker32.exe"
 cp onnxruntime.dll "$m/ort32.dll"
done
