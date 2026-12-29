"""Run from asr/base after running the native binaries with the same ordered WAVs."""
import json,csv,re,statistics,wave
from pathlib import Path
from metrics import norm,lev
refs=json.loads(Path('../clips/refs.json').read_text(encoding='utf8'))
def read(run):
    init,*logs=Path(run+'.times').read_text().splitlines()
    lines=Path(run+'.out').read_text(encoding='utf8').splitlines()
    assert len(logs)==len(lines)==len(refs)==45
    rows=[]
    for i,((f,r,_),log,y) in enumerate(zip(refs,logs,lines),1):
        k,t,rss,peak,private=map(float,re.findall(r'=([\d.]+)',log))
        assert i==k
        rows.append((f,len(norm(r)),lev(norm(r),norm(y)),t,peak))
    costs=sorted(r[3] for r in rows)
    print(run,init, 'total',sum(costs),'p50',costs[22],'p95',costs[42],'peak',max(r[4] for r in rows))
    return rows
a,b,c=read('native'),read('small'),read('basefp')
for cat in ['','Mandarin','Northeastern','Beijing','Southwestern','Zhongyuan','Jiao-Liao','Ji-Lu','Jiang-Huai','Lan-Yin']:
    print(cat or 'all',end=' ')
    for rows in a,b,c:
        r=[x for x in rows if x[0].startswith(cat)]
        n=sum(x[1] for x in r)
        e=sum(x[2] for x in r)
        print(n,e,round(e/n*100,2),sum(x[2]==0 for x in r),end=' | ')
    print()
print('base better, equal, small better',*[sum((x[2]-y[2])*sign>0 if sign else x[2]==y[2] for x,y in zip(a,b)) for sign in [-1,0,1]])
with open('../../docs/Base对比.csv','w',encoding='utf-8-sig',newline='') as f:
    w=csv.writer(f)
    w.writerow(['样本','参考字数','Base8位编辑数','Small8位编辑数','Base浮点编辑数','Base8位秒','Small8位秒','Base浮点秒','Base8位累计峰值MiB','Small8位累计峰值MiB','Base浮点累计峰值MiB'])
    for x,y,z in zip(a,b,c):w.writerow([*x[:3],y[2],z[2],x[3],y[3],z[3],x[4],y[4],z[4]])
