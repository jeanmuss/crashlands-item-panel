# Crashlands 取物面板

适用于 Windows x64 的《Crashlands》Steam 版（App ID 391730，Build 20483884）。面板按三个世界展示材料、渔获和当前任务道具，并提供随机图纸、移速切换和扩大地图揭示范围的功能。

## 安装与启动

1. 在 Steam 安装游戏。将 [Aurie 2.0.2](https://github.com/AurieFramework/Aurie/releases/tag/v2.0.2) 的 x64 AurieCore.dll、AuriePatcher.exe 和 [YYToolkit 5.0.0c](https://github.com/AurieFramework/YYToolkit/releases/tag/v5.0.0c) 的 x64 YYToolkit.dll 放入仓库根目录的 dependencies 文件夹。
2. 关闭游戏，在仓库根目录运行下方命令。把路径替换为自己的 Steam 游戏目录。准备脚本会校验版本，在 work/runtime 创建游戏副本，并在该副本安装加载器和 MOD。
3. 保持 Steam 运行，双击 Launch.cmd，载入存档后用 F8 或托盘菜单打开面板，再点击刷新。F8 在原游戏已绑定该键或无法确认键位时停用，托盘入口仍可使用。

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Prepare.ps1 -GameDirectory "D:\SteamLibrary\steamapps\common\Crashlands"
```

普通材料左键领 1 件，右键领 10 件。神兵鱼任务所需的摇摆鱼、紫剑鱼和爆鲸鱼按各自世界显示，每次左键领取一条，需要一个装备空位。任务限定道具以「! 」标记。领取会跳过对应的采集、钓鱼或加工步骤，可能满足任务持有条件。随机图纸沿用游戏的科技及剧情限制，需拾取场景中的图纸。

游戏副本使用本机 Crashlands 存档，启动器会把存档备份到 backups。移速、地图揭示和领取产生的游戏进度可能随游戏正常保存。通过 Steam 启动原版即可停用 MOD。可选图标和源码构建方法见 [构建说明](docs/BUILD.md)。

## English

Crashlands Item Panel supports the Windows x64 Steam release of Crashlands (App ID 391730, build 20483884). Browse materials, fishing catches, and active quest items by world. The panel also offers random recipe pickups, movement speed presets, and expanded map exploration.

### Install and run

1. Install Crashlands through Steam. Put the x64 AurieCore.dll and AuriePatcher.exe from [Aurie 2.0.2](https://github.com/AurieFramework/Aurie/releases/tag/v2.0.2), and x64 YYToolkit.dll from [YYToolkit 5.0.0c](https://github.com/AurieFramework/YYToolkit/releases/tag/v5.0.0c), in a dependencies folder at the repository root.
2. Close the game. Run the PowerShell command above with your Steam installation path. The script verifies file hashes, copies the game to work/runtime, and installs the loader and mod in that copy.
3. Keep Steam running, double-click Launch.cmd, load a save, open the panel with F8 or its tray menu, and click Refresh. Use the tray menu if F8 is already bound or cannot be verified.

Left-click for one standard item or right-click for ten. The Wobblygong, Jackagong, and Bonkagong are single-item claims that each require one equipment slot. Quest-only items have a “! ” prefix. Claims skip gathering, fishing, or processing and can satisfy quest possession requirements. Random recipes retain native progression gates and must be picked up in-game.

The copy uses local Crashlands saves. Launch creates a backup in backups. Progress gained through the mod may persist when the game saves. Start the original game through Steam to play without the mod. See [build and icon setup](docs/BUILD.md).
