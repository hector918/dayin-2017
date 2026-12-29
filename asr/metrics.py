import json,statistics as st,math,re,glob
def norm(s):return re.sub('[^a-z0-9一-龥]','',re.sub('<[^>]*>','',s).lower())
def lev(x,y):
 d=list(range(1+len(x)))
 for j,b in enumerate(y,1):
  p=[j]
  for i,a in enumerate(x,1):p.append(min(d[i]+1,p[-1]+1,d[i-1]+(a!=b)))
  d=p
 return d[-1]
def load(path):
 head,*rows=[json.loads(s) for s in open(path+'.jsonl')]
 return head,rows
def calc(rows):
 err=sum(lev(norm(r['ref']),norm(r['pred'])) for r in rows)
 tot=sum(len(norm(r['ref'])) for r in rows)
 return err,tot,round(100*err/tot,2),sum(norm(r['ref'])==norm(r['pred']) for r in rows),round(sum(r['elapsed'] for r in rows),2),max(r['mem'][1] for r in rows)
if __name__=='__main__':
 for path in glob.glob('*-*.jsonl'):
  if not open(path).readline():continue
  head,rows=load(path[:-6]);print(path,len(rows),head,calc(rows) if rows else '')
 a=load('fp32-matched')[1];b=load('int8-matched')[1]
 print('diff fp32 vs pytorch',sum(x['pred']!=json.loads(y)[2] for x,y in zip(a,open('winchunks.jsonl'))))
 for x,y in zip(a,b):
  if x['pred']!=y['pred']:print(x['file'],x['ref'],x['pred'],y['pred'])
