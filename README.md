# findsimCPP

[![macOS CI](https://github.com/ZhongUncle/findsimCPP/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/ZhongUncle/findsimCPP/actions/workflows/build.yml)
[![Release](https://img.shields.io/github/v/release/ZhongUncle/findsimCPP)](https://github.com/ZhongUncle/findsimCPP/releases/latest)
[![License: Apache-2.0](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)
[![Downloads](https://img.shields.io/github/downloads/ZhongUncle/findsimCPP/total)](https://github.com/ZhongUncle/findsimCPP/releases)

[简体中文](README.zh-CN.md) · [How it works](ARCHITECTURE.md) · [Apache-2.0](LICENSE) · [AI agent install](#install-with-an-ai-agent) · [MCP](#use-an-existing-mcp-tool)

`findsim` finds visually similar images in one folder on macOS. It compares JPEG, PNG, WebP and Sony ARW files across formats, even when their names differ. Scanning runs locally and works offline.

> **2,692 images · 4.03 GB · 13.42 s on Apple M5**
>
> **5.87× faster** than one worker (78.85 s) without a feature cache. With a populated cache, the same preview took **0.121 s**. All runs produced identical groups and keep lists. [Benchmark details](ARCHITECTURE.md#benchmark)

## Install with an AI agent

Paste this into a coding agent that can run local commands on your Mac. It installs to `~/.local/bin` and uses generated test images only.

```text
Install findsimCPP on this Mac. Check for Git, Xcode Command Line Tools,
Homebrew and Python 3 first. If any are missing, tell me what I need.
Use an existing checkout of https://github.com/ZhongUncle/findsimCPP.git
or clone it into a new directory under my home folder.
From the repository root, inspect the build and install scripts.
If libwebp is missing, run brew install webp. Run make test.
Only if the tests pass, run these commands in order:
  make install-status BINDIR="$HOME/.local/bin"
  make install BINDIR="$HOME/.local/bin"
  "$HOME/.local/bin/findsim" --version
Stop on errors. Report the version and how to run the installed binary.
Do not use sudo, change my shell configuration or scan my photos.
```

## Download a prebuilt binary

Choose a ZIP from [Releases](https://github.com/ZhongUncle/findsimCPP/releases) for your Mac. Both packages include the WebP decoder. No Homebrew installation is needed to run them.

| Mac | ZIP suffix |
| --- | --- |
| Apple Silicon (M series) | `-macos-arm64.zip` |
| Intel | `-macos-x86_64.zip` |

Download `SHA256SUMS.txt` from the same release. Run the following in the download folder, replacing the example filename with yours. Compare the hash with the matching line before extracting.

```sh
shasum -a 256 findsim-1.1.1-macos-arm64.zip
```

Extract the ZIP into a new folder. From there, run `./findsim --version`, then `./findsim -i "$HOME/Pictures" --dry-run`. The binaries use ad hoc signatures and have no Apple notarization. If macOS blocks the download, you can build from source below.

## Try it without changing any files

With Xcode Command Line Tools and Homebrew installed, run these commands from the repository root. Replace the example folder with your own.

```sh
brew install webp
make
./findsim -i "$HOME/Pictures" --dry-run
```

Example preview for two similar photos:

```text
Dry run. No files will be changed.
Features computed: 2

Similar groups: 1
[1] Keep: "sunset.arw" | Delete: "sunset.jpg"
```

**Deletion is permanent and bypasses the Trash.** Back up originals and inspect every group before running without `--dry-run`. The program lists filenames only. Open the images separately to check them.

## Use an existing MCP tool

findsim 1.1.1 is a CLI. It does **not** implement a Model Context Protocol (MCP) server. If your agent already has a local MCP tool that runs commands, use that tool to launch findsim. An agent with direct terminal access can run the same command without MCP.

For a local shell tool, replace the example directory with one you approve:

```sh
"$HOME/.local/bin/findsim" -i "/path/to/approved folder" --dry-run
```

For a tool with separate executable and argument fields, use the following values. Replace both paths with absolute paths. Keep the entire folder name in one argument.

| Field | Example value |
| --- | --- |
| Executable | `/Users/example/.local/bin/findsim` |
| Arguments | `["-i", "/path/to/approved folder", "--dry-run"]` |

Keep `--dry-run` fixed. It skips cache writes, prompts and deletion. **Output can include filenames.** For personal photos, keep the agent, tool and logs local. If output could reach a cloud service, run the preview yourself in Terminal. Review and confirm any cleanup manually.

## Review and clean up

```sh
./findsim -i "$HOME/Pictures"
./findsim -i "$HOME/Pictures" --lang zh --dry-run
./findsim --help
./findsim --version
```

- The default folder is the current directory. Subfolders and symbolic links are skipped. Extensions are case-insensitive (`.jpg`, `.jpeg`, `.png`, `.webp`, `.arw`). ARW support depends on the camera formats supported by macOS ImageIO.
- The largest file in bytes is kept. Ties go to the first filename in byte order. **RAW files can be deleted.** Size does not guarantee image quality.
- Matching is approximate. If A matches B and B matches C, all three belong to one group even if A and C differ. Bursts and nearly uniform images can produce false positives.
- Only lowercase `y` or `yes` confirms **all groups at once**. Anything else cancels. The tool rechecks the files before deleting them. Avoid editing the folder during a scan. A failure can stop cleanup after some deletions have already occurred.

| Option | Effect |
| --- | --- |
| `-i DIR` | Scan one directory. Use `./-name` for a relative name starting with a dash. |
| `--dry-run` | Read any existing cache, report candidates and exit without writing a cache or prompting. |
| `--lang en`, `--lang zh` | English (default) or Simplified Chinese. |
| `-h`, `--help`, `--version` | Print help or version and exit before scanning. |

## Cache and performance

Normal scans write `.vectors.db` in the selected folder, even if you decline cleanup. It contains filenames, file metadata and image features. Treat it as private. You can remove it while findsim is closed. Old or damaged caches are rebuilt automatically. The first run after upgrading to FSV2 recomputes all features.

Use trusted local folders. Feature extraction runs in parallel and unchanged files reuse their features. Each run still compares all pairs. Very large collections, especially ones with many matches, can need substantial time and memory.

## Build, test and install

The Makefile locates libwebp with `brew --prefix webp`. Override it with `make WEBP_PREFIX=/path/to/webp` if needed. A normal source build requires libwebp at runtime. Optional tests and installation use Python 3 with the standard library.

```sh
make test
make install-status
make install                        # ~/Desktop/bin/findsim
make install BINDIR="$HOME/.local/bin"
make clean                          # remove the local build
```

Use the same `BINDIR` for status checks and installation. The installer uses macOS extended attributes to verify the installed version. It skips equal or newer versions and refuses unknown files. Install on the same volume as the checkout. For development, run `./findsim` directly.

## Roadmap and contributions

**1.1.1 supports macOS only.** [See the cross-platform TODO list](ROADMAP.md) for proposed Linux and Windows milestones, RAW support and performance work.

You can help before either port is ready. Start with **P1** to test similarity thresholds on macOS, or review the build instructions on a fresh checkout. [Comment on Roadmap Issue #1](https://github.com/ZhongUncle/findsimCPP/issues/1) with the task ID, platform and what you plan to test. English and Chinese are both welcome.

## License and attribution

© 2026 ZhongUncle. Starting with v1.1.1, findsimCPP is distributed under the [Apache License 2.0](LICENSE). When redistributing derivative works, retain the applicable attribution notices from [NOTICE](NOTICE) as described in section 4. [v1.1.0](https://github.com/ZhongUncle/findsimCPP/blob/v1.1.0/LICENSE) remains available under MIT.

**Suggested credit** · [findsimCPP by ZhongUncle](https://github.com/ZhongUncle/findsimCPP) · [Citation metadata](CITATION.cff)

Source ID `urn:uuid:f883d68e-31cb-4a08-a477-2bc4f01b64dc` is shared by every copy. Run `findsim --version` to see it locally. It contains no user or device information and sends no network requests.

[stb_image.h](stb_image.h) retains its MIT and public domain terms. Release ZIPs include the libwebp decoder and its own license.
