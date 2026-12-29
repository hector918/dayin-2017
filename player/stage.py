from pathlib import Path
from shutil import copy2,copytree
import csv,wave,subprocess,zipfile
root=Path(__file__).resolve().parents[1]
dest=root/'out/Dayin-Reader'
dest.mkdir(exist_ok=True)
audio=dest/'audio'
audio.mkdir(exist_ok=True)
data=next((root/'original/封装文件/Release/data').glob('*/*/package.opf')).parent
tests=root/'out/title-tests'
tests.mkdir(exist_ok=True)
with (root/'original/检查/乐器目录.csv').open(encoding='utf-8-sig') as f:
    for row in csv.DictReader(f):
        if not row['乐器']:continue
        p=data/row['标题音频']
        copy2(p,audio/p.name)
        subprocess.run(['ffmpeg','-nostdin','-v','error','-y','-i',str(p),'-t',row['标题终点'],'-ac','1','-ar','16000',str(tests/(p.stem+'.wav'))],check=True)
for mode,src in [('base','Dayin-Base'),('small','Dayin-ASR')]:
    d=dest/mode
    d.mkdir(exist_ok=True)
    for name in ('int8.onnx','int8.bin','units.txt','onnxruntime.dll'):
        copy2(root/'out'/src/name,d/name)
    copytree(root/'out'/src/'licenses',d/'licenses',dirs_exist_ok=True)
    copy2(root/'out'/src/'使用说明.txt',d/'模型来源.txt')
with zipfile.ZipFile(root/'out/reader-audio.zip','w') as z:
    for p in [*audio.glob('*.mp3'),*tests.glob('*.wav')]:z.write(p,p.parent.name+'/'+p.name)
