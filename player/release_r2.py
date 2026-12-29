"""Build the three R2.7 variants in dists/ on the staging machine."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED, ZIP_STORED
from hashlib import sha256
from shutil import copyfile, copyfileobj
import sys

root = Path('dists')
root.mkdir(exist_ok=True)
core, offline, sample = [root/f'Dayin-R2.7-{name}.zip' for name in
                         ('01-Core','02-Offline','03-Instruments')]
original = Path(sys.argv[1] if len(sys.argv)>1 else '封装文件.zip')
redistributables = {
    'x86': ('16','38c9437e6e9ef1db2671b3f0c879febec08521bd2c23231199f626b69ae1c65e'),
    'x64': ('17','cc0ff0eb1dc3f5188ae6300faef32bf5beeba4bdd6e8e445a9184072096b713b')
}
def digest(path):
    h = sha256()
    with path.open('rb') as f:
        for block in iter(lambda:f.read(1024*1024),b''):
            h.update(block)
    return h.hexdigest()

def transfer(src, out, name, dest):
    if any(part in ('', '.', '..') for part in dest.split('/')) or set(dest) & set(':\\'):
        raise ValueError(dest)
    with src.open(name) as f, out.open('Dayin/'+dest,'w') as g:
        copyfileobj(f,g,1024*1024)

archives = ['Dayin-Reader-Win10-x64.zip','Dayin-Reader-x86-update.zip']
# Optional existing offline build supplies unchanged model and licence files.
staged = Path('origin/Dayin')
def from_stage(out,pattern):
    for path in sorted(staged.glob(pattern)):
        if path.is_file():
            out.write(path,'Dayin/'+path.relative_to(staged).as_posix())

with ZipFile(core,'w',ZIP_DEFLATED,compresslevel=6) as out:
    for item in ['Dayin.exe','CheckBooks.exe']:
        out.write('reader/'+item,'Dayin/'+item)
    out.write('check32.exe','Dayin/support/check32.exe')
    out.write('player/pugixml-LICENSE.md','Dayin/pugixml-LICENSE.md')
    out.writestr('Dayin/data/',b'')
    out.writestr('Dayin/autorun.inf','[autorun]\r\nOPEN=Dayin.exe\r\nICON=Dayin.exe\r\nLABEL=无障碍阅读系统\r\n'.encode('gbk'))
    # Only package the known original driver. The ABI test DLL must never ship.
    with ZipFile(original) as src:
        driver=src.read('封装文件/Release/daisy/plugins/Braille/StarLibDriver.dll')
        if sha256(driver).hexdigest()!='a2be6c9e8d6bebd220126d37966bcf19a4b891f0ee13573eb756a9e5f1e6c166':
            raise ValueError('unexpected StarLibDriver')
        out.writestr('Dayin/braille/StarLibDriver.dll',driver)
    for item in ('liblouis.dll COPYING COPYING.LESSER zhcn-cbs.ctb braille-patterns.cti '
                 'en-ueb-chardefs.uti en-ueb-g1.ctb en-ueb-math.ctb latinLetterDef6Dots.uti '
                 'latinUppercaseComp6.uti spaces.uti').split():
        out.write('reader/braille/'+item,'Dayin/braille/'+item)
    out.write('player/build-braille.sh','Dayin/braille/build-braille.sh')
    out.write('player/Braille.txt','Dayin/braille/README.txt')
    for source, dest in [('R2.txt','README.txt'),('Publisher.txt','Publisher.txt'),('R2Check.cmd','Check.cmd')]:
        data = (Path('player')/source).read_text(encoding='utf-8-sig').replace('\n','\r\n')
        out.writestr('Dayin/'+dest,data.encode('ascii' if dest.endswith('.cmd') else 'utf-8-sig'))
    if staged.is_dir():
        from_stage(out,'*-LICENSE.txt')
    else:
        with ZipFile(archives[0]) as src:
            for name in src.namelist():
                if name.endswith('-LICENSE.txt'):transfer(src,out,name,name)

copyfile(core,offline)
with ZipFile(offline,'a',ZIP_DEFLATED,compresslevel=1) as out:
    # Separate profiles prevent MSIDE device settings from opening USB in
    # simulation mode. Keep the original executables out of the core edition.
    out.write("reader/DayinPlugins.exe","Dayin/legacy/DayinPlugins.exe")
    with ZipFile(original) as src:
        prefix="封装文件/Release/daisy/"
        common=set("Core.dll SSNAPI.dll HJFenci.dll mfc100u.dll mfc70.dll mfc70u.dll msvcp100.dll msvcr100.dll msvcr70.dll con_rule.dat".split())
        reader=set("MSIDE.exe ViewFrm.dll xmlPerse.dll SSN_FDJ.ini mfcm100u.dll".split())
        for name in src.namelist():
            if not name.startswith(prefix) or name.endswith("/"):continue
            n=name[len(prefix):]
            if n in reader or ("/" not in n and n.endswith(".wav")):
                transfer(src,out,name,"daisy/"+n)
            elif (n in common or n.startswith(("Data/BrailleDB/","dat/","locale/","config/"))
                  or (n.startswith("plugins/") and n.endswith((".dll",".irf")))):
                transfer(src,out,name,"daisy/"+n)
                if n=="config/zh_CN/Core.ini":
                    config=src.read(name).decode("utf-16").split("[BrailleDisplay]")[0]
                    assert "[Translate]" in config
                    out.writestr("Dayin/legacy/"+n,config.encode("utf-16"))
                else:transfer(src,out,name,"legacy/"+n)
    if staged.is_dir():
        for folder in ('base','small','licenses32'):
            from_stage(out,folder+'/**/*')
    else:
        for archive in archives:
            with ZipFile(archive) as src:
                for name in src.namelist():
                    if not name.endswith('/') and name.startswith(('base/','small/','licenses32/')):
                        transfer(src,out,name,name)
    sources=[]
    for arch,(v,expected) in redistributables.items():
        path=Path('runtime')/f'VC_redist.{arch}.exe'
        if digest(path)!=expected:raise ValueError(path)
        out.write(path,'Dayin/'+path.as_posix(),compress_type=ZIP_STORED)
        sources.append(f'https://aka.ms/vs/{v}/release/vc_redist.{arch}.exe\r\nSHA256 {expected}')
    out.writestr('Dayin/runtime/sources.txt','\r\n'.join(sources))

copyfile(offline,sample)
prefix='封装文件/Release/data/'
with ZipFile(original) as src,ZipFile(sample,'a',ZIP_STORED) as out:
    for name in src.namelist():
        if name.startswith(prefix) and not name.endswith('/'):
            transfer(src,out,name,'Release/data/'+name[len(prefix):])

checksums=[]
previous={}
for path in [core,offline,sample]:
    with ZipFile(path) as z:
        names=[n.lower() for n in z.namelist()]
        assert len(set(names))==len(names) and z.testzip() is None
        assert sum(n.endswith('.mp3') for n in names)==(75 if path==sample else 0)
        assert sum(n.endswith('.opf') for n in names)==int(path==sample)
        assert not any((n.endswith('.wav') and not n.startswith('dayin/daisy/')) or 'test.exe' in n for n in names)
        if path==core:
            assert not any(n.startswith(('dayin/base/','dayin/small/','dayin/runtime/')) for n in names)
        else:
            for required in ("daisy/MSIDE.exe","daisy/ViewFrm.dll","daisy/xmlPerse.dll","legacy/DayinPlugins.exe"):
                assert z.getinfo("Dayin/"+required).file_size
            for folder in ("legacy","daisy"):
                for item in ("SSNAPI.dll","Core.dll","plugins/Braille.dll","con_rule.dat","plugins/Braille/StarLibDriver.dll"):
                    assert z.getinfo("Dayin/"+folder+"/"+item).file_size
            for model in ('base','small'):
                for item in 'worker.exe worker32.exe ort32.dll onnxruntime.dll int8.bin int8.onnx units.txt'.split():
                    assert z.getinfo('Dayin/'+model+'/'+item).file_size
        items={i.filename:(i.CRC,i.file_size) for i in z.infolist()}
        assert previous.items()<=items.items()
        previous=items
        print(path,len(items),path.stat().st_size,'unpacked',sum(i.file_size for i in z.infolist()))
    checksums.append(digest(path)+'  '+path.name+'\n')
(root/'SHA256.txt').write_text(''.join(checksums),encoding='ascii')

# Keep the matching, unmodified Liblouis source beside the three internal archives.
source = Path('liblouis_3.24.0.orig.tar.gz')
if digest(source) != '02360230cf5c1fe7dcec59c41a3e74bc283548b0de637963760fa8fad9cd0c39':
    raise ValueError(source)
(root/'sources').mkdir(exist_ok=True)
copyfile(source,root/'sources'/source.name)
