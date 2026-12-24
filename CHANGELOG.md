# 更新记录

## 1.0.0 — 2026-12-24

正式版：项目从首个公开预览升级为包含 iPhone、iPad、Mac 与 Apple Vision Pro 安装包的
正式版本。iPhone / iPad 共用一个通用 IPA；Mac 新增 DMG 与 ZIP；Vision Pro 首次提供
Release IPA（未签名、仅模拟器验证，尚未真机调试）。

### 启动器：已有存档概览

- 启动器会只读扫描应用存档区的 `UserData/AiyokunoEustiaNNN.sud`，检测到存档后显示
  数量、最近保存的槽位与时间。
- 卡片提示已有存档时在游戏内用 LOAD / Q-LOAD 继续，并提醒覆盖安装保留存档、卸载前
  先备份；不会读取、修改、移动或删除存档内容。
- 新增独立运行模型回归脚本 `tools/apple/test_save_store.sh`，并接入
  `tools/apple/verify_all.sh` 的完整验证流程。
- 项目完成情况、验证边界和后续优先级见 [docs/STATUS.md](docs/STATUS.md)。

### 验证工具：真实结局与长程稳定性

- `hosttest` 新增仅验证使用的 `--autoplay`，用 60 点边框几何模板识别真实剧情菜单
  并选择指定项，处理紧凑确认框并输出周期证据。
- 新增 `tools/validate/playthrough.py`，顺序驱动、识别预期结局脚本、按宽限停止并
  汇总证据。已真实到达全部五个结局脚本的六条路径；报告见
  [docs/PLAYTHROUGH.md](docs/PLAYTHROUGH.md)。
- Mac 发布流程新增 `tools/apple/build_dmg.sh`，同时保留 ZIP；`verify_all.sh` 构建
  三套 macOS/iOS/visionOS 应用并输出四个下载文件（iPhone 与 iPad 共用 IPA）。

## 0.1.0

首个公开版本：iPhone / iPad / Mac 的 BGI 1.520 Apple 后端与启动器，支持中文汉化、
基础音频、MPEG-1 影片、存读档和本地导入；发布说明与安装包哈希见
[docs/RELEASE_NOTES.md](docs/RELEASE_NOTES.md)。
