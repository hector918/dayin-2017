# Run from asr/ with the original torchaudio frontend for matched inputs.
import torch,torchaudio,json,numpy as np,yaml
from pathlib import Path
torch.set_num_threads(2)
torch.manual_seed(0)
cfg=yaml.safe_load(Path('train.yaml').read_text())['dataset_conf']['fbank_conf']
Path('fbank').mkdir(exist_ok=True)
for file,*_ in json.loads(Path('clips/refs.json').read_text()):
    audio,sr=torchaudio.load('clips/'+file)
    assert sr==16000
    a=torchaudio.compliance.kaldi.fbank(audio*32768,**cfg)
    np.save('fbank/'+file+'.npy',a.numpy())
