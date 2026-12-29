from zipfile import ZipFile,ZIP_DEFLATED,ZIP_STORED
from pathlib import Path
from hashlib import sha256
from sys import argv
dst=Path('Dayin-T1.zip')
prefix='Dayin-T1/'
with ZipFile(argv[1]) as book,ZipFile('Dayin-Reader-Win10-x64.zip') as old,ZipFile('Dayin-Reader-x86-update.zip') as new,ZipFile(dst,'x',ZIP_DEFLATED,compresslevel=1) as z:
    for src in (old,new):
        for name in src.namelist():
            if name.startswith(('base/','small/','licenses32/')) or name.endswith('-LICENSE.txt'):
                z.writestr(prefix+name,src.read(name))
    z.writestr(prefix+'Dayin.exe',new.read('Dayin32.exe'))
    for path in book.namelist():
        if path.startswith('封装文件/Release/data/') and not path.endswith('/'):
            assert '..' not in Path(path).parts
            z.writestr(prefix+path.split('/',1)[1],book.read(path),ZIP_STORED if path.endswith('.mp3') else ZIP_DEFLATED)
    for name in ('check32.exe','aud005.wav'): z.write(name,prefix+'support/'+name)
    z.writestr(prefix+'support/header.txt','Dayin T1\r\n'.encode('utf-8-sig'))
    z.writestr(prefix+'Check.cmd',Path('Check.cmd').read_text().replace('\n','\r\n').encode('ascii'))
    z.writestr(prefix+'使用说明.txt',Path('T1.txt').read_text().replace('\n','\r\n').encode('utf-8-sig'))
with ZipFile(dst) as z:
    names=z.namelist()
    assert len(names)==len(set(names)) and z.testzip() is None
    assert sum(p.endswith('/package.opf') for p in names)==1
    assert sum(p.endswith('.mp3') for p in names)==75
    for m in ('base','small'):
        for f in ('worker.exe','worker32.exe','ort32.dll','onnxruntime.dll','int8.bin','int8.onnx','units.txt'):
            assert prefix+m+'/'+f in names
    assert not any(x in p for p in names for x in ('fault.exe','safety.exe','ui-test.exe'))
    print(len(names),dst.stat().st_size, sum(i.file_size for i in z.infolist()))
h=sha256()
with dst.open('rb') as f:
    while b:=f.read(1048576): h.update(b)
Path('Dayin-T1.sha256').write_text(h.hexdigest()+'  '+dst.name+'\n')
