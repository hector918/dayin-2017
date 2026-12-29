from collections import Counter
import pyarrow.parquet as pq, pathlib, json
p=pathlib.Path('clips');p.mkdir(exist_ok=True)
counts=Counter(); records=[]
for batch in pq.ParquetFile('ke.parquet').iter_batches(32):
 for row in batch.to_pylist():
  tag=row['Dialect']
  if counts[tag]>=5: continue
  counts[tag]+=1
  name=tag+str(counts[tag])+'.wav'
  (p/name).write_bytes(row['audio']['bytes'])
  records.append([name,row['Text'],row['ID']])
 if len(records)==45:break
(p/'refs.json').write_text(json.dumps(records,ensure_ascii=False),encoding='utf8')
print(counts)
