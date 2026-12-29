import wave
from pathlib import Path
import numpy as np
from engine import Engine
m=Engine('int8.onnx')
with wave.open('clips/Northeastern1.wav','rb') as w:
    raw=w.readframes(w.getnframes())
expected=m.wav('clips/Northeastern1.wav')
assert expected=='参与风筝表演的都是世界级顶尖高手',expected
for step in [512,4096,len(raw)]:
    s=m.start()
    for j in range(0,len(raw),step): s.push(raw[j:j+step])
    assert s.finish()==s.finish()==expected
    try: s.push(b'')
    except ValueError: pass
    else: raise AssertionError('closed')
for bad in [b'0',bytes(960002)]:
    try:m.start().push(bad)
    except ValueError:pass
    else:raise AssertionError('size')
for n in [0,1359,1360,10959,10960,10961,16000]:
    s=m.start();s.push(bytes(n*2));print(n,repr(s.finish()))
print('passed')
