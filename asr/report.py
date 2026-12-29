import json,statistics as stats,math,collections,re,pathlib,csv
p=pathlib.Path('../docs')
def dist(a,b):
 prev=list(range(len(b)+1))
 for i,x in enumerate(a,1):
  cur=[i]
  for j,y in enumerate(b,1):
   cur.append(min(prev[j]+1,cur[-1]+1,prev[j-1]+(x!=y)))
  prev=cur
 return prev[-1]
def clean(a):return re.sub(r'[^a-z0-9\u4e00-\u9fff]','',a.lower())
def pct(t):return sorted(t)[math.ceil(.95*len(t))-1]
def cer(rows):return sum(r[6] for r in rows)/sum(r[7] for r in rows)
out=collections.defaultdict(list)
data=open('windows.jsonl',encoding='utf8').read().splitlines()
def add(mode,file,a,b,d,t,mem):
 out[mode].append([file,mode,d,t,mem,int(clean(a)==clean(b)),dist(clean(a),clean(b)),len(clean(a))])
for l in data[1:]:
 m,f,a,b,d,t,mem,peak=json.loads(l)
 add(m,f,a,b,d,t,mem)
steps=[]
if pathlib.Path('winchunks.jsonl').exists():
 for l in open('winchunks.jsonl',encoding='utf8'):
  f,a,b,d,ms,parts,mem=json.loads(l)
  add('ctc',f,a,b,d,sum(ms)/1000,mem)
  steps.extend(ms)
for k,rows in out.items():print(k,len(rows),round(cer(rows),4),sum(r[5] for r in rows))
if len(data)!=91 or len(out['ctc'])!=45:quit()
assert [r[0] for r in out['mask16']]==[r[0] for r in out['full']]==[r[0] for r in out['ctc']]
with open(p/'ASR明细.csv','w',encoding='utf-8-sig',newline='') as f:
 c=csv.writer(f)
 c.writerow(['样本','模式','音频秒','计算秒','采样工作集MiB','整句匹配','字符编辑数','参考字符数','KeSpeech ID'])
 ids={name:uid for name,_,uid in json.load(open('clips/refs.json'))}
 for rows in out.values():
  for r in rows:c.writerow(r+[ids[r[0]]])
labels={'mask16':'16 帧分块掩码','full':'整句','ctc':'分块 CTC'}
duration=sum(r[2] for r in out['full'])
report=f'''# Dolphin 中文方言 Small Streaming 首轮实测

2026-12-29 · 自有 Windows 10 虚拟机 · [环境与模型版本](验证记录.md) · [逐条数据](ASR明细.csv)

## 试验结论

指定权重可以在这台 8 GB Windows 10 虚拟机上用 CPU 识别中文录音。进程内计时从导入依赖到模型加载完毕为 {data[0].split()[1]} 秒。前两轮同一进程报告的峰值工作集为 {max(json.loads(l)[7] for l in data[1:])} MiB，已经超过原先设想的 2 GB 整机内存。此原型不适合直接定为低配发行版。

共 45 条不同录音，合计 {duration:.1f} 秒。三轮使用同一批文件。每组 5 条，未使用热词和指令词典。字错误率越低越好。

| 模式 | 字错误率 | 整句完全匹配 | 总计算秒数 | 单条中位秒数 | 单条 P95 秒数 | 实时率 |
|---|---:|---:|---:|---:|---:|---:|
'''
for k,rows in out.items():
 ts=[r[3] for r in rows]
 report+=f'| {labels[k]} | {cer(rows):.2%} | {sum(r[5] for r in rows)}/45 | {sum(ts):.2f} | {stats.median(ts):.3f} | {pct(ts):.3f} | {sum(ts)/duration:.3f} |\n'
report+='''
## 按 KeSpeech 标注分组

| 组别 | 16 帧分块掩码 | 整句 | 分块 CTC |
|---|---:|---:|---:|
'''
for key,label in zip('Mandarin Beijing Southwestern Zhongyuan Northeastern Lan-Yin Jiang-Huai Ji-Lu Jiao-Liao'.split(),'普通话 北京 西南 中原 东北 兰银 江淮 冀鲁 胶辽'.split()):
 report+=f'| {label} | '+ ' | '.join(f'{cer([r for r in rows if r[0].startswith(key)]):.2%}' for rows in out.values())+' |\n'
report+=f'''
## 怎样读这些数

- 前两轮用同一流式权重，整段录音一次传入，固定 zh / CN，CTC 候选加注意力重评分，束宽 10。第一轮按 16 个编码帧限制注意力，第二轮使用全句上下文。耗时含特征提取，不含读盘。第一轮不是边说边识别。
- 第三轮先计算整段特征，再以约 640 毫秒的步长送入带缓存的编码器，用 CTC 贪心输出部分文字。共 {len(steps)} 块，单块计算中位数 {stats.median(steps):.0f} 毫秒、P95 为 {pct(steps)} 毫秒。耗时只含分块推理和文字拼接，不含特征提取、录音等待及音频播放。解码策略不同，不能只依据速度排名。这不是实时麦克风端到端测试。
- 字错误率按删除标点和空格、保留汉字及小写英数字后的编辑距离总和除以参考字符总数。完全匹配按同样规则判断。实时率为总计算时间除以音频时长，小于 1 表示平均计算跟得上音频。P95 使用最近秩法。工作集采样不等于内存峰值。
- 同一台机器串行运行，未重复多轮，不代表最低配置。未验证 Win7、无 AVX、2 GB、儿童、自然方言对话或真实指令成功率。下一轮应对照 Base，使用当地说法和易混书名，统计选对内容比例及松键延迟。
'''
(p/'ASR实测.md').write_text(report,encoding='utf8')
