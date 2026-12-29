from pathlib import Path
import csv,re,json
root=Path(__file__).resolve().parent
items=[]
with (root.parent/'original/检查/乐器目录.csv').open(encoding='utf-8-sig') as f:
    for row in csv.DictReader(f):
        if not row['乐器']:continue
        name=re.sub(r'^\d+\s*','',row['乐器'])
        category=row['类别'].split('、')[-1]+' · '+row['分组']
        assert re.fullmatch('aud[0-9]{3}.mp3',row['标题音频'])
        assert row['标题起点']=='00:00:00'
        ms=round(1000*float(row['标题终点'].split(':')[-1]))
        parts=','.join('L'+json.dumps(v,ensure_ascii=False) for v in (name,category,row['标题音频']))
        items.append('{'+parts+','+str(ms)+'},')
assert len(items)==60
(root/'catalog.inc').write_text('\n'.join(items)+'\n',encoding='utf8')
