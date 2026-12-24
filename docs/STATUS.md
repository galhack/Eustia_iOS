# 项目完成情况与后续路线（2026-12-24）

本文记录从 v0.1.0 复核到 v1.0.0 正式版的持续完善。当前正式版安装包、SHA-256 与安装
说明以 [RELEASE_NOTES.md](RELEASE_NOTES.md) 为准；下文的完成度矩阵综合了代码、
历史真机记录、macOS Apple 宿主自动通关与最终打包验证。

## 结论

**核心移植与日常游玩链路已达到可发布水平，项目不再是原型。** iPhone / iPad / macOS
已有构建与实机记录，汉化文本、存档、音频和基本影片解码都有实现与验证。

**离“全部完成”还有三类工作：**

1. 2026-12-24 的 macOS Apple 宿主长程验证已实际到达全部 5 个结局脚本、6 条结局路径，
   累计约 115 分钟、66 次真实选择、未发现引擎错误；但均在抵达结局后由外部终止，
   未自然退出，也未覆盖全部附加/支线场景与每一项选择的反向分支。证据、口径和缺失项
   见 [PLAYTHROUGH.md](PLAYTHROUGH.md)。
2. visionOS 仅在模拟器自测，真机（Vision Pro 第一代）未调试；v1.0.0 按正式发布要求
   提供未签名安装包，但仍不能把它视为已通过真机验收。
3. 体验与兼容性仍有缺口：全新启动的标题不显示 CONTINUE / DATA LOAD、部分旧式对话框
   未实现、8 个影片未逐部完整播放到片尾、日文错误框可能乱码。

## 完成度矩阵

| 模块 | 状态 | 已有依据 | 主要缺口 / 风险 |
|---|---|---|---|
| BGI 1.520 引擎适配 | 已完成并验证 | `GEN_1_520`、`LAYOUT_C`、GBK 检测与排版、Apple 无头宿主；[PORTING-1520.md](../engine/PORTING-1520.md) | 指令表用 1.529 行代理原版加壳的 1.520；20 个未引用操作码没有处理器，正常流程不触发 |
| Apple 图形 / 文本 / 音频后端 | 已完成并验证 | Metal、CoreText、AudioToolbox、stb_vorbis；真机中文正文截图与日志记录，[VALIDATION.md](VALIDATION.md) | 字体字宽与 Windows 有细微差别；未覆盖所有极端文本 |
| 存读档与设置持久化 | 基本完成 | 手动 SAVE/LOAD、快速 Q-SAVE/Q-LOAD 跨进程恢复；存档与游戏目录隔离 | 全新进程标题不展示继续入口；存档扫描与 UI 提示是本轮补充的缓解措施 |
| 影片 | 已实现，未穷尽验证 | 8 个 MPEG-1 均可解码，OP 画面通过 | 未逐部完整播放到片尾，播放尾段、长时间同步未证明 |
| iPhone / iPad 应用 | 已发布并含新启动器 | 通用 IPA；历史真机记录见 VALIDATION | v1.0.0 重新打包后未在真机回归新增存档卡片；免费签名限制不变 |
| Mac Catalyst 应用 | 已发布并含新启动器 | 标题、中文、存读档与长程宿主验证；v1.0.0 提供 DMG 与 ZIP | ad-hoc 签名、未公证；长程自动验证为无头 Apple 后端 |
| visionOS | 已提供正式版未签名包 | `Eustia-visionos.ipa` 构建并到标题画面 | 未上 Vision Pro 真机；无签名/描述文件无法直接安装 |
| 安装与发布资料 | 完整 | README、Release notes、第三方声明、GPL-2.0 | 本次改进未更新已发布包的哈希；发新版时再统一打标签/发布 |
| 自动化测试 | 覆盖核心但不完整 | Apple 引擎测试 12/12、启动器 `SaveStoreTests`、6 条结局路径/66 次菜单的自动通关 | 无真机自动化回归；未穷尽全部选择/附加场景；无 GitHub Actions 持续集成 |

## 已知问题复盘

### 全新启动标题不显示 CONTINUE / DATA LOAD

- **可复现事实**：在隔离的临时存档目录先完成一次快速存档，再启动全新无头进程，标题仍
  只显示 START / CONFIGURATION / EXIT；截图与没有存档的全新启动逐字节相同。
- **可确认的边界**：同一进程内保存并回到标题后能出现额外入口，游戏内 LOAD 不受影响。
- **本轮排查**：用文件访问与 VM 指令跟踪确认，全新启动时标题与存档 UI 并未对普通
  存档槽发起 `file_exists`；`gmem[378]` 由 `ipl._bp` 在启动时写成 1，是正常初始化，
  不能直接当成“存档存在”标志硬编码。标题菜单还经过位图与输入状态过滤，根因尚未确认。
- **未做对照**：没有在 Windows 原版上重新实验，因此文档中的“行为差异”目前只能理解为
  与本移植预期不符，不能断言一定是移植引入的回归。
- **当前缓解**：启动器新增只读存档概览，明确显示存档数量、最近槽位与时间，并提示进入
  游戏后用 LOAD / Q-LOAD。未修改、移动或删除任何存档，也未绕过引擎菜单。

## 本轮已落地改进：启动器存档概览

- 新增纯 Foundation 的 `SaveStore`，只扫描应用存档目录的 `UserData`，识别大小写不敏感的
  `AiyokunoEustiaNNN.sud` 普通文件；过滤目录、备份后缀和非法槽位号，不读取文件内容。
- `AppModel.refresh()` 同步刷新只读快照；启动器检测到已有存档时显示“存档”卡片，列出
  存档数、最近保存槽位与本地时间，以及覆盖安装/卸载时的保存注意事项。
- 新增 `tools/apple/test_save_store.sh`，覆盖首次启动无目录、空目录、混合文件名、目录
  伪装存档、日期排序、字节统计、Int 溢出和追加新档后的刷新；该脚本也已接入
  `tools/apple/verify_all.sh`。
- **本轮验证**：独立 Swift 回归检查通过；`xcodebuild` Mac Catalyst Debug 构建
  `BUILD SUCCEEDED`。未在本轮重建或替换 iPhone/iPad/Vision Pro IPA 与 Release。

## 建议优先级

1. **P1 真机长程通关**：保存检查点、错误日志与截图，优先覆盖序章后分支、影片最多的
   章节、切换语言/设定后返回游戏、连续存读档。发现具体故障点后用最小存档回放回归。
2. **P1 标题继续入口**：若要彻底修复，先做 Windows 原版对照并在标题菜单构建处记录
   存档标志来源；修复应局限在 Apple 后端或明确的兼容层，不直接改只读游戏数据。
3. **P1 Vision Pro**：有真机时验证窗口、触控/手柄、中文渲染、长文本与后台恢复，再决定
   是否纳入公开 Release。
4. **P2 可自动化回归**：把标题截图、真实存档扫描、存读档跨进程、movie 播放到片尾和
   GBK/Shift-JIS 双语冒烟测试封装成脚本，并在 CI 的 macOS runner 上运行可无头部分。
5. **P2 体验收尾**：错误提示日文编码、旧式输入对话框、存档备份/恢复（需显式确认，
   不覆盖最新存档）以及版本发布自动化。

## 复现本轮检查

```sh
cd /Users/a/galhack/eustia
tools/apple/test_save_store.sh
tools/apple/gen_project.sh
xcodebuild -project app/Eustia.xcodeproj -scheme Eustia -configuration Debug \
  -destination 'platform=macOS,variant=Mac Catalyst' \
  -derivedDataPath build/dd-save-ui build
```

引擎测试与完整数据验证命令见 [VALIDATION.md](VALIDATION.md)；一次完整 Apple 构建与
打包可用 `tools/apple/verify_all.sh`，耗时较长且会重建 `build/` 下的发布产物。
