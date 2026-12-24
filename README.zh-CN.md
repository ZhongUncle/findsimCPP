# findsimCPP

[English](README.md) · [实现和缓存格式](ARCHITECTURE.md) · [MIT](LICENSE)

`findsim` 是 macOS 上的相似图片查重工具。它能跨格式比对同一目录里的 JPEG、PNG、WebP 和 Sony ARW，文件名可以不同。扫描在本机完成，可离线使用。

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

Makefile 通过 `brew --prefix webp` 定位 libwebp，也可用 `make WEBP_PREFIX=/path/to/webp` 指定。运行时仍需 libwebp。可选测试和安装使用 Python 3 标准库。

```sh
make test
make install-status
make install                        # 默认安装到 ~/Desktop/bin/findsim
make install BINDIR="$HOME/.local/bin"
make clean                          # 移除本地构建产物
```

检查状态和安装时请传入相同的 `BINDIR`。安装器通过 macOS 扩展属性校验版本，跳过同版和更高版本，拒绝覆盖未知文件。安装目录和仓库应在同一卷。开发时可直接运行 `./findsim`。

## 开发路线与参与方式

**1.1.0 目前仅支持 macOS。** [跨平台 TODO 清单](ROADMAP.md) 列出了 Linux、Windows、RAW 支持和性能优化的拟定计划。

第一次参与可以从 **P1** 开始，在 macOS 上补充相似度阈值测试，也可以从全新检出的仓库验证构建说明。在 [路线图 Issue #1](https://github.com/ZhongUncle/findsimCPP/issues/1) 留言，写明任务编号、系统和计划验证的内容即可，欢迎中文或英文交流。

## 许可

[MIT](LICENSE) © 2026 ZhongUncle。随源码提供的 [stb_image.h](stb_image.h) 自带 MIT 和公有领域条款。libwebp 单独安装，沿用其自身许可证。
