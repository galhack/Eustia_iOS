# 验证记录与覆盖边界

本文件记录《秽翼的尤斯蒂娅》Apple 移植的验证结果、复现命令与尚未覆盖的部分。
所有截图都来自本仓库代码；仓库与安装包里**没有任何游戏内容**。截图本身包含游戏画面，
只保存在被 git 忽略的 `build/screenshots/` 里，不随仓库发布。

## 环境

- macOS + **Xcode 27.1**（iOS 27.0 SDK；visionOS 目标仅内部构建，未发布）。
- 构建：`tools/apple/verify_all.sh`（生成工程 → Mac Catalyst / iOS Simulator /
  iOS Simulator Debug 构建 → iOS / Mac 发布包；visionOS 仅内部构建）。
- 引擎：OpenBGI + Apple 后端；本作新增 `GEN_1_520`
  （1.529 指令集行 + 1.529 行为门限，`LAYOUT_C` 指针布局，64 MB 堆）。原版
  `BGI.exe` 带 Alpha-ROM 类加壳，无法静态导出指令表（见 [RE-1520.md](RE-1520.md)、
  `engine/PORTING-1520.md`）。
- 游戏数据：汉化补丁 V1.5 + 修正脚本 151007，剧本为 **GBK**；共 65 个封包 /
  4.6 GB，含 8 个 MPEG-1 影片。

## 已验证

### 1. 引擎无头宿主（macOS，与 app 相同的 Apple 后端）

```sh
cd engine/openbgi
make PLATFORM=apple CC=clang VORBIS=stb -j8 bin/openbgi-hosttest
BGI_TEST_TMP=/tmp ./bin/test_games
BGI_TEST_TMP=/tmp ./bin/test_scriptenc
make PLATFORM=apple CC=clang VORBIS=stb -j8 test   # 全部测试通过
bin/openbgi-hosttest GAME_DIR --chinese --save=/tmp/save --seconds=60 \
  --script="wait 20 click 640 330 wait 3 shot /tmp/title.png"
```

| 项目 | 结果 |
|---|---|
| 游戏识别 / 产品名反篡改 / 无 games.json 启动 | 通过（`bgi: engine profile 1.520 selected`） |
| 标题画面（1280×720） | 通过（`build/screenshots/mac-title.png`） |
| 冷开场 → START → 正文 | 通过（`build/screenshots/mac-story.png`、`dialogue.png`） |
| GBK 中文解码、换行、角色名框、立绘、背景 | 通过（`dialogue.png`） |
| 系统设置（分页、预览窗） | 通过（`/tmp/cfgB-2.png`，LAYOUT_B/C 逐字节相同） |
| 存档（SAVE → 槽位 → 确认）与跨进程读档（LOAD） | 通过：`UserData/AiyokunoEustia000.sud` 写入，重开进程后 LOAD 恢复到同一句（`save-menu.png`、`load-resumed.png`） |
| 音频（BW/Ogg Vorbis） | `BGI_SND_DEBUG=1` 显示 BGM 声道加载/循环，无错误 |
| 影片（MPEG-1，`data02840.arc`） | 通过：`--movie=data02840.arc:movie.mpg` 解出 OP 画面（`movie-frame.png`） |
| 2.5 分钟连续点击 | 无 undefined / not implemented / 报错 |
| 退出码 / 窗口尺寸 | 正常；游戏原生 1280×720（`ipl` 的 display mode 6） |

### 2. Mac 应用（Mac Catalyst）

`build/Eustia-mac.app`，通过 `Info.plist` 的 `LSEnvironment` 注入
`EUSTIA_GAME_DIR` / `EUSTIA_AUTOSTART` / `EUSTIA_SCRIPT` 自动化运行：

- 启动器检测游戏目录、自动识别 GBK；
- 引擎以 1.520 profile 启动，标题与冷开场中文文本经 Metal 正常渲染
  （`build/screenshots/mac-title.png`、`mac-story.png`）；
- 存档目录初始化（`~/Library/Application Support/Eustia/save`，`BGI.gdb` 播种）。

### 3. 模拟器（无需签名，完整数据）

| 目标 | 项目 | 结果 |
|---|---|---|
| iPhone 18 Pro Max，iOS 27 | 启动器检测数据 → 引擎 → 标题画面；冷开场中文文本 | 通过（`iphone-sim-title.png`、`iphone-sim-story-device.png`） |
| iPad Pro 13" (M5)，iOS 27 | 同上，1280×720 画面自适应 | 通过（`ipad-sim-title.png`、`ipad-sim-device.png`） |
| visionOS 27（v0.1.0 时未发布） | 原生 visionOS 窗口、标题画面（含版权 WARNING 页） | 仅模拟器自测；v1.0.0 正式版另行提供未签名安装包，仍无真机验证 |

模拟器运行时通过 `SIMCTL_CHILD_EUSTIA_GAME_DIR` 指向 `/tmp` 下的完整数据副本；
应用只读取，不写入游戏目录。

### 4. 数据格式普查（`tools/data/asset_survey.py`）

| 项目 | 结果 |
|---|---|
| PackFile / ARC20 封包 | 65 个全部可读 |
| CompressedBG 图片 | 5163 张，全部 version 1，解码 0 失败 |
| BW 音频 | 38539 个，全部 Ogg Vorbis |
| 影片 | 8 个 MPEG-1（1280×720/30fps + MP2），全部在 `data02840.arc` |
| 编译脚本（BCS） | 205 个 |
| 0xFF 用户指令 | 未使用 |

## 真机状态

### iPhone 16 Pro Max（已真机验证）

- 验证使用的是修复 iPadOS 26 字体回退崩溃之前的 IPA；修复后的 IPA 已在 iPad Pro 上验证，功能相同。
- 用 **Sideloadly**（保存的 Apple ID，免费账号）签名安装 `build/Eustia-ios.ipa`；
  安装后 Bundle ID 被 Sideloadly 追加了一次 Team ID（`org.local.eustia.HM588ACCT5.HM588ACCT5`），
  不影响使用。
- 通过 `devicectl` 把 4.2 GB 游戏数据推送进应用容器 `Documents/Game`（app 只读）。
- 实测结果：
  - 启动、引擎以 1.520 profile 启动、标题画面（`build/screenshots/iphone-real-device.png`）；
  - START → 冷开场 → 正文，中文文本/立绘/背景/文本框菜单正常
    （`iphone-real-dialogue.png`）；
  - 快速存档（Q-SAVE → 是）写入 `AiyokunoEustia152.sud`（557 KB）；
  - 结束进程后重新启动 → Q-LOAD → 是，恢复到存档那一句
    （`iphone-real-loadprompt.png`、`iphone-real-loaded.png`）；
  - 真机全程无 undefined / not implemented / 报错。

### iPad Pro 13"（M5，iPadOS 26.4.2，已真机验证）

- 同一 `build/Eustia-ios.ipa` 用 Sideloadly 侧载，4.2 GB 游戏数据通过 `devicectl`
  推送到 `Documents/Game`；iOS 容器在重装后保留。
- 实测结果：
  - 标题画面（`build/screenshots/ipad-real-title.png`）；
  - 环境设定说明页完整中文（`ipad-real-config.png`）；
  - START → 冷开场 → 正文，中文文本/立绘/背景/底部菜单正常（`ipad-real-dialogue.png`）；
  - Q-SAVE → 是，写入 `AiyokunoEustia152.sud`（`ipad-real-qsave-prompt.png`、`ipad-real-saved.png`）；
  - 结束进程后重新启动 → 推进到更后面 → Q-LOAD → 是，恢复到存档那一句
    （`ipad-real-loadpre.png`、`ipad-real-loadprompt.png`、`ipad-real-loaded.png`）。
- 修复记录：初版在 iPadOS 26.4.2 上于冷开场文本绘制时 SIGSEGV，栈为
  CoreText `CTFontCreateForStringWithLanguage` → `TDescriptor::CreateMatchingDescriptorInternal`
  （`0xc000000000`）。原因是逐字形的 Core Text 回退 API 在该系统版本上崩溃；
  现改为在 `OS_FontOpen` 中显式打开一组回退字体（STHeitiSC/HiraginoSansGB/PingFangSC/
  HiraginoSans/Helvetica），`FindGlyph` 只做 `CTFontGetGlyphsForCharacters` 查表，
  不再调用 `CTFontCreateForString`。修复后 iPad 上正文、存/读档全部通过。

### 其他真机

| 设备 | 状态 |
|---|---|
| Apple Vision Pro（第一代） | 未真机调试；v0.1.0 不包含 visionOS 包。v1.0.0 按发布要求提供未签名 IPA，并明确标注仅模拟器验证。 |

> 真机安装需要玩家自己的 Apple ID 签名，这是 Apple 的限制；本仓库不包含任何证书、
> 描述文件或账号信息。

## 覆盖边界 / 已知限制

1. **引擎版本代理**：原版 `BGI.exe` 加壳，1.520 采用 1.529 指令集行作为代理；
   原版 + 汉化版全部 234,773 条指令所用指令都在该行内，仅 `A0 23`、`main 77`
   两个缺失指令被引用（已实现）。若发现未定义指令，引擎会明确报错。
2. **标题菜单 CONTINUE**：全新进程启动时，即使存档存在，标题也只显示
   START/CONFIGURATION/EXIT；同一进程内保存并回到标题后才会出现
   CONTINUE/DATA LOAD。游戏内 LOAD 不受影响。这是已知行为差异（引擎启动时未刷新
   存档标记），不影响读档本身。
3. **字体**：Windows 汉化通过 Detours 强制 GDI 字体“黑体”；本移植用 CoreText 的
   CJK 回退（PingFang SC / STHeiti SC / Hiragino Sans GB），字形/行宽可能细微不同。
   正文换行使用引擎的 GBK 感知禁则处理。Core Text 的逐字形回退 API 在 iPadOS 26
   上会崩溃，已改为显式回退字体表（见上）；Apple 各平台共用该实现。
4. **错误提示框中的日文**：极少数由 `sysprg` 程序弹出的原始日文提示（例如缺文件
   错误）在 GBK 模式下可能显示为乱码；正常剧情文本不受影响。
5. **影片**：8 个 MPEG-1 影片已验证解码与首帧画面；未逐部完整播放到片尾。
6. **Mac**：Mac Catalyst 构建，未公证；首次打开需右键 › 打开。
7. **侧载**：免费 Apple ID 签名 7 天有效；更新时用同一 Bundle ID 覆盖安装以保留数据。
8. **原版日文**：启动器按脚本编码自动区分 GBK / Shift-JIS；原版与汉化版存档不通用。

## 后续开发验证（2026-12-24）

这一节只记录 v0.1.0 之后的启动器改进，不改变上面的发布包哈希与真机记录。

- 在带真实快速存档（`AiyokunoEustia152.sud`）的隔离目录中，无头引擎全新进程的标题
  仍只显示 START / CONFIGURATION / EXIT；与无存档截图逐字节相同，问题未在本轮修复。
- 新增 `tools/apple/test_save_store.sh`，独立回归启动器存档扫描（首次启动、空目录、
  混合文件名、目录伪装、日期排序、字节统计、Int 溢出、追加新存档后刷新）：通过。
- 重新生成 Xcode 工程后，`xcodebuild` Mac Catalyst **Debug** 构建成功，包含新的
  启动器存档概览与 `SaveStore`。本轮未重新构建 iPhone / iPad IPA、visionOS 包或
  Release 压缩包，也未在真机复测；完整状态与后续优先级见 [STATUS.md](STATUS.md)。

## Apple 宿主长程结局验证（2026-12-24）

- 使用真实 Apple 后端与完整汉化数据自动完成 6 条结局路径，到达全部 5 个结局脚本
  （`aiy10290`、`aiy20250`、`aiy30310` 经两个不同前置分支、`aiy40450`、`aiy50320`），
  共命中 66 次剧情菜单，日志未发现未实现指令、非法指针、内存不足、崩溃或错误框。
- Fione 在到达结局后继续 50+ 分钟附加内容后人工保留证据终止；其余五条在观察到结局
  后宽限 120 秒由运行器终止。**六条均为外部终止，不是自然退出**；未加载的附加/分支
  场景和真机覆盖边界见 [PLAYTHROUGH.md](PLAYTHROUGH.md)。
- 同一轮完整 Apple 后端测试 12/12 输出 `ok`，启动器 `SaveStoreTests` 再次通过。

## v1.0.0 正式版打包验证（2026-12-24）

- 版本更新为 `MARKETING_VERSION=1.0.0`、`CURRENT_PROJECT_VERSION=2`，Xcode 27.3。
  `tools/apple/verify_all.sh` 干净构建通过：Mac Catalyst Debug、iOS Simulator Debug、
  visionOS Simulator Debug，以及 iOS/visionOS/Mac Release 全部 `BUILD SUCCEEDED`。
- `Eustia-ios.ipa`（1,015,504 字节）与 `Eustia-visionos.ipa`（4,318,747 字节）均为
  arm64、未签名、无 `_CodeSignature` / `embedded.mobileprovision`；iPhone 与 iPad
  共用前者。Mac `Eustia-mac.zip`（1,552,390 字节）内的 `Eustia-mac.app` 与
  `Eustia-mac.dmg`（2,044,899 字节）内的 `Eustia.app` 为 x86_64 + arm64 通用二进制，
  ad-hoc 签名验证有效。DMG 已挂载核对含应用与 `Applications` 快捷方式，`hdiutil verify`
  校验通过。
- 三套应用读取的 `Info.plist` 均为版本 `1.0.0`（构建 2），平台分别为 `iphoneos`
  （最低 17.0）、`xros`（最低 1.0）、`macosx`。三个 ZIP 容器测试正常，包内仅应用本体；
  未发现 `.arc/.exe/.gdb/.hvl/.ttf/.sud/.mpg/.ogg` 等游戏内容或存档文件。
- SHA-256 与下载说明见 [RELEASE_NOTES.md](RELEASE_NOTES.md)。本次仍**未**在 iPhone、
  iPad 或 Vision Pro 真机上复测该构建；Vision Pro 包仅模拟器验证且未签名。
