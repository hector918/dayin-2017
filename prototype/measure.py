import time
now=time.perf_counter
start=now()
import sys,json,psutil,os,wave
from pathlib import Path
from engine import Engine,np
mode=sys.argv[1]
cfg=sys.argv[2]
root=Path(sys.argv[3])
p=psutil.Process()
def memory():
    m=p.memory_info()
    return [round(v/1048576,2) for v in (m.rss,getattr(m,'peak_wset',0),getattr(m,'private',0))]
engine=Engine(mode+'.onnx',prepack='nopack' not in cfg)
print(json.dumps(dict(mode=mode,cfg=cfg,init=now()-start,mem=memory())),flush=True)
refs=json.loads((root/'refs.json').read_text(encoding='utf8'))
for name,ref,uid in refs:
    with wave.open(str(root/name)) as w:
        dur=w.getnframes()/16000
        pcm=w.readframes(w.getnframes())
    ticks=[]
    s=engine.start()
    if cfg.startswith('wav'):
        t=now()
        for offset in range(0,len(pcm),3200):
            t0=now()
            s.push(pcm[offset:offset+3200])
            ticks.append(now()-t0)
        end=now()
        pred=s.finish()
        tail=now()-end
    else:
        x=np.load('fbank/'+name+'.npy')
        t=now()
        for i in range(0,len(x)-6,64):
            t0=now()
            pred=s.decode(x[i:i+67])
            ticks.append(now()-t0)
        tail=None
    cost=now()-t
    print(json.dumps(dict(file=name,ref=ref,pred=pred,duration=dur,elapsed=cost,steps=ticks,tail=tail,mem=memory()),ensure_ascii=False),flush=True)
