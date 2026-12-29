# 大音无障碍阅读器

面向视障学生的 Windows 离线阅读软件。主体使用 C++17 和 Win32，支持 DAISY 教材、普通录音文件、播放变速、书签和离线语音查找。封面与阅读窗口沿用原来的两套操作。下表为封面按键。

| 按键 | 操作 |
| --- | --- |
| 空格 | 按住说出书名或目录名，松开查找 |
| 左、右 | 上一首、下一首 |
| 上、下 | 减速、加速 |

阅读窗口按空格播放或暂停，Esc 停止，左右换句（同步段），上下换段（标题）。Ctrl 加左右快退或快进 5 秒，Ctrl 加上下调音量。Ctrl+D 在当前教材依次保存五个书签，Ctrl+1 至 5 返回。正文高亮跟随教材的 SMIL 时间片段。

封面能识别“播放、开始、暂停、继续、上一首、下一首”。动态目录与同名候选朗读使用本机中文 SAPI 语音。点显器菜单提供读屏文字跟随、可选 NVDA 消息与原配阅读器入口。支持 20 方和 40 方模拟点显，文星 40 方直连需原厂驱动和 USB 环境。设备通信未经真机验证。

## 构建

在 Linux 上安装带 POSIX 线程支持的 i686 MinGW-w64 C/C++ 工具链和 binutils。从仓库根目录执行以下命令。

```bash
bash player/build-reader.sh
```

输出位于 `out/engine-dev/`，主程序为 `Dayin.exe`，教材检查工具为 `CheckBooks.exe`。将自己的教材放到程序旁的 `data` 或 `Release/data` 目录。没有识别模型时可以通过方向键听书。

02、03 版按需启动 legacy/DayinPlugins.exe，以精简模式调用原版 Core 和中文翻译器。通用盲文使用动态加载的 Liblouis 和 zhcn-cbs.ctb。原配阅读器入口使用单独的 daisy/MSIDE.exe，保留旧命令及设备配置。构建见 player/build-braille.sh，原配文星 DLL 从授权原包提取。player/mock-display.cpp 仅供隔离测试使用，不能放进发行包。

公开仓库只提供源码。默认构建缺少出版方图像和语音提示，仅供开发验证。正式版本须先备齐 `player/art`、`player/prompts` 两个资源目录，文件清单见 `player/prompts.rc`。请勿将缺少语音提示的构建用于学生。模型、运行包、原始教材和实测资料另行管理。

## 目录

- `player` 包含阅读引擎、界面、测试和打包脚本。以本页的构建入口为准，子目录文档还记录了早期原型的工具链。
- `prototype` 和 `asr` 包含语音识别实验、导出和原生执行程序。
- `lab` 包含 Windows 环境检查工具。

主程序以兼容 Windows 7、10、11 为目标。已在 Windows 10 虚拟机进行功能回归，原生 Windows 7、11 和实体辅助设备仍待验收。第三方组件的许可见各自的源码及许可文件。

### R2.8 回归

在隔离测试目录中运行 reader-test.exe。可选图文用例使用 test.bmp。在含 voice.wav 和 tempo.wav 的测试工作目录执行 player/sample-test.ps1，生成三标题 NCC 用例。覆盖报书名时的标题切换、首次操作提示、共享音频标题的保留与连播去重、快退边界、一个 par 多条音频、缺时码、同一 sent 多个 par 和旧书签导入。连续录音缺少分界时不能精确分句，请按 CheckBooks 的报告补齐配书时码。放入授权的 legacy 目录后验证原版 8 个注册项、中文点阵和强制退出后的备用翻译。

测试目录放入 braille 组件后会验证中文转换和 20 方翻页。测试 40 方硬件回传时仅在隔离目录中使用 i686 MinGW-w64 将 mock-display.cpp 编为名为 StarLibDriver.dll 的测试 DLL，并设置 DAYIN_MOCK_DISPLAY=1。测试也会启动一个没有窗口的模拟进程，快进超时计时，验证返回及直连恢复。请勿替换正式目录中的驱动。

内部打包需要原版封装文件和 liblouis_3.24.0.orig.tar.gz。release_r2.py 从原包按哈希核对并读取文星驱动，输出三个 ZIP、校验文件和配套开源代码。动态提示依赖本地中文 SAPI。旧目录与教材在授权的本地环境中管理。

### 出版方测试包 R2.8 P1

在构建机项目根目录执行以下命令，读取 dists 中已校验的 R2.8 包，输出到 publisher。主程序和模型沿用原包。独立的 32 位反馈工具只查询系统、文件和音频格式，在桌面或临时目录生成中文反馈表。传入 --quiet 时只写临时目录，不启动记事本。操作说明见 player/PublisherTest.txt。

    i686-w64-mingw32-gcc -static -O2 -s -municode -mwindows -Wall -Wextra lab/feedback.c -lwinmm -lshell32 -o feedback.exe
    python3 player/publisher_test.py
