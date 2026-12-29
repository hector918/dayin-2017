"""Dolphin Base / Small Streaming CTC: push mono 16 kHz signed PCM16 blocks, then finish()."""
from pathlib import Path
import wave
import numpy as np
import onnxruntime as ort

# Kaldi-style fbank, 25 ms window and 10 ms hop. No random dither.
win=(.5-.5*np.cos(2*np.pi*np.arange(400)/399))**.85
mel=lambda hz:1127*np.log1p(hz/700)
bins=np.linspace(mel(20),mel(8000),82)
bank=np.maximum(0,1-np.abs(mel(np.arange(257)*16000/512)[:,None]-bins[1:-1])/(bins[1]-bins[0]))
def fbank(samples):
    frames=np.lib.stride_tricks.sliding_window_view(samples,400)[::160].astype(np.float64)
    frames-=frames.mean(axis=1,keepdims=True)
    frames-=.97*np.pad(frames,((0,0),(1,0)),mode='edge')[:,:-1]
    power=abs(np.fft.rfft(frames*win,512))**2
    return np.log(np.maximum(np.einsum('ij,jk->ik',power,bank),np.finfo(np.float32).eps)).astype(np.float32)

class Engine:
    def __init__(self,path,threads=2,prepack=True):
        opts=ort.SessionOptions()
        opts.intra_op_num_threads=threads
        opts.inter_op_num_threads=1
        opts.enable_cpu_mem_arena=False
        if not prepack:
            opts.add_session_config_entry('session.disable_prepacking','1')
        self.session=ort.InferenceSession(str(path),opts,providers=['CPUExecutionProvider'])
        shapes={i.name:i.shape for i in self.session.get_inputs()}
        self.history_shape=(*shapes['history'][:2],0,shapes['history'][3])
        self.conv_shape=tuple(shapes['conv'])
        self.units={int(n):v for v,n in (s.split() for s in Path(path).with_name('units.txt').read_text(encoding='utf8').splitlines())}
    def start(self):
        return Utterance(self)
    def wav(self,path):
        with wave.open(str(path),'rb') as w:
            if (w.getnchannels(),w.getframerate(),w.getsampwidth())!=(1,16000,2):
                raise ValueError('需要 16 kHz 单声道 PCM16 WAV')
            s=self.start()
            while block:=w.readframes(1600):
                s.push(block)
            return s.finish()

class Utterance:
    def __init__(self,engine):
        self.engine=engine
        self.history=np.zeros(engine.history_shape,np.float32)
        self.conv=np.zeros(engine.conv_shape,np.float32)
        self.pending=b''
        self.count=0
        self.closed=False
        self.text=''
        self.prev=0
    def decode(self,features):
        ids,self.history,self.conv=self.engine.session.run(None,{'mel':features[None],'history':self.history,'conv':self.conv})
        for k in ids[0]:
            token=self.engine.units[k]
            if k and k!=self.prev and not token.startswith('<'):
                self.text+=token
            self.prev=k
        return self.text
    def push(self,pcm):
        if self.closed or len(pcm)%2:
            raise ValueError('录音已结束或 PCM16 字节不完整')
        if self.count+len(pcm)>30*32000:
            raise ValueError('指令最长 30 秒')
        self.count+=len(pcm)
        self.pending+=pcm
        # 67 frames produce 16 encoder steps. Preserve 3 overlapping frames.
        needed=2*(400+66*160)
        while len(self.pending)>=needed:
            self.decode(fbank(np.frombuffer(self.pending[:needed],'<i2')))
            self.pending=self.pending[2*64*160:]
        return self.text
    def finish(self):
        if not self.closed and len(self.pending)>=2*(400+6*160):
            self.decode(fbank(np.frombuffer(self.pending,'<i2')))
        self.closed=True
        self.pending=b''
        return self.text

if __name__=='__main__':
    import argparse
    cli=argparse.ArgumentParser()
    cli.add_argument('wav',nargs='+')
    cli.add_argument('--model',default=Path(__file__).with_name('int8.onnx'))
    args=cli.parse_args()
    engine=Engine(args.model)
    for path in args.wav:
        print(engine.wav(path),flush=True)
