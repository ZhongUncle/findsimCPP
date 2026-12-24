# Architecture

`findsim` is a macOS C++17 command-line program. The runtime has no network calls. The four components below live in [main.cpp](main.cpp).

## Scan and compare

1. **main** parses options, scans one directory and uses `lstat` to select regular files. It discards stale cache entries and schedules new or changed files. A hardware-sized pool takes jobs using an atomic index. Workers enqueue results under a mutex. The main thread checks the file state again before accepting a result.
2. **ImageProcessor** decodes JPEG and PNG with stb_image, WebP with libwebp, and Sony ARW with ImageIO. If a standard decoder fails, ImageIO can try the first frame. The ImageIO path applies orientation, renders into sRGB and rejects an all-black result. The image is reduced through 384, 128, 64 and 16 pixel square grids. The final descriptor has 768 normalized RGB floats. A failed decode is reported and skipped.
3. **DatabaseManager** owns all cache I/O on the main thread. It keeps ordered maps for descriptors and file metadata. Normal scans save after every 100 successful computations and at the end of a changed scan. Each save writes a complete sibling file with a unique name, checks for write and close failures and renames it over the cache. A failed scan checkpoint prevents cleanup. Preview mode skips every save.
4. **DuplicateEngine** precomputes squared vector norms with Accelerate vDSP. Workers partition the first index of each pair and compute normalized dot products. The minimum cosine similarity is 0.9995 for two ARWs and 0.999 for all other pairs. A union-find structure merges matching pairs into connected components. A group may include pairs below the direct threshold.

For n images, comparison requires n(n−1)/2 dot products even on a warm cache. Each feature vector uses 3 KiB. The match list takes quadratic space in the worst case. Decoders also allocate full-resolution buffers.

## Cleanup

The CLI sorts each group by descending file size and then ascending filename bytes. It keeps the first member. Only an exact lowercase `y` or `yes` confirms the whole list. The program verifies file metadata and recomputes every group member's feature before the first deletion. Immediately before each removal it checks the retained and selected files again. Each successful removal also drops the cache entry.

Detection is approximate. Review originals before confirming. Use trusted directories and avoid concurrent changes. Checking a path and deleting it are separate operations. A failure stops cleanup and the tool tries to save the remaining entries. Files already removed cannot be rolled back. A subsequent scan reconciles any stale entries.

## Cache format

`.vectors.db` uses little-endian fields with no padding. Entries are sorted by filename. FSV2 replaces the legacy count-first layout, including its optional RAW1 trailer. The initial zero lets older readers see an empty cache. Old data lacks file identities, so the new reader recomputes it once. The retired `clean_db.py` only prints migration guidance.

| Field in order | Encoding |
| --- | --- |
| Compatibility word | u32 zero |
| Format | Four ASCII bytes `FSV2` |
| Entry count | u32 |
| Entries | The following record repeated count times |
| Integrity check | u64 FNV-1a over all preceding bytes |

| Record field | Encoding |
| --- | --- |
| Filename length | u16 byte count |
| Filename | Raw basename bytes without a terminator |
| File state | Seven u64 values in order, device, inode, byte size, mtime seconds, mtime nanoseconds, ctime seconds, ctime nanoseconds |
| Feature | 768 IEEE 754 float32 values in RGB order |

FNV-1a uses offset basis 14695981039346656037 and prime 1099511628211. It detects accidental corruption and provides no authentication. A malformed entry, short read at EOF, invalid checksum or extra data causes a rebuild. An I/O error or non-regular cache path stops the scan. Changes to record layout or feature semantics require a new format identifier.

## Build and release

- `Makefile` discovers libwebp through Homebrew, links the macOS frameworks and embeds `VERSION`. Build scratch files go under `tmp/`.
- `make test` runs [offline regression tests](tests/test_cli.py) in isolated directories with generated PNG files. [macOS CI](.github/workflows/build.yml) also verifies installation.
- `release.py` implements `make install-status`, `make install` and `make bump`. The installer verifies the `local.src.release` extended attribute containing the tool name, version and SHA-256 digest. One known untagged 1.0.0 build is recognized by digest. The installer stages the new executable in `tmp/`, rechecks the installed version and uses a same-volume replacement.
- `BINDIR` overrides the default `~/Desktop/bin`. Setting a custom `INSTALL_DIR` other than `/Applications` selects its `bin/` subdirectory when `BINDIR` is unset.
- `make bump` updates the patch component of `VERSION`. Use `PART=minor` or `PART=major` for larger changes. Bumping neither installs nor publishes the program.

## macOS release archives

Run `python3 -B .github/scripts/package_macos.py` on a Mac with the build prerequisites. This produces a native archive in `dist/`. The script builds in `tmp/` with the Homebrew `libwebpdecoder.a` archive, checks architecture and system library paths, signs ad hoc, includes LICENSE, NOTICE, CITATION.cff and third-party license notices, and runs the CLI tests against the extracted executable. Normal Makefile builds still use dynamic libwebp.

The [workflow](.github/workflows/build.yml) runs on Apple Silicon and Intel for main, pull requests and version tags. Each job uploads its tested ZIP as a temporary artifact. To publish from a verified public checkout, push a tag matching `v$(cat VERSION)`. Only matching tags that pass both jobs reach the release job. It checks both ZIPs, writes `SHA256SUMS.txt` and publishes all three files to GitHub Releases. No Developer ID certificate or Apple notarization is included.

## Attribution

The first line of `--version` is the program name and version. Later lines identify ZhongUncle, the source repository, the project-wide source ID and Apache-2.0. All copies share this ID. No machine or user data is encoded or transmitted. The source ID in `NOTICE` and `CITATION.cff` remains stable across releases.

## Benchmark

A local measurement of the v1.1.0 CLI on an Apple M5 (10 CPU cores, 16 GB RAM). The v1.1.1 changes affect attribution and packaging, leaving the scan algorithm unchanged. These numbers describe one collection and machine.

- **Inputs** — 2,692 files (2,655 JPEG, 32 WebP, 5 PNG), 4,033,057,586 bytes. All decoded successfully. Each preview evaluated 3,622,086 pairs. No photos, paths or filenames are included here.
- **Builds** — Both used the same Makefile, Clang C++17, `-O3` and dynamic libwebp. A temporary source copy replaced both calls to `std::thread::hardware_concurrency()` with `1u` for the one-worker baseline. The default build used up to ten workers for extraction and ten for comparison, in separate phases.
- **Method** — Measure wall time from process launch to exit with output captured. Run `findsim -i DIR --dry-run` on a copy without `.vectors.db`, in order parallel, single, single, parallel, parallel, single. The OS file cache was not flushed. Populate the feature cache once with cleanup declined, then repeat the default preview three times. Verify group membership and keep lists across all runs, ignoring group numbering.

| Preview mode | Run 1 (s) | Run 2 (s) | Run 3 (s) | Median (s) |
| --- | ---: | ---: | ---: | ---: |
| One worker, no feature cache | 78.8464 | 77.2607 | 101.0493 | 78.8464 |
| Default, no feature cache | 13.1866 | 13.4242 | 13.9614 | 13.4242 |
| Default, cached features | 0.1208 | 0.1222 | 0.1210 | 0.1210 |

The **5.87×** speedup compares uncached medians. The parallel median corresponds to about **201 images/s**. The separate cache-populating scan took 28.81 s including writes. Preview timings exclude cache writes, deletion and interactive review.
