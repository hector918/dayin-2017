# 大音 ASR 可行性原型

原生 Windows x64 测试包在项目 out/Dayin-ASR。解压后把一个 WAV 拖到 Test.cmd，或在终端调用 dayin.exe A.wav B.wav。每个文件单声道、16 kHz、PCM16、85 毫秒至 30 秒。输入是录好的文件，输出是 UTF-8 文本，目前没有接入麦克风或阅读器。原生版使用 ONNX Runtime 1.20.1 与微软 VC++ x64 运行库。尚未验证 Win7 和 x86。

## 目录

- native/dayin.c 为 Win32 控制台程序，含 WAV 读取、滤波器组特征、分块缓存管理和 CTC 去重。仅对配套模型和词表有效。CLI 支持一次传入多个文件，进程只初始化模型一次。
- engine.py 是便于接入音频采集器的 Python 参考接口，需要 NumPy、ONNX Runtime。每次指令新建会话，Engine 可复用。push 返回当前累计文字，finish 补齐尾块并返回最终文字。只应在 finish 后触发操作。空白和过短输入可能返回空串。
- export.py 和 offline.patch 用于从上游 PyTorch 权重生成两个 ONNX 模型。features.py、measure.py、test_engine.py、metrics.py、analyze.py 用于对照及测试。

```python
from engine import Engine
engine = Engine('int8.onnx')
print(engine.wav('sample.wav'))
# 实时调用时以 little-endian PCM16 字节分块送入
session = engine.start()
for data in audio_blocks:
    partial = session.push(data)
final = session.finish()
```

## 复现

1. 本工作区已有 asr/venv、修改后的 asr/dolphin 和权重。新环境需从 https://github.com/DataoceanAI/Dolphin 的 78ea615194777f91a3970ff010b5d678d0bbf5f0 复制 dolphin 目录至 asr，再在 asr 下执行 patch -p1 < ../prototype/offline.patch 一次。保留原项目 LICENSE。模型源为 https://huggingface.co/DataoceanAI1/dolphin-cn-dialect-small-streaming ，下载 small.cn.streaming.pt、global_cmvn、train.yaml 和 units.txt 放到 asr。只用可信的官方权重，SHA-256 见验证记录。
2. 使用 Python 3.10，torch 和 torchaudio 2.6.0 CPU 版、numpy 1.26.4、onnx 1.17.0、onnxruntime 1.20.1、torch-complex、pyyaml、tqdm、pydub、soundfile、psutil。在 asr 中运行 venv/bin/python ../prototype/export.py，生成 int8.onnx、int8.bin、fp32.onnx 和 fp32.bin。ONNX 图与对应的 bin 数据必须在同一目录。开发导出过程占用明显高于运行成品。
3. 使用已有的 dayin-wine:bookworm 镜像执行 bash prototype/native/build.sh。若没有镜像，从项目根目录执行 docker build -t dayin-wine:bookworm lab。原生版将 dayin.exe、int8.onnx、int8.bin、units.txt 和 onnxruntime.dll 放在同一目录，随附许可证和修改说明。头文件来自 Microsoft ONNX Runtime v1.20.1。
4. 测试语料位于本地 asr/clips，按验证记录抽样，未附带发布。先在 asr 内运行 features.py 生成匹配特征。Windows 上运行 python measure.py int8 matched ../clips 和 python measure.py fp32 matched ../clips，工作目录内需有 fbank 和模型词表，另以 int8 wav 模式测真实前端。各进程 stdout 用 UTF-8 分别保存至 int8-matched.jsonl、fp32-matched.jsonl 和 int8-wav.jsonl。按 refs.json 顺序向 dayin.exe 一次传入 45 个绝对或相对音频路径，标准输出和错误分别保存到 native.out、native.times。在 asr 下执行 venv/bin/python ../prototype/analyze.py。未随包分发原始语料、个人凭据或测试机连接脚本。

## Base Streaming 复现

在 asr/base 中准备 [官方 Base Streaming](https://huggingface.co/DataoceanAI1/dolphin-cn-dialect-base-streaming) 的 base.cn.streaming.pt、global_cmvn、train.yaml 和 units.txt。权重 SHA-256 为 `62e4c11fe1e0e42bd34e444172c5a05e792c4b5a03750f794fa3206fc0649cd7`。

- 在 asr/base 运行 `../venv/bin/python ../../prototype/export.py base.cn.streaming`。独立输出目录可避免覆盖 Small 的模型。Python 参考接口会从 ONNX 输入形状读取缓存大小。
- 从项目根目录执行 `bash prototype/native/build.sh base`，复制 dayin-base.exe 到 Base 独立测试目录并改名为 dayin.exe。其余步骤与 Small 一致。Base 有 6 层、8 头、1024 个卷积缓存通道，Small 有 12 层、12 头、1536 个通道。不要交换这两个程序的模型文件。
- Base 浮点对照使用独立目录，其中图文件 fp32.onnx 复制为 int8.onnx 以复用同一个 Base 可执行文件，图引用的 fp32.bin 保持原名。并未将浮点权重量化。
- 使用相同顺序的 WAV，按上面的标准输出和标准错误记录方法，分别命名为 native（Base 8 位）、small（Small 8 位）、basefp（Base FP32）加 .out 和 .times 后缀。在 asr/base 运行 `python3 ../../prototype/compare.py` 生成对比 CSV。
