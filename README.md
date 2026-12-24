# findsimCPP

[简体中文](README.zh-CN.md) · [How it works](ARCHITECTURE.md) · [MIT](LICENSE)

`findsim` finds visually similar images in one folder on macOS. It compares JPEG, PNG, WebP and Sony ARW files across formats, even when their names differ. Scanning runs locally and works offline.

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

The Makefile locates libwebp with `brew --prefix webp`. Override it with `make WEBP_PREFIX=/path/to/webp` if needed. The executable requires libwebp at runtime. Optional tests and installation use Python 3 with the standard library.

```sh
make test
make install-status
make install                        # ~/Desktop/bin/findsim
make install BINDIR="$HOME/.local/bin"
make clean                          # remove the local build
```

Use the same `BINDIR` for status checks and installation. The installer uses macOS extended attributes to verify the installed version. It skips equal or newer versions and refuses unknown files. Install on the same volume as the checkout. For development, run `./findsim` directly.

## Roadmap and contributions

**1.1.0 supports macOS only.** [See the cross-platform TODO list](ROADMAP.md) for proposed Linux and Windows milestones, RAW support and performance work.

You can help before either port is ready. Start with **P1** to test similarity thresholds on macOS, or review the build instructions on a fresh checkout. [Comment on Roadmap Issue #1](https://github.com/ZhongUncle/findsimCPP/issues/1) with the task ID, platform and what you plan to test. English and Chinese are both welcome.

## License

[MIT](LICENSE) © 2026 ZhongUncle. The bundled [stb_image.h](stb_image.h) includes its own MIT and public domain terms. libwebp is installed separately and retains its own license.
