from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
root=Path(__file__).resolve().parents[1]
d=root/'out/x86'
zpath=d/'Dayin-Reader-x86-update.zip'
with ZipFile(zpath,'w',ZIP_DEFLATED) as z:
    z.write(d/'Dayin.exe','Dayin32.exe')
    z.write(root/'player/兼容版说明.txt','兼容版说明.txt')
    for m in ['base','small']:
        z.write(d/m/'worker32.exe',m+'/worker32.exe')
        z.write(d/m/'ort32.dll',m+'/ort32.dll')
    for p in (d/'licenses32').iterdir():
        z.write(p,'licenses32/'+p.name)
with ZipFile(zpath) as z:
    assert z.testzip() is None
    print(zpath.stat().st_size,len(z.namelist()))
