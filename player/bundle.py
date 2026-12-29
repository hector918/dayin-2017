from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import shutil
root=Path(__file__).resolve().parents[1]
dest=root/'out/Dayin-Reader'
for m in ['base','small']:
    d=dest/m
    card=(root/'out'/('Dayin-Base' if m=='base' else 'Dayin-ASR')/'使用说明.txt').read_text()
    (d/'模型来源.txt').write_text(card[card.index('模型来源'):],encoding='utf8')
for p in ['使用说明.txt','Dayin.exe']:
    shutil.copy2(root/'player'/p,dest/p)
for mode in ['base','small']:
    shutil.copy2(root/'player'/(mode+'.exe'),dest/mode/'worker.exe')
zpath=Path('/mnt/data/Dayin-Reader-Win10-x64.zip')
with ZipFile(zpath,'w',ZIP_DEFLATED,compresslevel=1) as z:
    for p in dest.rglob('*'):
        if p.is_file() and 'audio' not in p.relative_to(dest).parts:z.write(p,p.relative_to(dest))
with ZipFile(zpath) as z:
    assert z.testzip() is None
    print(len(z.namelist()),zpath.stat().st_size)
