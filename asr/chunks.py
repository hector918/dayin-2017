from time import perf_counter as clock
import torch,dolphin,soundfile as sf,json,pathlib,sys,psutil
from dolphin.processor import extract_feats
torch.set_num_threads(2)
torch.manual_seed(0)
m=dolphin.load_model('small.cn.streaming',model_dir='.',device='cpu')
e=m.encoder
syms={int(n):t for t,n in (l.strip().split() for l in open('units.txt',encoding='utf8'))}
def text(ids):
 return ''.join(syms[x] for i,x in enumerate(ids) if x and (i==0 or x!=ids[i-1]) and not syms[x].startswith('<'))
refs=json.loads(pathlib.Path('clips/refs.json').read_text(encoding='utf8'))
with torch.inference_mode():
 for name,ref,uid in refs[:int(sys.argv[1])]:
  audio,sr=sf.read('clips/'+name,dtype='float32')
  x=extract_feats([torch.from_numpy(audio)[None,:]],m.model_configs)['feats']
  step=16*e.embed.subsampling_rate
  ctx=e.embed.right_context+1
  size=step-e.embed.subsampling_rate+ctx
  att=cnn=torch.zeros((0,0,0,0))
  ids=[]; ms=[]; parts=[]
  for pos in range(0,x.shape[1]-ctx+1,step):
   t=clock()
   y,att,cnn=e.forward_chunk(x[:,pos:pos+size,:],len(ids),-1,att,cnn,att_mask=torch.zeros(1,1,1))
   ids+=m.ctc.log_softmax(y)[0].argmax(-1).tolist()
   parts.append(text(ids));ms.append(round(1000*(clock()-t)))
  print(json.dumps([name,ref,text(ids),len(audio)/sr,ms,parts,psutil.Process().memory_info().rss//1048576],ensure_ascii=False),flush=True)
