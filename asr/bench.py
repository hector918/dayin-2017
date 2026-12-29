import time,sys,json,functools,psutil,pathlib,os
clock=time.perf_counter
start=clock()
import torch,dolphin,soundfile as sf
from dolphin.processor import extract_feats
torch.set_num_threads(2)
torch.manual_seed(0)
p=psutil.Process()
def stats():
 m=p.memory_info()
 return [round(m.rss/1048576),round(getattr(m,'peak_wset',0)/1048576)]
model=dolphin.load_model('small.cn.streaming',model_dir='.',device='cpu')
print('startup',round(clock()-start,3),stats(),flush=True)
refs=json.loads(pathlib.Path('clips/refs.json').read_text(encoding='utf8'))
orig=model.decode
with torch.inference_mode():
 for mode in ['mask16','full']:
  model.decode=functools.partial(orig,simulate_streaming=False,decoding_chunk_size=16) if mode=='mask16' else orig
  for name,text,uid in refs[:int(sys.argv[1])]:
   audio,sr=sf.read('clips/'+name,dtype='float32')
   assert sr==16000
   t=clock()
   r=dolphin.transcribe(model,torch.from_numpy(audio).reshape(1,-1),lang_sym='zh',region_sym='CN')
   print(json.dumps([mode,name,text,r.text_nospecial,len(audio)/sr,round(clock()-t,4),*stats()],ensure_ascii=False),flush=True)
