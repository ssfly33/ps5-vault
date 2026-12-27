<p align="center"><img src="docs/banner.png" alt="PS5 Vault banner"></p>

<p align="center">
  <b>PS5 截图、视频与游戏存档管理器</b><br>
  多选管理 · WebDAV / OpenList 增量备份 · Telegram 发送 · 存档备份 · 浏览器管理
</p>

<p align="center">
  <a href="https://github.com/ssfly33/ps5-vault/releases/latest">下载 Release</a> ·
  <a href="#安装到-ps5">安装</a> ·
  <a href="#使用说明">使用</a> ·
  <a href="#从源码构建">构建</a>
</p>

---

**PS5 Vault** 是一个运行在破解 PS5 上的自制程序。它把主机里的截图、视频和游戏存档集中到一个适配手机与桌面的网页管理器里：按游戏浏览、预览和播放、多选删除、一键增量备份到 WebDAV（OpenList 等），以及把选中的媒体发送到 Telegram。它同时会安装一个带图标和启动图的 PS5 桌面磁贴；磁贴用于显示地址与二维码，而网页服务会继续在后台运行。

> 当前版本 **1.0.0**，应用 Title ID 为 **PPSA99188**。本版本是全新项目，基于 [Captures for PS5](https://github.com/The7mirrors/ps5-captures) 的 PS5 原生应用外壳与安装流程重写，不是原版 Captures 的升级包。

![媒体库](docs/screenshots/media.png)

<table>
<tr>
<td width="50%"><img src="docs/screenshots/media-selection.png" alt="多选与批量操作"></td>
<td width="50%"><img src="docs/screenshots/saves.png" alt="游戏存档"></td>
</tr>
<tr>
<td width="50%"><img src="docs/screenshots/media-backup.png" alt="WebDAV 备份进度"></td>
<td width="50%"><img src="docs/screenshots/settings.png" alt="备份与访问设置"></td>
</tr>
</table>

> 截图使用内置演示数据在桌面浏览器中生成，用于展示界面结构；页面代码与真实服务端一致。

## 功能

- **按游戏管理截图与视频**：按游戏聚合，显示游戏图标、名称、截图/视频数量与占用空间；支持游戏筛选、类型筛选、文件名搜索和日期分组。
- **多选与批量操作**：多选、全选当前列表；批量备份到 WebDAV、发送到 Telegram、删除。删除前会确认，确认后同时删除采集文件与其缩略图。
- **查看与播放**：图片大图预览、左右切换；视频在浏览器内播放；支持直接下载原文件。
- **WebDAV 增量备份**：一键备份全部截图/视频，或只备份选中的文件。写入前先查询远端目录，同名且大小一致的文件会跳过，因此重复执行不会重复上传。
- **存档备份**：扫描主机上的 PS5 / PS4 存档目录，可多选或一键备份全部存档到 WebDAV。
- **Telegram 机器人**：为选中的图片/视频选择合适的 Bot API 发送方式，附带“游戏名 · 文件名”说明文字。
- **浏览器管理器**：适配桌面和手机，显示备份/发送进度、结果与日志；支持可选的登录密码保护。
- **PS5 启动磁贴**：安装为带图标和启动图的原生应用；内置辅助程序（helper），无需每次手动分别部署网页服务。

## 安装到 PS5

> **兼容性说明：** 本项目的原生应用壳、安装器与 helper 架构沿用自 Captures for PS5；上游在 **13.00** 固件上测试过。本项目已在 CI 中通过编译和主机侧 API 端到端测试，但尚未在真实 **13.60** 主机上验证。你的环境只要能运行自制 payload（elfldr / etaHEN），通常即可安装；若遇到问题，请查看 `/data/ps5vault/logs/` 中的日志。

### 前置条件

- 已破解的 PS5，并且当前环境可以运行自制 payload（例如通过 **etaHEN / Payload Manager / elfldr**）。
- **elfldr** 可以接收 payload：默认端口 `9021`（应用在没有 helper 运行时，会把内置的 helper 发给它）。
- 建议安装 **ShadowMountPlus** 或同类 homebrew 注册工具，以便自动刷新桌面磁贴。
- PS5 与操作网页的手机/电脑处在同一局域网。

### 步骤

1. 从 [Releases](https://github.com/ssfly33/ps5-vault/releases) 下载 **`PS5Vault.elf`**（如果发布包是 zip，解压后使用其中的 `PS5Vault.elf`）。
2. 用 Payload Manager、etaHEN 的 payload 注入功能或 `elfldr` 发送该文件。
3. 首次运行会：
   - 安装应用到 `/data/homebrew/PPSA99188`；
   - 尝试更新桌面图标与启动图；
   - 在后台启动网页管理器和 helper。屏幕会提示 `PS5 Vault 1.0.0 installed.`，解锁到桌面后即可看到磁贴。
4. 打开 **PS5 Vault** 磁贴，屏幕上会显示网页地址与二维码（例如 `http://192.168.1.20:8090`）。使用手机/电脑浏览器访问。
5. 关闭电视上的磁贴不会停止网页服务；helper 会一直运行到 PS5 关机或重启。重启后再次打开磁贴时，应用会自动再次拉起 helper；如果 `elfldr` 不可用或自动拉起失败，手动重新发送一次 `PS5Vault.elf` 即可。
6. 磁贴没有出现时，让 ShadowMountPlus 重新扫描应用，或重启 PS5 后再查看。

`PS5Vault-helper.elf` 已经内嵌在 `PS5Vault.elf` 和应用中，通常不需要单独发送；发布页同时提供它，便于排错或手动启动 helper。

**升级：** 直接发送新版本 `PS5Vault.elf` 覆盖安装即可。磁贴图标没有变化时，重启 PS5 或重新让 ShadowMountPlus 注册应用。

## 使用说明

### 1. 媒体库

- 左侧/顶部的游戏卡片用于筛选游戏；筛选条可切换“全部 / 截图 / 视频”；搜索框按游戏名或文件名过滤。
- 点击项目打开预览：图片支持左右切换，视频使用浏览器自带播放器；预览右上角可下载原文件或把当前文件加入备份。
- 点击 **多选** 进入选择模式，底部操作栏提供：
  - **全选当前列表**（受当前游戏、类型和搜索条件限制）；
  - **备份到网盘**：仅备份选中的项目；
  - **发送到 Telegram**：仅发送选中的项目；
  - **删除**：从 PS5 删除选中的项目，无法撤销。
- 页面顶部的 **一键备份全部到网盘** 会备份当前主机扫描到的全部截图和视频。

### 2. 备份设置

打开 **备份设置** 页填写 WebDAV 与 Telegram 配置并保存。密码、令牌等敏感值留空表示保持原值；勾选“清除”才会清空。

#### OpenList（WebDAV）

1. 在 OpenList 后台开启 WebDAV，并为使用的账号授予 WebDAV 读取和写入/管理权限。
2. 确认 WebDAV 入口地址，通常为 `http://<OpenList地址>:5244/dav`（以实际部署为准，不要漏掉 `/dav`）。
3. 在 **WebDAV 网盘** 中填写：
   - **WebDAV 地址**：完整地址，例如 `http://192.168.1.10:5244/dav`；
   - **网盘根目录**：例如 `PS5Vault`，上传内容会放在该目录下；
   - **用户名 / 密码**。
4. 点击 **保存并测试 WebDAV**。测试会检查连接、创建一个临时目录、再删除它；成功提示包含“读写权限正常”。
5. 点击 **保存设置** 保存其他设置。之后可在媒体库或存档页执行备份。

远端目录结构：

```text
<网盘根目录>/
├── captures/
│   ├── <游戏 Title ID 或 Other>/
│   │   └── <采集目录下的相对路径>       # 截图与视频
└── saves/
    └── <用户 ID>/
        └── <savedata_prospero | savedata>/
            └── <游戏 Title ID>/
                └── <存档目录内的相对路径>
```

**“已存在”如何判断：** 上传每个文件前，程序用 `PROPFIND` 列出远端目标目录，再按文件名比较大小。远端存在同名文件且大小相同（或远端未报告大小）时直接跳过，计入“已存在跳过”；远端大小不同则重新上传覆盖。它不是内容哈希校验：如果远端文件被替换成同样大小的不同内容，仍会被视为已存在。部分 WebDAV 服务实现不返回文件大小，这时可能重复上传。

如果 OpenList 使用自签 HTTPS 证书且无法通过校验，可勾选 **忽略 TLS 证书校验（仅限可信局域网）**；标准受信任证书一般不需要开启。

#### Telegram 机器人

1. 在 Telegram 中通过 [@BotFather](https://t.me/BotFather) 创建机器人，获取 **Bot Token**。
2. 获取接收消息的 **Chat ID**：
   - 私聊：先给机器人发送一条消息，再通过 `getUpdates`、`@userinfobot` 等方式查看自己的数字 ID；
   - 群组：把机器人拉入群组，Chat ID 一般为负数；
   - 频道：把机器人设为管理员，然后使用频道的 Chat ID。
3. 在 **Telegram 机器人** 中填写 Bot Token 与 Chat ID。国内网络无法直连时，可填写 HTTP/SOCKS 代理；高级选项可修改 API 地址（例如自建 Bot API 服务）。
4. 点击 **保存并测试 Telegram**。测试会调用 `getMe` 与 `getChat` 验证令牌和会话；不会发送消息。
5. 点击 **保存设置**。之后在媒体库多选文件并点击 **发送到 Telegram**。

发送规则：

| 文件 | 发送方式 | 大小限制 |
| --- | --- | --- |
| `.jpg` / `.jpeg` / `.png` | ≤ 10 MB 用 `sendPhoto`；超过 10 MB 作为文件发送 | 受 Bot API 上传上限限制 |
| `.mp4` | `sendVideo`（开启 `supports_streaming`） | ≤ 50 MB |
| 其他（包括 `.webm`） | `sendDocument` | ≤ 50 MB |

超过 50 MB 的视频/文件会直接失败并写入任务日志；所有发送任务共用 Bot API 的上传限制。说明文字（caption）为游戏名与文件名（截断到 800 个 UTF-8 字节）。Telegram 会话 ID 与机器人令牌保存在主机配置中，请像保护其他凭据一样保护 PS5 存储。

### 3. 游戏存档

**游戏存档** 页会扫描 `/user/home/<用户ID>/savedata_prospero`（PS5 存档）和 `/user/home/<用户ID>/savedata`（PS4 兼容存档）下至少包含一个文件的标题目录。可以多选后 **备份所选存档**，或点击 **一键备份全部存档**。

- 存档只支持**备份到 WebDAV**，当前版本不提供从网盘恢复到 PS5 的界面或 API。
- 建议先退出正在运行的游戏再备份，避免备份到写入过程中的不一致存档。
- 存档可能包含账号与游戏进度信息；WebDAV 远端目录请设置为受信位置。

### 4. 访问保护与运行信息

- **网页访问保护**：可以设置登录用户名和密码。未设置密码时，同一局域网内能访问 PS5 的设备都可以打开管理页面，建议设置密码。
- 管理页面使用 **HTTP Basic Auth**（明文 HTTP 传输，非 TLS）；请只在可信局域网使用，不要把 8090 端口映射到公网。
- 设置保存在 `/data/ps5vault/vault.conf`。敏感字段以 URL 转义形式保存，**不是加密存储**；能读取 PS5 该目录的人可以看到凭据。
- 修改登录密码后需要刷新页面重新登录。清除密码会关闭访问保护；已打开页面是否立即失效取决于浏览器的 Basic Auth 缓存。
- **运行信息** 区域显示版本、配置与当前访问地址。归档/备份任务同一时间只运行一个；任务进行中再次启动会提示等待。

## 数据与文件位置

| 路径 | 用途 |
| --- | --- |
| `/data/homebrew/PPSA99188` | 安装后的应用（`eboot.bin`、`sce_module/`、`sce_sys/` 资源） |
| `/data/ps5vault/` | PS5 Vault 数据目录（配置、日志等） |
| `/data/ps5vault/vault.conf` | 设置文件；凭据经过 URL 转义，但不加密 |
| `/data/ps5vault/logs/` | 安装器/helper 日志及页面设置中可查看的任务日志 |
| `/user/av_contents/photo`、`/user/av_contents/video` | 截图与视频来源；程序只读取，删除操作除外 |
| `/user/av_contents/thumbnails` | 主机缩略图；删除采集项目时一并清理 |
| `/user/appmeta/<Title ID>/` | 游戏名称与图标来源 |
| `/user/home/<用户ID>/savedata_prospero`、`savedata` | 存档来源 |

## 已知限制

- **不转码视频**：上传/发送的是原始文件。PS5 录制的 MP4 可正常备份和播放；`.webm` 可能无法被部分手机浏览器或 Telegram 客户端直接播放，Telegram 会将其作为文件发送。原版 Captures 的 WebM→MP4 转码功能已被移除。
- **存档仅备份**：不支持恢复、云同步合并或删除远端存档。
- **删除不可恢复**：页面上的删除会直接从 PS5 文件系统移除文件；已上传到 WebDAV 或已发送到 Telegram 的副本不受影响。
- **WebDAV 去重只看名称与大小**：不做哈希或时间戳校验，见上文说明。
- **Telegram 受 Bot API 限制**：超过当前 Bot API 上传上限的文件无法发送。
- **端口与服务**：网页管理器监听 `8090`（局域网），控制端口 `9095` 只监听本机回环地址。PS5 关机/重启后 helper 会停止；需再次打开磁贴或重新发送 ELF 来恢复。
- **自动验证范围**：项目在 GitHub Actions 中验证 PS5 ELF 编译和主机侧 API 端到端测试；首次在真实 PS5 上使用时，请先确认你的破解环境能够运行自制应用并允许 helper 访问 `/data` 与采集目录。

## 从源码构建

GitHub Actions 会自动构建并产出 `PS5Vault.elf` 与 `PS5Vault-helper.elf`（见 Actions 页面的 Artifacts）。本地构建需要 Linux、clang/lld 18，以及带 libcurl 的 PS5 payload SDK。

### 1. 准备工具链

推荐使用 `ps5-payload-dev` 合集（内含 SDK、libcurl、OpenSSL、zlib 等）：

```sh
curl -L --fail -O https://github.com/ps5-payload-dev/pacbrew-repo/releases/download/v0.41.1/ps5-payload-dev.tar.gz
echo "E811BC2E4676C5BB7F80A8FE928D2985DCE599996A5CA6B54DA3E72699287887  ps5-payload-dev.tar.gz" | sha256sum -c -
sudo tar -xzf ps5-payload-dev.tar.gz -C /
export PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk
$PS5_PAYLOAD_SDK/bin/prospero-curl-config --version
```

如果自行组装工具链，请确保 `prospero-curl-config` 可以提供 libcurl 的编译参数与静态链接参数。

### 2. 编译

```sh
git clone https://github.com/ssfly33/ps5-vault.git
cd ps5-vault
make -j"$(nproc)"
# 产物：
#   build/ps5/PS5Vault.elf           （安装器 + helper，内置应用）
#   build/ps5/PS5Vault-helper.elf    （单独 helper）
#   build/app/PPSA99188/             （应用目录）
```

### 3. 主机侧测试

`VaultServer.cpp` 可以在 Linux 上脱离 PS5 编译，用标准 `libcurl` 和测试 shim 运行完整的 API 端到端测试（WebDAV 模拟、Telegram 模拟、去重、删除、存档、鉴权等）：

```sh
sudo apt-get install -y clang-18 libcurl4-openssl-dev python3
mkdir -p build
clang++-18 -std=c++17 -O1 -g -pthread -DVAULT_HOST_TEST \
  -DGENPLUS_PS5_VERSION='"1.0.0"' \
  -Icoreorbis/include-orbis -Icoreorbis/orbis-shims -Itests \
  coreorbis/orbis-shims/VaultServer.cpp tests/vault_host_shim.cpp tests/host_server.cpp \
  -lcurl -o build/vault_host_server
python3 tests/host_e2e_test.py
```

测试在临时目录中构造采集文件、存档、游戏图标和模拟服务，不会访问真实 PS5 文件或外部网络。

## 项目结构

| 路径 | 说明 |
| --- | --- |
| `coreorbis/main-captures.cpp` | 原生应用入口与 TV 界面（显示地址/二维码、从内置数据启动 helper） |
| `coreorbis/orbis-shims/VaultServer.cpp` | HTTP 服务、WebDAV 客户端、Telegram 客户端、后台任务、扫描逻辑 |
| `coreorbis/orbis-shims/vault_page.inc` | 内置网页管理器（单文件 HTML/CSS/JS） |
| `coreorbis/orbis-shims/ProsperoHelper.cpp` / `ProsperoJailbreak.*` | helper 服务与沙箱逃逸/端口通信 |
| `installer/installer_main.cpp`、`ProsperoInstall.cpp` | ELF 入口：安装/更新应用并运行 helper |
| `tests/` | 主机侧 API 端到端测试与 shim |
| `docs/` | 图标、横幅与界面截图 |
| `.github/workflows/build.yml` | CI：主机测试、PS5 ELF 构建与产物上传 |

## 排查

- **网页打不开**：确认 PS5 与设备在同一局域网；使用页面上显示的地址；检查 PS5 的 8090 端口是否被其他程序占用。查看 `/data/ps5vault/logs/helper.log` 或安装器日志。
- **WebDAV 测试失败**：检查 URL 是否包含 `/dav`、账号是否具有 WebDAV 写入权限、OpenList 服务是否可从 PS5 访问。自签 HTTPS 证书可尝试“忽略 TLS 证书校验”。
- **Telegram 测试失败**：确认 Bot Token 正确、先与机器人建立会话、群组中已加入机器人、代理可用。错误信息会显示 Telegram API 的返回描述。
- **备份显示跳过但没有上传**：远端已存在同名同大小文件时这是预期行为；如需重新上传，可更换网盘根目录，或在 OpenList 中删除对应远端文件。
- **磁贴不出现**：让 ShadowMountPlus 扫描应用，或重启主机；也可通过文件管理器确认 `/data/homebrew/PPSA99188` 已生成。

## 致谢与许可

本项目基于 **[Captures for PS5](https://github.com/The7mirrors/ps5-captures)**，沿用了它的 PS5 原生应用壳、安装/helper 架构与部分平台代码。Captures 又基于 **[genplusgxPS5](https://github.com/MisterTemaki/genplusgxPS5)**、**[PS5SX2](https://github.com/Swordpdf/PS5SX2)** 与 **[ps5-native-app-boilerplate](https://github.com/blackbearreloaded)**；项目内保留原作者的版权与许可声明。感谢 **[ps5-payload-dev SDK](https://github.com/ps5-payload-dev/sdk)** 与 **[pacbrew-repo](https://github.com/ps5-payload-dev/pacbrew-repo)** 提供的工具链和 libcurl。

- 整体项目以 **GNU General Public License v3.0 or later** 发布，详见 [LICENSE](LICENSE)；原生应用启动代码等继承部分仍遵循其原有许可。
- 字体与第三方资源（Roboto、PromptFont、Font Awesome 等）的许可保留在 `frontend/assets/fonts` 与对应源文件中。
- 本项目不隶属于 Sony Interactive Entertainment，也未获其认可。“PlayStation”和“PS5”是 Sony Interactive Entertainment Inc. 的商标。使用风险自负。

---

<p align="center"><sub>PS5 Vault 1.0.0 · 本地运行，数据只发往你主动配置的 WebDAV 或 Telegram。</sub></p>
