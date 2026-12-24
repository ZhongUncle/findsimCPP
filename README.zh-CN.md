# findsimCPP

[![macOS CI](https://github.com/ZhongUncle/findsimCPP/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/ZhongUncle/findsimCPP/actions/workflows/build.yml)
[![Release](https://img.shields.io/github/v/release/ZhongUncle/findsimCPP)](https://github.com/ZhongUncle/findsimCPP/releases/latest)
[![License: Apache-2.0](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)
[![Downloads](https://img.shields.io/github/downloads/ZhongUncle/findsimCPP/total)](https://github.com/ZhongUncle/findsimCPP/releases)

[English](README.md) · [实现和缓存格式](ARCHITECTURE.md) · [Apache-2.0](LICENSE) · [AI Agent 安装](#让-ai-agent-安装) · [MCP](#通过已有的-mcp-工具调用)

`findsim` 是 macOS 上的相似图片查重工具。它能跨格式比对同一目录里的 JPEG、PNG、WebP 和 Sony ARW，文件名可以不同。扫描在本机完成，可离线使用。

> **Apple M5 实测 · 2,692 张图片 · 4.03 GB · 13.42 秒**
>
> 无特征缓存时，单工作线程耗时 78.85 秒，默认并行版加速 **5.87 倍**。缓存命中后，同一目录预览仅需 **0.121 秒**。各轮分组和保留清单完全一致。[查看测试方法和原始耗时](ARCHITECTURE.md#benchmark)

## 让 AI Agent 安装

把下面的指令复制给能在 Mac 本机执行终端命令的编程助手。安装位置为 `~/.local/bin`，验证时只使用测试程序生成的图片。

```text
请在这台 Mac 上安装 findsimCPP。先检查 Git、Xcode Command Line Tools、
Homebrew 和 Python 3。缺少前置工具时，先告诉我需要安装什么。
使用已有的 https://github.com/ZhongUncle/findsimCPP.git 仓库副本，
或克隆到我的主目录下的新目录。进入仓库根目录，先检查构建和安装脚本。
如果缺少 libwebp，执行 brew install webp。然后运行 make test。
测试全部通过后，依次执行：
  make install-status BINDIR="$HOME/.local/bin"
  make install BINDIR="$HOME/.local/bin"
  "$HOME/.local/bin/findsim" --version
遇到错误就停止。告诉我安装的版本和运行方式。
不要使用 sudo，不要修改 shell 配置，也不要扫描我的照片。
```

## 下载预编译版本

在 [Releases](https://github.com/ZhongUncle/findsimCPP/releases) 中按 Mac 芯片选择 ZIP。两个版本都内置 WebP 解码器，运行时无需安装 Homebrew。

| Mac 芯片 | ZIP 文件名后缀 |
| --- | --- |
| Apple Silicon（M 系列） | `-macos-arm64.zip` |
| Intel | `-macos-x86_64.zip` |

同时下载同一版本的 `SHA256SUMS.txt`。在下载目录中执行以下命令，把示例文件名替换成实际下载的文件名。核对输出与清单对应行一致后再解压。

```sh
shasum -a 256 findsim-1.1.1-macos-arm64.zip
```

解压到新目录后，在该目录运行 `./findsim --version`，再用 `./findsim -i "$HOME/Pictures" --lang zh --dry-run` 预览。程序采用临时签名，未经 Apple 公证。如果 macOS 阻止运行，可以按下方步骤从源码构建。

## 先预览，不改动文件

安装 Xcode Command Line Tools 和 Homebrew 后，在仓库根目录执行以下命令。把示例路径换成自己的图片目录。

```sh
brew install webp
make
./findsim -i "$HOME/Pictures" --lang zh --dry-run
```

两张相似照片的预览示例：

```text
仅预览，不修改任何文件。
✅ 处理完毕，新增 2 条。

⚠️ 发现 1 组重复。
[1] 保留: "sunset.arw" | 删除: "sunset.jpg"
```

**确认后永久删除，不经过废纸篓。** 请先备份原图，逐组检查后再去掉 `--dry-run`。终端只列出文件名，建议另行打开图片核对。

## 通过已有的 MCP 工具调用

findsim 1.1.1 是命令行程序，**没有内置 MCP（模型上下文协议）服务端**。如果你的助手已经连接了能在本机执行命令的 MCP 工具，可以通过该工具运行 findsim。能直接使用本地终端的助手也可以直接执行，无需配置 MCP。

如果工具接受 shell 命令，把下面的示例目录换成你允许扫描的目录：

```sh
"$HOME/.local/bin/findsim" -i "/path/to/approved folder" --lang zh --dry-run
```

如果工具分别接收可执行文件和参数，请将两处路径换成实际的绝对路径。目录名即使包含空格，也要作为一个完整参数传入。

| 字段 | 示例值 |
| --- | --- |
| 可执行文件 | `/Users/example/.local/bin/findsim` |
| 参数列表 | `["-i", "/path/to/approved folder", "--lang", "zh", "--dry-run"]` |

请固定保留 `--dry-run`，这样不会写缓存、询问确认或删除文件。**输出中可能包含文件名。** 处理私人照片时，请确保助手、工具和日志都留在本机。如果输出可能发送到云端，请自行在终端预览。清理时请亲自核对并确认。

## 核对和清理

```sh
./findsim -i "$HOME/Pictures" --lang zh
./findsim --lang zh --help
./findsim --version
```

- 默认扫描当前目录，跳过子目录和符号链接。支持 `.jpg`、`.jpeg`、`.png`、`.webp`、`.arw`，扩展名不区分大小写。ARW 解码取决于 macOS ImageIO 对相机型号的支持。
- 每组保留字节数最大的文件，大小相同则按文件名字节序保留第一个。**RAW 也可能被删除。** 体积最大不一定画质最好。
- 相似度判断可能误判连拍和近似纯色图片。分组具有传递性，若 A 与 B 相似、B 与 C 相似，即使 A 与 C 未达阈值，也会归入同一组。
- 输入小写 `y` 或 `yes` 会一次确认**全部分组**，其他输入取消。程序会在删除前复核文件。扫描期间请勿修改目录。中途失败会停止，已经删除的文件无法回滚。

| 参数 | 作用 |
| --- | --- |
| `-i DIR` | 选择一个目录。以短横线开头的相对目录名请写成 `./-name`。 |
| `--dry-run` | 可读已有缓存，不写缓存、不询问、不删除。 |
| `--lang en`、`--lang zh` | 英文（默认）或简体中文。 |
| `-h`、`--help`、`--version` | 输出帮助或版本，直接退出。 |

## 缓存和性能

普通扫描会在所选目录中写入 `.vectors.db`，取消清理也可能更新缓存。缓存含文件名、文件状态和图像特征，请勿外发。程序退出后可以删除。旧版或损坏的缓存会自动重建，升级至 FSV2 后首次扫描会重算全部特征。

请仅在可信的本地目录使用。特征并行提取，未变化的文件会复用缓存。每次仍需两两比对，图片量大或相似项很多时，耗时和内存占用会明显增加。

## 构建、测试和安装

Makefile 通过 `brew --prefix webp` 定位 libwebp，也可用 `make WEBP_PREFIX=/path/to/webp` 指定。普通源码构建产物运行时仍需 libwebp。可选测试和安装使用 Python 3 标准库。

```sh
make test
make install-status
make install                        # 默认安装到 ~/Desktop/bin/findsim
make install BINDIR="$HOME/.local/bin"
make clean                          # 移除本地构建产物
```

检查状态和安装时请传入相同的 `BINDIR`。安装器通过 macOS 扩展属性校验版本，跳过同版和更高版本，拒绝覆盖未知文件。安装目录和仓库应在同一卷。开发时可直接运行 `./findsim`。

## 开发路线与参与方式

**1.1.1 目前仅支持 macOS。** [跨平台 TODO 清单](ROADMAP.md) 列出了 Linux、Windows、RAW 支持和性能优化的拟定计划。

第一次参与可以从 **P1** 开始，在 macOS 上补充相似度阈值测试，也可以从全新检出的仓库验证构建说明。在 [路线图 Issue #1](https://github.com/ZhongUncle/findsimCPP/issues/1) 留言，写明任务编号、系统和计划验证的内容即可，欢迎中文或英文交流。

## 许可与署名

© 2026 ZhongUncle。自 v1.1.1 起，findsimCPP 采用 [Apache License 2.0](LICENSE)。再分发衍生作品时，请按许可第 4 条保留 [NOTICE](NOTICE) 中适用的归属声明。[v1.1.0](https://github.com/ZhongUncle/findsimCPP/blob/v1.1.0/LICENSE) 仍适用 MIT 许可。

**推荐署名** · [findsimCPP by ZhongUncle](https://github.com/ZhongUncle/findsimCPP) · [引用信息](CITATION.cff)

项目来源编号为 `urn:uuid:f883d68e-31cb-4a08-a477-2bc4f01b64dc`。所有副本使用同一个编号，可通过 `findsim --version` 在本机查看。编号不含用户或设备信息，不会发起网络请求。

[stb_image.h](stb_image.h) 保留原有 MIT 和公有领域条款。发布包包含 libwebp 解码器及其许可证。
