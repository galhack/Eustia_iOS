# Eustia_iOS v1.0.0 正式版

《秽翼的尤斯蒂娅》（Aiyoku no Eustia）的 Apple 平台原生移植正式版本。

- **作者**：galhack
- **联系**：galhack@protonmail.com
- **协作**：DeepSeek
- **支持**：iPhone（iOS 17+）、iPad（iPadOS 17+）、Mac（Mac Catalyst 14+）、
  Apple Vision Pro（visionOS 1+）
- **不包含游戏内容**：本仓库、应用和安装包均不包含任何剧本、图片、音乐、语音、影片、
  可执行游戏数据或汉化补丁。请自行购买正版并导入自己的游戏目录。

## 本版重点

- 启动器新增只读存档概览：检测到已有存档时显示数量、最近保存槽位与时间；提示进入
  游戏后用 `LOAD` / `Q-LOAD` 继续，不读取、修改或删除存档。
- Apple 后端完成长程自动验证：macOS 真实 Apple 后端实际到达 **5 个结局脚本的 6 条
  路径**、66 次菜单选择、累计约 115 分钟，逐条日志未发现未实现指令、非法指针、崩溃
  或错误框。验证运行均在抵达结局后由外部终止，不是自然退出，也不代表全部支线或
  iOS/visionOS 真机测试；详见仓库 `docs/PLAYTHROUGH.md`。
- 首次提供 **Apple Vision Pro** Release 包；iPhone / iPad 共用通用 IPA；Mac 同时
  提供 DMG 和 ZIP。

## 下载与安装

### iPhone / iPad — `Eustia-ios.ipa`

一个通用 IPA 同时支持 iPhone 与 iPad（未签名）。

1. 下载 `Eustia-ios.ipa`。
2. 在电脑上用 [Sideloadly](https://sideloadly.io/) 连接设备、选择该 IPA 与自己的
   Apple ID，点 **Start**。
3. 在设备上到 **设置 › 通用 › VPN 与设备管理 › 开发者 App** 信任证书；iOS 16 及以上
   还要开启 **设置 › 隐私与安全性 › 开发者模式**。
4. 打开应用，按启动页提示用「访达 › 文件」、局域网传输或「从文件导入」放入自行购买
   的游戏目录，再点「开始游戏」。

免费 Apple ID 签名 7 天后过期，到期后用相同 Bundle ID 覆盖安装可保留数据与存档。

### Mac — `Eustia-mac.dmg` 或 `Eustia-mac.zip`

Mac Catalyst 构建，ad-hoc 签名，未公证。

- 推荐下载 `Eustia-mac.dmg`，打开后把 `Eustia.app` 拖到「应用程序」。
- 或下载 `Eustia-mac.zip`，解压后把应用拖入「应用程序」。
- 首次打开若被系统拦截，请右键应用 ›「打开」。启动后点「选择游戏目录…」指向自己的
  游戏目录；无需复制约 4.6 GB 数据，选择会被记住。

### Apple Vision Pro — `Eustia-visionos.ipa`

- 独立的 visionOS 应用包，**未签名**。需要使用支持 visionOS 的签名与安装工具、
  自己的 Apple 开发者凭证和描述文件；本 Release 不提供证书或签名服务。
- 安装后通过启动器的文件选择或局域网传输导入自己的游戏目录。
- **验证边界**：已完成 Release 构建与模拟器运行验证，尚未在 Vision Pro 第一代真机
  调试。需要已真机验收的版本请使用 iPhone / iPad / Mac 包。

## 下载文件与校验

正式版提供四个文件：iPhone/iPad 通用 IPA、Mac DMG、Mac ZIP、Vision Pro IPA。

| 文件 | 大小（字节） | SHA-256 | 用途 |
|---|---:|---|---|
| `Eustia-ios.ipa` | 1,015,504 | `07f9b4a12c36ab20a56dc44c95024c9cb934689bb02d67f1c074afb0857878ef` | iPhone / iPad 通用，未签名 |
| `Eustia-mac.dmg` | 2,044,899 | `f25aafd8e9b9f053bc539803a889f68c775c93b1a06fb263833a883b0fe6890f` | Mac Catalyst 拖入安装镜像 |
| `Eustia-mac.zip` | 1,552,390 | `0c2d7143604fe68874a2ba70a06927e65b7a4fa61927b1dd31bc8414de7230fc` | Mac Catalyst 压缩包 |
| `Eustia-visionos.ipa` | 4,318,747 | `9a7c5e8a6857856844c2d5f09db1135367cb982bb108193cb7e0be044e58202f` | Apple Vision Pro，未签名 |

构建校验：三套应用均为 `CFBundleShortVersionString=1.0.0`、`CFBundleVersion=2`；iOS 与
visionOS 可执行文件为 arm64，Mac 为 x86_64 + arm64 通用二进制，Mac 应用与 DMG 内应用
的 ad-hoc 签名验证通过；三个 ZIP 容器测试正常，DMG 校验和有效；压缩包内未发现游戏
数据文件或游戏存档。

## 已知限制

- 免费 Apple ID 签名 7 天过期；覆盖安装保留数据，卸载会删除应用容器内的存档。
- 全新启动时标题菜单可能不显示 CONTINUE / DATA LOAD；进入游戏后用 LOAD / Q-LOAD
  可正常读取，启动器也会显示现有存档概览。
- 极少数原版日文错误提示在中文模式下可能乱码；正常剧情不受影响。
- 8 个 MPEG-1 影片已验证解码与画面，未逐部完整播放到片尾。
- Mac 版未公证，首次打开需右键 › 打开；Vision Pro 包未签名且未做真机调试。
- 自动通关验证是 macOS 宿主上的 Apple 后端运行，不替代 iPhone / iPad / Vision Pro
  真机回归，也未自然退出或穷尽全部附加/支线场景。

## 许可与致谢

本项目代码以 GPL-2.0 发布，见仓库 `LICENSE`；第三方组件见 `THIRD_PARTY_NOTICES.md`。
《秽翼的尤斯蒂娅》及一切游戏内容版权归 August 所有，中文补丁归其汉化组所有。
本项目与上述权利人无关，仅供已购买正版的玩家在自有设备上个人使用。
