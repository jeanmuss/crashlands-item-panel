# 构建与第三方素材 / Build and third-party assets

在 Windows x64 上使用 Tiny C Compiler 构建，命令在仓库根目录运行。发行 DLL 的 SHA-256 位于 dist/SHA256SUMS。自行构建后如需使用准备脚本，请将脚本中的 MOD 哈希同步为新产物的哈希。

Build with Windows x64 Tiny C Compiler from the repository root. Verify the shipped DLL with dist/SHA256SUMS. Update the mod hash in Prepare.ps1 if installing a locally rebuilt DLL.

    tcc -shared -o dist/ZZCrashlandsProbe.dll src/probe.c -lkernel32 -luser32

图标为可选项。用 UndertaleModTool 打开 work/runtime/data.win，运行 src/export-icons.csx，从本机游戏数据导出 PNG 至 work/sprites。缺少图标时仍可通过物品名称查找和领取。

Icons are optional. Open work/runtime/data.win in UndertaleModTool and run src/export-icons.csx to extract your local sprites into work/sprites. The panel remains usable by item name without icons.

Crashlands、Aurie 和 YYToolkit 由其各自权利人提供，游戏文件、素材、存档和第三方二进制由玩家本机准备。第三方组件遵循各自上游条款，本仓库未额外授予授权。

Crashlands, Aurie, and YYToolkit are supplied by their respective owners. Game files, assets, saves, and third-party binaries are prepared locally. Third-party terms apply. This repository does not grant additional rights.
