# Windows 原型源码

使用 lab/Dockerfile 构建 dayin-wine:bookworm，再从项目根目录运行以下命令。

```sh
docker build -t dayin-wine:bookworm lab
docker build -t dayin-cxx player
bash player/build.sh
```

生成 player/Dayin.exe、base.exe 和 small.exe。将两个识别程序分别命名为 base/worker.exe 和 small/worker.exe，放到主程序旁。两个子目录需要对应量化版 int8.bin、int8.onnx、units.txt 和 onnxruntime.dll。可用测试包内现成目录。附带的 catalog.inc 和 phones.inc 已生成，运行无需 Python。若需重建，使用 original/检查/乐器目录.csv、asr/units.txt 和构建期依赖 pypinyin 0.56.0，再运行 catalog.py 和 phonetic.py。miniaudio.h 为 0.11.22。

safety.cpp、fault.cpp 仅用于隔离测试机，不发给学生。故障测试子程序会主动触发测试异常。测试需以原型目录为工作目录，另备 title-tests/aud005.wav 及两个模型按目录顺序生成的 base-titles.txt、small-titles.txt。ui-test.cpp 单独用 MinGW g++ -static 编译，在非交互测试会话中检查窗口。检查结果与限制见 docs/播放器可靠性.md。

## 32 位主程序和兼容识别引擎

在已构建 dayin-cxx 镜像的环境下执行以下命令。worker32.sh 获取固定 SHA-256 的微软 NuGet 包，需 curl 和 unzip。编译时替换识别程序中的 DLL 文件名，保留已有的 64 位引擎。
```sh
bash player/build-x86.sh
bash player/worker32.sh
python3 player/bundle32.py
```
out/x86/Dayin-Reader-x86-update.zip 与上一版模型包合并。测试时复制 out/x86/Dayin.exe 到测试目录内，使用该目录作为工作目录。safety.exe 默认自动选择，在 Win10 x64 使用 safety.exe x86 强制验证 32 位路径。纯 32 位 Wine 测试用无写权限的普通用户执行 player/wine32-test.sh，需 out/x86 下双模型及 worker32 文件、title-tests/aud005.wav、ui-test.exe 和 ipc32.exe，以及根目录的 check32.exe。实际应用禁止分发测试程序。

## 动态阅读引擎

使用 MinGW i686 POSIX 在开发机运行 bash player/build-reader.sh。部署 Dayin.exe 时保留 pugixml-LICENSE.md 及原 miniaudio、pypinyin 的许可。引擎识别程序的放置方式与兼容版相同。先前的 ui-test.cpp 针对旧 audio 目录回退模式。现在以 nav-test.cpp 和 read-test.cpp 测试动态教材，工作目录中 Release/data 放原书，data 放五册旧样书。仅用于内部回归，测试工具不发给学生。详见 docs/阅读引擎开发记录.md。

## 视障儿童界面

view.inc 和 controls.hpp 实现原生树、正文、快捷键、菜单和阅读位置。build-reader.sh 使用 windres 把 prompts.rc 与 prompts 目录的内部测试 WAV 嵌入主程序。voice.txt 为文案，prompts.ps1 用于在装有 Huihui Desktop 的开发机生成样音，学生端不执行。nav-test.exe 会重建专用的 HKCU\Software\Dayin\ReaderTest 测试键，须在隔离测试账户运行。仅内部验证，尚未外发。
