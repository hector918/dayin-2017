# Build-time only. Cover single-character tokens in the model vocabulary.
from pathlib import Path
from pypinyin import lazy_pinyin
d=Path(__file__).resolve().parent
units=(d.parent/'asr/units.txt').read_text(encoding='utf8').splitlines()
symbols={u.split()[0] for u in units if len(u.split()[0])==1 and '一'<=u[0]<='龥'}
symbols.update(c for c in (d/'catalog.inc').read_text(encoding='utf8') if '一'<=c<='龥')
codes={};pairs=[]
for ch in sorted(symbols):
    py=lazy_pinyin(ch)[0]
    code=codes.setdefault(py,len(codes)+1)
    pairs.append('{%d,%d},'%(ord(ch),code))
(d/'phones.inc').write_text('\n'.join(pairs))
