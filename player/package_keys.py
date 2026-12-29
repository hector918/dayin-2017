"""Build the small in-place update for either R2 edition, from the staging root."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import hashlib

target = Path('Dayin-R2.2-Update.zip')
with ZipFile(target,'w',ZIP_DEFLATED) as out:
    out.write('reader/Dayin.exe','Dayin/Dayin.exe')
    out.write('reader/CheckBooks.exe','Dayin/CheckBooks.exe')
    for source, name in [('R2.txt','README.txt'),('Publisher.txt','Publisher.txt')]:
        text=(Path('player')/source).read_text(encoding='utf-8-sig')
        out.writestr('Dayin/'+name,text.replace('\n','\r\n').encode('utf-8-sig'))
with ZipFile(target) as z:
    assert z.testzip() is None
    assert len(z.namelist()) == 4
    assert z.read('Dayin/Dayin.exe') == Path('reader/Dayin.exe').read_bytes()
print(hashlib.sha256(target.read_bytes()).hexdigest(),target)
