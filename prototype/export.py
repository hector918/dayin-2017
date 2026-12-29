"""Run from asr/ using venv/bin/python ../prototype/export.py."""
import sys, pathlib
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/'asr'))
import torch, dolphin, onnx, numpy as np
from onnx import helper as h, numpy_helper as nh, TensorProto as T
torch.set_num_threads(2)
class Block(torch.nn.Module):
    def __init__(self, model):
        super().__init__()
        self.encoder=model.encoder
        self.projection=model.ctc.ctc_lo
    def forward(self, mel, history, conv):
        out, keys, memory=self.encoder.forward_chunk(mel,history.shape[2],-1,history,conv,att_mask=mel.new_zeros((1,1,1)))
        return self.projection(out).argmax(-1),keys,memory
name=sys.argv[1] if len(sys.argv)>1 else 'small.cn.streaming'
if name not in ('small.cn.streaming','base.cn.streaming') or not pathlib.Path(name+'.pt').exists():
    raise SystemExit('Run in the matching directory with .pt and train.yaml')
raw=dolphin.load_model(name,model_dir='.',device='cpu')
cfg=raw.model_configs['encoder_conf']
layers,heads=cfg['num_blocks'],cfg['attention_heads']
model=Block(raw).eval()
del raw
x=(torch.randn(1,67,80),torch.zeros(layers,heads,16,2*cfg['output_size']//heads),
   torch.zeros(layers,1,cfg['cgmlp_linear_units']//2,cfg['cgmlp_conv_kernel']-1))
print('weights',sum(p.numel() for p in model.parameters()),flush=True)
with torch.no_grad():
    torch.onnx.export(model,x,'structure.onnx',opset_version=17,export_params=False,do_constant_folding=False,
        input_names=['mel','history','conv'],output_names=['ids','keys','memory'],
        dynamic_axes={'mel':{1:'frames'},'history':{2:'past'},'ids':{1:'steps'},'keys':{2:'total'}})

# External tensors keep the export peak bounded; per-output linear scales.
def pack(tag, quantized):
    graph=onnx.load('structure.onnx')
    g=graph.graph
    params=dict(model.named_parameters())
    params.update(dict(model.named_buffers()))
    names={v.name for v in g.input[3:]}
    del g.input[3:]
    linear={n.output[0]:n.input[0] for n in g.node if n.op_type=='Transpose'
            and n.input[0] in names and params[n.input[0]].ndim==2}
    nodes=[]
    def node(op,ins,outs,**kw):
        nodes.append(h.make_node(op,ins,outs,**kw))
    for n in g.node:
        if not quantized or n.op_type!='MatMul' or n.input[1] not in linear:
            if not (quantized and n.op_type=='Transpose' and n.output[0] in linear):
                nodes.append(n)
            continue
        x,w=n.input[0],linear[n.input[1]]
        node('DynamicQuantizeLinear',[x],[w+'x',w+'xs',w+'xz'])
        node('MatMulInteger',[w+'x',w,w+'xz',w+'z'],[w+'i'])
        node('Cast',[w+'i'],[w+'f'],to=T.FLOAT)
        node('Mul',[w+'xs',w+'s'],[w+'scale'])
        node('Mul',[w+'f',w+'scale'],list(n.output))
    del g.node[:]
    g.node.extend(nodes)
    filename=tag+'.bin'
    with open(filename,'wb') as f:
        def write(name,a):
            a=np.ascontiguousarray(a)
            f.write(bytes((-f.tell())%64))
            t=nh.from_array(a,name)
            onnx.external_data_helper.set_external_data(t,location=filename,offset=f.tell(),length=a.nbytes)
            f.write(a.data)
            t.ClearField('raw_data')
            g.initializer.append(t)
        for name in sorted(names):
            a=params[name].detach().numpy()
            if quantized and name in linear.values():
                scale=np.maximum(abs(a).max(axis=1)/127,1e-10)
                q=(np.rint(a/scale[:,None])+128).clip(1,255).astype('uint8')
                write(name,q.T)
                g.initializer.extend([nh.from_array(scale,name+'s'),nh.from_array(np.array(128,dtype='uint8'),name+'z')])
            else:
                # Limit positional table for short utterances (at most 30 seconds).
                if name.endswith('.pe'): a=a[:,:1024]
                write(name,a)
    onnx.save(graph,tag+'.onnx')
    onnx.checker.check_model(tag+'.onnx')
    print(tag,len(linear),pathlib.Path(filename).stat().st_size,flush=True)
pack('int8',True)
pack('fp32',False)
