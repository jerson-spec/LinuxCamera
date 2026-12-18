# 参与贡献

LinuxCamera 是一个以学习嵌入式 Linux 为主的项目。欢迎通过 Issue 报告问题、提出建议，也欢迎提交 Pull Request。

## 交流前

1. 先读 [README.md](README.md) 的「已知限制」和 [docs/handoff.md](docs/handoff.md)；
2. 涉及构建、烧写、网络或调试时，再看 [docs/buildroot.md](docs/buildroot.md) 和 [docs/board.md](docs/board.md)；
3. 搜索是否已有相同 Issue。

## 报告问题

- 使用 Bug 报告模板；
- 说明开发板、镜像版本或 sha256、摄像头分辨率、复现步骤；
- 附上相关日志或截图，并删去不想公开的密码、内网地址等敏感信息；
- 安全漏洞不要公开发 Issue，按 [SECURITY.md](SECURITY.md) 私密报告。

## 提交 Pull Request

- 一个 PR 尽量只做一件事；
- 沿用现有代码风格和文档风格；改行为时同步更新相关文档；
- 不要提交镜像、rootfs、zImage、dtb、`.ko`、编译产物、视频等二进制文件（`.gitignore` 里有规则）；
- `docs/debug-log.md` 是维护者自己的学习记录，除非明确由维护者要求，否则不要修改；
- 提交的代码默认按项目 [LICENSE.txt](LICENSE.txt) 的 MIT License 发布。

## 本地检查

交叉编译见 [README.md](README.md)。主机上可以运行：

```bash
cmake -S . -B build-test
cmake --build build-test --target watchdog_test -j"$(nproc)"
./build-test/watchdog_test
```

涉及相机、显示、触摸、按键、驱动、Buildroot 镜像或看门狗行为的改动，请在 PR 中写明上板验证过程（开发板、镜像 sha256、实际结果）；只改文档时可以说明已做的链接和格式检查。

## 提交信息

建议沿用仓库现有风格，例如：

```text
fix: ...
docs: ...
watchdog: ...
```

提交信息和 PR 描述写清“改了什么、为什么、怎么验证”。
