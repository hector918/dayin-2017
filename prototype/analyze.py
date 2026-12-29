"""Run from asr/ after the matched, WAV, and Windows native runs."""
from metrics import load,calc,norm,lev
from pathlib import Path
import re,statistics,math,csv,json
labels=['fp32-matched','int8-matched','int8-wav']
runs={name:load(name) for name in labels}
times=Path('native.times').read_text().splitlines()
preds=Path('native.out').read_text().splitlines()
assert len(preds)==45 and len(times)==46
header=dict(init=float(times[0].split()[0].split('=')[1]))
native=[]
for i,(row,text,log) in enumerate(zip(runs['int8-wav'][1],preds,times[1:]),1):
    k,seconds,rss,peak,private=map(float,re.findall(r'=([\d.]+)',log))
    assert k==i
    native.append(dict(row,pred=text,elapsed=seconds,mem=[rss,peak,private]))
runs['native']=(header,native)
docs=Path('../docs')
with open(docs/'量化对照.csv','w',encoding='utf-8-sig',newline='') as f:
    w=csv.writer(f)
    w.writerow(['样本','秒数','运行方式','字符编辑数','参考字符数','完全匹配','计算秒','工作集MiB','峰值工作集MiB','私有内存MiB'])
    for mode,(h,rows) in runs.items():
        assert len(rows)==45
        print(mode,h['init'],calc(rows),statistics.median(r['elapsed'] for r in rows),sorted(r['elapsed'] for r in rows)[42])
        for idx,r in enumerate(rows):
            assert r['file']==native[idx]['file']
            a,b=norm(r['ref']),norm(r['pred'])
            w.writerow([r['file'],r['duration'],mode,lev(a,b),len(a),int(a==b),round(r['elapsed'],4),*r['mem']])
print('WAV differences',sum(a['pred']!=b['pred'] for a,b in zip(native,runs['int8-wav'][1])))
for tag in ['int8','fp32']:print(tag,sum(Path(tag+s).stat().st_size for s in ['.bin','.onnx']))
for key in ['Southwestern','Lan-Yin','Mandarin']:print(key,calc([r for r in native if r['file'].startswith(key)]))
