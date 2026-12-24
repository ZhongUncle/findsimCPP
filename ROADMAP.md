# Roadmap · 跨平台开发计划

**Current release: 1.1.0 for macOS.** Linux and Windows support is planned. The milestones below are proposals, not release dates. English and Chinese comments are welcome.

**想参与？** 在下方留言写明任务编号、系统和计划做的部分即可。也欢迎只做测试、补文档或反馈复现步骤。当前 1.1.0 仅支持 macOS，以下是拟定路线。

## How to contribute / 参与方式

[Find the roadmap discussion on GitHub](https://github.com/ZhongUncle/findsimCPP/issues?q=is%3Aissue+in%3Atitle+Roadmap) or [open an issue](https://github.com/ZhongUncle/findsimCPP/issues/new) with the task ID if no thread exists. 请先查找对应讨论，尚无讨论时可按任务编号新建 Issue。

Check the latest comments for work in progress, then leave a comment like **“I can take P1 on macOS with Clang. I’ll add boundary tests.”** Link your PR here with the task ID and test results. Keep one PR focused on one task. If you stop working on it, please leave a short handoff.

**Good first task: P1.** Use generated fixtures under `tmp/`. Please keep photos, filenames, personal paths and `.vectors.db` out of reports. Run cleanup tests on disposable copies only.

## 1.2 · Portability foundations / 可移植基础

- [ ] **P1 — Comparison tests / 相似度边界测试.** Cover zero vectors, equal vectors and cases just above and below 0.999 and 0.9995. Check group membership, including a three-image chain.
- [ ] **P2 — Portable math / 通用计算.** Add a C++17 cosine implementation alongside Accelerate. Run P1 against both on macOS and document any rounding differences.
- [ ] **P3 — Build / 构建.** Add a CMake build alongside the existing Makefile. Verify both builds report the same version and pass the CLI tests on macOS.

## 1.3 · Linux

- [ ] **L1 — File and cache safety / 文件与缓存安全.** Handle Linux timestamps, replacement under the same filename, symlinks and failed cache writes. Verify that the previous cache survives a failed save.
- [ ] **L2 — Linux CLI and CI / 命令行与持续集成.** Build on Ubuntu with GCC and Clang. Test JPEG, PNG, WebP, dry runs and confirmation. Report unsupported RAW files clearly and document setup.

## 1.4 · Windows

- [ ] **W1 — Paths and identity / 路径与文件标识.** Handle Unicode, spaces, file IDs and reparse points. Confirm that replacing a file during review cancels cleanup.
- [ ] **W2 — Windows CLI and CI / 命令行与持续集成.** Verify safe cache replacement, cancellation and locked-file errors. Build and test with MSVC and publish setup steps.

## 1.5 · RAW support / RAW 支持

- [ ] **R1 — Evaluate LibRaw / 评估 LibRaw.** Check licensing, orientation and ARW results against ImageIO. Recompute cached features when decoder output changes. Document only tested camera and format combinations.

## 2.0 · Large collections / 大规模图库

- [ ] **S1 — Benchmark first / 性能基线.** Add reproducible synthetic workloads for cold and warm scans. Measure peak memory, runtime and grouping accuracy against exhaustive comparison before proposing indexing or optional GPU acceleration.

## Tracking / 进度维护

When a task passes verification, link its PR beside the task ID and check it off in this file. Keep preview mode read-only, preserve explicit confirmation and keep scanning offline on every platform.
