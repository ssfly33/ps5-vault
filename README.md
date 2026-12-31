<p align="center"><img src="docs/banner.png" alt="PS5 Vault banner"></p>

<p align="center">
  <b>PS5 截图、视频与游戏存档管理器</b><br>
  媒体页网页磁贴 · 多选管理 · WebDAV / OpenList 增量备份 · Telegram 发送 · 存档备份
</p>

<p align="center">
  <a href="https://github.com/ssfly33/ps5-vault/releases/latest">下载 Release</a> ·
  <a href="#安装到-ps5">安装</a> ·
  <a href="#使用说明">使用</a> ·
  <a href="#从源码构建">构建</a>
</p>

---

**PS5 Vault** 把破解 PS5 里的截图、视频和游戏存档集中到一个适配手机与桌面的网页管理器里：按游戏浏览、查看 PS5 的 HDR JPEG XR（`.jxr`）截图、多选删除、一键增量备份到 WebDAV（OpenList 等），以及把选中的媒体发送到 Telegram。

从 **1.1.0** 起，它改为一个**装在 PS5 媒体页面（Media）的网页磁贴**：和 Web File Manager / Payload Manager 的网页入口类似，打开磁贴会直接在 PS5 自带浏览器里进入本机网页管理器；手机或电脑连接同一局域网后访问 `http://<PS5 IP>:8090/` 即可操作。安装与配置由一个 ELF 完成，后台 helper 提供网页、扫描、备份和 Telegram 服务。

> 当前版本 **1.4.0**，应用 Title ID 为 **PSVL00001**。项目最初基于 [Captures for PS5](https://github.com/The7mirrors/ps5-captures) 的原生应用外壳重写；1.1.0 起用自带的纯网页磁贴安装流程取代原生界面，1.2.0 改为由 Payload Manager 在开机时自动拉起 helper，1.3.0 加入存档 ZIP 压缩归档、上传速度显示与存档保留管理，1.4.0 为照片备份加入内容哈希命名与不转码、不下载的快速去重。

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

- **PS5 原生截图格式支持**：识别 `13.x` 固件的 `.jxr`（JPEG XR）截图与 `.jxr.jxr` 缩略图，在网页里自动转成可显示的 JPEG 预览；下载保留原始 `.jxr` 文件，**WebDAV 备份和 Telegram 发送会把 JXR 转成最大 3840 像素宽的 JPEG**。
- **按游戏管理截图与视频**：按游戏聚合，卡片优先显示游戏名、游戏图标、截图/视频数量与占用空间；支持游戏筛选、类型筛选、文件名搜索和日期分组。
- **游戏名列表**：内置 23,589 条 PS5 游戏标题（来自 MIT 许可的 [andshrew/PlayStation-Titles](https://github.com/andshrew/PlayStation-Titles)），按顺序结合 `/data/ps5vault/games.tsv` 手动覆盖、主机 `appmeta` 元数据解析名称，不再只显示 `PPSAxxxxx` 代号。
- **多选与批量操作**：多选、全选当前列表；批量备份到 WebDAV、发送到 Telegram、删除。删除前会确认，确认后同时删除采集文件与其缩略图。
- **查看与播放**：图片大图预览、左右切换；视频在浏览器内播放；支持直接下载原文件。
- **WebDAV 增量备份**：一键备份全部截图/视频，或只备份选中的文件。照片（含 `.jxr` 转换出的 JPG）按内容哈希命名并先查远端目录：相同内容已在网盘时直接跳过，**不转码、不上传**；同一张照片被修改后会上传为新名称并保留旧版本。视频仍按同名同大小跳过。截图/视频直接按**游戏名文件夹**平铺保存，不创建 `captures/`、日期或十六进制子目录。WebDAV 地址和远端目录支持中文、空格等字符。
- **存档压缩归档**：扫描主机上的 PS5 / PS4 存档目录，每个存档打包为一个标准 ZIP（DEFLATE 压缩，**不加密**）上传。压缩包名带内容哈希与时间；相同内容只上传一次。支持设置每个存档最多保留份数，超出时可按提示删除最早的旧存档，也可以选择保留并继续上传。
- **Telegram 机器人**：为选中的图片/视频选择合适的 Bot API 发送方式，附带“游戏名 · 文件名”说明文字。
- **浏览器管理器**：适配桌面、手机和 PS5 自带浏览器，显示备份/发送进度、**实时上传速度**、结果与日志；支持可选的登录密码保护。
- **媒体页磁贴**：安装为 `applicationCategoryType: 65536` 的网页磁贴，带图标和本地化名称；打开即可进入网页管理器。

## 安装到 PS5

> **兼容性说明：** 磁贴格式（纯网页图标 + `deeplinkUri`）与 PS5 自己的网页快捷方式，以及社区 Payload Manager 的浏览器入口一致。网页磁贴安装通过系统 `AppInstUtil` 完成，并针对未导出 `AppInstallTitleDir` 的 `13.x` 固件回退到 `AppInstallAll`。已在 **13.60 实机**验证：磁贴文件写入与 `AppInstallAll` 注册成功，helper 识别到主机真实 `.jxr` 截图（含 4K HDR 截图的 10-bit 打包格式），网页缩略图和 2560 像素预览均能正常显示。安装与运行详情见 `/data/ps5vault/logs/installer.log` 和 `helper.log`。

### 前置条件

- 已破解的 PS5，当前环境能运行自制 payload（Payload Manager / etaHEN / elfldr 等）。
- PS5 与操作网页的手机、电脑处于同一局域网。
- 如需 PS5 重启后自动恢复，需要安装 PS5 Payload Manager/PLDMGR（提供 `/data/pldmgr` 及其自动加载功能）；没有它时网页磁贴仍可使用，但每次重启后需手动发送一次 helper。
- 无需 ShadowMountPlus：网页磁贴直接放在 `/user/app/PSVL00001/sce_sys/`，不走 homebrew 挂载。

### 步骤

1. 从 [Releases](https://github.com/ssfly33/ps5-vault/releases) 下载 **`PS5Vault.elf`**。
2. 用 Payload Manager、etaHEN 的 payload 注入功能或 ELF 加载器发送该文件。
3. 首次运行会：
   - 把 `param.json` 和 `icon0.png` 写入 `/user/app/PSVL00001/sce_sys/`；
   - 把内嵌的 `PS5Vault-helper.elf` 写到 `/data/ps5vault/PS5Vault-helper.elf`；若检测到 `/data/pldmgr`，还会把它写入 `/data/pldmgr/payloads/local/ps5vault-helper/` 并把 `local/ps5vault-helper` 加入 `/data/pldmgr/autoload.txt`；
   - 清理 1.0/1.1 遗留的 `PPSA99188` 目录（`/user/app/PPSA99188`、`/user/appmeta/PPSA99188`、`/data/homebrew/PPSA99188`），避免重启后被旧版原生应用重新拉起；
   - 调用系统的应用安装服务注册磁贴；在 `13.x` 上会回退为注册 `/user/app` 中待安装的标题；
   - 启动后台 helper，监听网页端口 `8090`。系统通知会提示安装结果。
4. 回到 PS5 主界面，在**媒体**页面找到 **PS5 Vault**（中文系统可能显示为“游戏档案”）磁贴。打开磁贴后，PS5 自带浏览器会打开 `http://127.0.0.1:8090/`。
5. 手机或电脑访问 `http://<PS5 IP>:8090/`，进入同一个管理器。
6. 网页磁贴只是浏览器快捷方式，不能自己启动后台服务。安装成功后，PLDMGR 的 `autoload.txt` 会在开机时加载 helper；确认 PLDMGR 的自动加载开关已打开，并重启一次 PS5 验证磁贴可以直接打开。若未安装 PLDMGR，重启后需手动发送一次 `PS5Vault-helper.elf`。

`PS5Vault-helper.elf` 是只启动 helper、不安装磁贴的版本；安装器会自动把它放到 `/data/ps5vault/PS5Vault-helper.elf` 与 PLDMGR 本地载荷目录，也可手动由 elfldr 加载。

**从 1.0.0 / 1.1.x 升级：** 1.2.0 改用新的 Title ID `PSVL00001`，会删除旧 `PPSA99188` 的 `/user/app`、`/user/appmeta` 和 `/data/homebrew` 目录，以清掉会导致重启后重新启动旧程序的原生磁贴记录。安装后请**重启一次 PS5**，让新的触发器和 helper 自动加载配置生效；如果媒体页仍短暂显示同名旧磁贴，重启后应消失。

**从 1.2.0 升级到 1.3.0：** Title ID 与磁贴不变；发送新版安装器并重启 PS5（或先停止旧 helper 再运行新版），让 `8090` 端口切换到 1.3.0。旧版按文件上传的存档副本不会被删除，新版本只管理 `saves/<用户 ID>/<存档类型>/<Title ID>/` 下的 `<TitleID>_<哈希>_<时间>.zip` 压缩包。

**从 1.3.0 升级到 1.4.0：** Title ID、磁贴、设置与存档压缩包格式不变。安装并重启（或停止旧 helper 后再加载 helper）即可。1.1–1.3 已经上传的旧命名照片不会被重命名或删除：网盘里已存在旧名称（照片同名同大小、JXR 对应旧 `.jpg` 名称）时仍会识别为已有并跳过；新上传或修改过的照片使用带内容哈希的新名称。升级后首次备份仍可能因旧文件不在新命名下而产生一份带哈希的副本，这是保留旧备份的正常行为。

## 使用说明

### 1. 媒体库

- 左侧/顶部的游戏卡片用于筛选游戏；筛选条可切换“全部 / 截图 / 视频”；搜索框按游戏名或文件名过滤。卡片标题显示游戏名（而非 `PPSAxxxxx`），游戏名可按下方“游戏名覆盖”规则调整。
- PS5 的 HDR 截图（`.jxr`）会自动转换成 JPEG 缩略图和最大 2560 像素宽的预览图；预览图按原始色调映射到 SDR，颜色可能与主机 HDR 显示略有差异。下载得到原始 `.jxr` 文件；WebDAV 备份时 `.jxr` 会先转成最大 3840 像素宽的 `.jpg`（目标目录中使用 `.jpg` 文件名）。
- 点击项目打开预览：图片支持左右切换，视频使用浏览器自带播放器；预览右上角可下载原文件或把当前文件加入备份。
- 点击 **多选** 进入选择模式，底部操作栏提供：
  - **全选当前列表**（受当前游戏、类型和搜索条件限制）；
  - **备份到网盘**：仅备份选中的项目；
  - **发送到 Telegram**：仅发送选中的项目；
  - **删除**：从 PS5 删除选中的项目和对应缩略图，无法撤销。
- 页面顶部的 **一键备份全部到网盘** 会备份当前主机扫描到的全部截图和视频。

### 2. 备份设置

打开 **备份设置** 页填写 WebDAV 与 Telegram 配置并保存。密码、令牌等敏感值留空表示保持原值；勾选“清除”才会清空。

#### OpenList（WebDAV）

1. 在 OpenList 后台开启 WebDAV，并为使用的账号授予 WebDAV 读取和写入/管理权限。
2. 确认 WebDAV 入口地址，通常为 `http://<OpenList地址>:5244/dav`（以实际部署为准，不要漏掉 `/dav`）。
3. 在 **WebDAV 网盘** 中填写：
   - **WebDAV 地址**：完整地址，例如 `http://192.168.1.10:5244/dav`；路径中可以使用中文和空格，例如 `http://192.168.1.10:5244/dav/我的网盘`；
   - **网盘根目录**：例如 `PS5Vault` 或 `游戏备份/PS5`，同样支持中文和空格；
   - **用户名 / 密码**。
4. 点击 **保存并测试 WebDAV**。测试会检查连接、创建一个临时目录、再删除它；成功提示包含“读写权限正常”。
5. 点击 **保存设置** 保存其他设置。之后可在媒体库或存档页执行备份。

远端目录结构：

```text
<网盘根目录>/
├── <游戏名>/
│   ├── 20261227_149726_3f7a9c01d2b4e5f6.jpg  # 截图：原名 + 内容哈希前 16 位（.jxr 转为 .jpg）
│   └── clip.mp4                               # 视频：保持原名称（扁平保存，无日期/十六进制子目录）
└── saves/
    └── <用户 ID>/
        └── <savedata_prospero | savedata>/
            └── <游戏 Title ID>/
                └── <TitleID>_<16 位内容哈希>_<YYYYMMDD_HHMMSS>.zip
```

`<游戏名>` 来自内置游戏标题库、`appmeta` 或手动覆盖，并会替换 Windows/WebDAV 不允许的字符（`\ / : * ? " < > |` → `_`），去除首尾空格和句点。不同游戏如果名称清洗后相同，会共用同一个文件夹；如果希望改名，见下文“游戏名覆盖”。

**照片如何判断“已存在”：** 写入前在主机上计算照片原文件的 SHA-256 哈希，取前 16 位十六进制写到文件名中（原名后加 `_<哈希>`，JXR 仍转成 `.jpg`）。每个游戏目录在一次任务中只做一次 `PROPFIND` 列表：

- 远端任一文件名以 `_<同一哈希>` 结尾（不限扩展名/原文件名）时，直接跳过，计入“已存在跳过”；此时**不会解码或转码 JXR**，也不会发起 PUT。
- 兼容 1.1–1.3 的旧命名：远端存在旧 `.jpg` 名称时，JXR 直接跳过；其他格式存在同名且大小相同（或远端未报告大小）的旧文件时跳过。旧文件保持原样，不重命名、不覆盖。
- 哈希不同则上传为新文件（原名加新哈希），旧版本仍保留，不会覆盖。远端已有相同内容时只读取一次目录列表，不需要下载旧文件，也不逐个发送 HEAD 请求。
- 视频仍按“同名 + 同大小”判断并上传；`.webm` 不转码。

**存档如何判断“已存在”：** 上传前在主机上计算存档内容哈希（对按相对路径排序的文件名、大小与文件内容做 SHA-256，取前 16 位十六进制），再把它写入压缩包名。每个存档目录在一次任务中只列一次远端目录；只要目录里已有同名 `TitleID_<同一哈希>_<时间>.zip` 就跳过，**不需要下载旧存档，也不需要逐文件发送 HEAD/PROPFIND**。旧压缩包按时间戳排序，用于保留份数清理。

**游戏名覆盖：** 编辑 `/data/ps5vault/games.tsv`（首次使用可自行创建），每行 `<Title ID><TAB><显示名>`，`#` 开头为注释，例如：

```text
PPSA02530	PRAGMATA（自定义名）
```

保存后重启 helper 或重启 PS5 生效。`games.tsv` 的优先级高于主机 `appmeta` 和内置标题库；存档页面与截图页面都会使用这个名称。

如果 OpenList 使用自签 HTTPS 证书且无法通过校验，可勾选 **忽略 TLS 证书校验（仅限可信局域网）**；标准受信任证书一般不需要开启。

**中文路径：** 保存地址或测试连接时，程序会按 URL 路径规则对中文、空格等字符进行百分号编码，同时保留地址中已经存在的 `%XX` 转义；根目录和游戏目录同样逐级编码。若仍遇到 `404`，请先在 OpenList 后台确认挂载路径与账号对该目录的读/写权限。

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
| `.jxr` | 转成最大 2560 像素宽的 JPEG 后按图片发送（超过 10 MB 时作为文件） | 转码后 ≤ 50 MB |
| `.mp4` | `sendVideo`（开启 `supports_streaming`） | ≤ 50 MB |
| 其他（包括 `.webm`） | `sendDocument` | ≤ 50 MB |

超过 50 MB 的视频/文件会直接失败并写入任务日志；所有发送任务共用 Bot API 的上传限制。说明文字（caption）为游戏名与文件名（截断到 800 个 UTF-8 字节）。Telegram 会话 ID 与机器人令牌保存在主机配置中，请像保护其他凭据一样保护 PS5 存储。

### 3. 游戏存档

**游戏存档** 页会扫描 `/user/home/<用户ID>/savedata_prospero`（PS5 存档）和 `/user/home/<用户ID>/savedata`（PS4 兼容存档）下至少包含一个文件的标题目录。可以多选后 **备份所选存档**，或点击 **一键备份全部存档**。

- 每个存档会打包为一个标准 ZIP（DEFLATE 压缩，**不加密**），保留存档目录内的相对路径。压缩包上传到 `saves/<用户ID>/<savedata_prospero|savedata>/<Title ID>/`，命名为 `<TitleID>_<内容哈希前 16 位>_<上传时间 YYYYMMDD_HHMMSS>.zip`，例如 `PPSA10001_a1b2c3d4e5f60718_20260101_001234.zip`。时间来自主机本地时钟，用来区分同一内容的不同版本。
- **快速去重**：内容哈希直接放在压缩包名中；每次任务对每个存档目录只做一次 `PROPFIND` 目录列表，发现相同 `<TitleID>_<哈希>_*.zip` 就跳过，无需下载旧压缩包。上传前仍会实时流式读取并压缩存档，并在压缩时复核哈希，若文件在备份过程中被游戏改写会标记失败，不会上传不一致的压缩包。
- **保留份数**：在“备份设置 → 存档压缩与保留”中设置**每个存档最多保留份数**（默认 `5`，范围 `0–100`，`0` 表示不限制且不自动删除）。只统计该存档目录下符合上述命名格式的 `.zip` 压缩包。
  - 开启 **删除最早的存档前弹出确认提示**（默认开启）时，若上传新压缩包后会超出份数，网页会提示“某游戏存档即将超出限制”并列出最早要删除的压缩包名；选择“确定”才会在新压缩包上传成功后删除这些旧压缩包，选择“取消”则**保留全部旧存档并依然正常上传新存档**。确认提示 5 分钟未响应时按“取消”处理。
  - 关闭提示时，超出限制的旧压缩包会在新压缩包**上传成功后**自动删除最早的若干个。
  - 新压缩包上传失败时不会删除旧存档；若网盘已有相同内容而跳过上传，也不会触发清理。页面任务的“删除旧存档 N 个”和最终状态会报告删除结果。
- 任务卡在运行时显示实时上传速度（如 `1.8 MB/s`），同时显示进度、已传大小、跳过/失败数量；该速度来自当前 PUT 上传的进度回调。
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
| `/user/app/PSVL00001/sce_sys/param.json`、`icon0.png` | 媒体页网页磁贴的声明文件和图标 |
| `/data/ps5vault/` | PS5 Vault 数据目录（配置、日志、内置 HTTPS CA 等） |
| `/data/ps5vault/vault.conf` | 设置文件；凭据经过 URL 转义，但不加密 |
| `/data/ps5vault/games.tsv` | 可选：游戏显示名覆盖表（`Title ID<TAB>名称`） |
| `/data/ps5vault/PS5Vault-helper.elf` | 安装器释放的 helper 备份，可手动由 ELF 加载器运行 |
| `/data/pldmgr/payloads/local/ps5vault-helper/` | PLDMGR 本地载荷槽（`PS5Vault-helper.elf` + `meta.json`） |
| `/data/pldmgr/autoload.txt` | PLDMGR 开机自动加载列表；安装器会追加 `local/ps5vault-helper` |
| `/data/homebrew/PPSA99188` | 1.0/1.1 遗留原生目录；1.2.0 安装时自动删除 |
| `/data/ps5vault/logs/` | 安装器/helper 日志及页面设置中可查看的任务日志 |
| `/data/ps5vault/tmp/` | 存档 ZIP 压缩时的临时文件，上传或失败后自动清理 |
| `/user/av_contents/photo`、`/user/av_contents/video` | 截图与视频来源；程序只读取，删除操作除外 |
| `/user/av_contents/thumbnails` | 主机缩略图，包括 `13.x` 的 `.jxr.jxr`；删除采集项目时一并清理 |
| `/user/appmeta/<Title ID>/` | 游戏名称与图标来源 |
| `/user/home/<用户ID>/savedata_prospero`、`savedata` | 存档来源 |

## 已知限制

- **需要 helper 运行**：网页磁贴本身不包含后台服务。安装器检测到 PLDMGR 时会自动配置 `local/ps5vault-helper` 开机加载；若没有 PLDMGR 或自动加载未启用，PS5 重启后需再次手动运行 `PS5Vault-helper.elf`。
- **JXR 预览是转码而非原生显示**：PS5 浏览器不支持 JPEG XR，本程序将 `.jxr` 按 HDR PQ → Rec.709 → SDR 的管线映射后输出 JPEG（预览最大 2560 像素宽、缩略图 640 像素宽），极端高亮和色彩可能与主机 HDR 输出略有差异。原文件不受影响。
- **首次预览较慢**：每张 JXR 缩略图首次打开时需要主机现场解码，12 张截图在 13.60 上首次加载约需二十多秒；之后在 helper 本次运行期间会命中内存缓存（同一张图约 5–15 毫秒）。helper 重启后缓存清空。
- **不转码视频**：上传/发送的是原始文件。PS5 录制的 MP4 可正常备份和播放；`.webm` 可能无法被部分手机浏览器或 Telegram 客户端直接播放，Telegram 会将其作为文件发送。原版 Captures 的 WebM→MP4 转码功能已被移除。
- **存档仅备份**：只支持把 ZIP 压缩包备份到 WebDAV，不支持从网盘恢复到 PS5；存档 ZIP 不加密，请把网盘目录设置为受信位置。
- **删除不可恢复**：页面上的删除会直接从 PS5 文件系统移除文件；已上传到 WebDAV 或已发送到 Telegram 的副本不受影响。
- **WebDAV 去重规则不同**：照片按内容哈希（文件内容 SHA-256 前 16 位，写入文件名）跳过，不转码、不下载旧文件；视频按“同名 + 同大小”跳过；存档按压缩包名中的内容哈希跳过，不会下载旧压缩包。
- **存档保留清理不可撤销**：开启保留份数后，超出限制的旧 ZIP 可能在无提示或确认后被删除；保留份数为 `0` 可完全关闭自动清理。压缩包按文件名中的时间戳排序，若主机时钟严重错误，排序可能不符合实际上传先后。
- **Telegram 受 Bot API 限制**：超过当前 Bot API 上传上限的文件无法发送；JXR 会先转码，失败时不会回退发送原文件。
- **端口与服务**：网页管理器监听 `8090`（局域网），控制端口 `9095` 只监听本机回环地址。
- **升级 helper**：后台 helper 启动后不会自行退出。安装新版本前请先重启 PS5（或停止旧的 helper 进程），否则旧的 helper 会继续占用 `8090`，新的 helper 会直接退出，页面仍然由旧代码提供。1.2.0 安装完成后重启一次 PS5，PLDMGR 会从 `/data/pldmgr/payloads/local/ps5vault-helper/` 启动新版本。
- **自动验证范围**：项目在 GitHub Actions 中验证 PS5 ELF 编译和主机侧 API 端到端测试；核心的网页磁贴注册、真实 4K HDR JXR 截图显示已在 13.60 实机验证。你仍需要确认自己的破解环境能够运行自制 payload，并允许 helper 访问 `/data` 与采集目录。

## 从源码构建

GitHub Actions 会自动构建并产出 `PS5Vault.elf` 与 `PS5Vault-helper.elf`（见 Actions 页面的 Artifacts）。本地构建需要 Linux、clang/lld 18，以及带 libcurl、libjpeg、zlib 的 PS5 payload SDK。

### 1. 准备工具链

推荐使用 `ps5-payload-dev` 合集（内含 SDK、libcurl、OpenSSL、zlib、libjpeg 等）：

```sh
curl -L --fail -O https://github.com/ps5-payload-dev/pacbrew-repo/releases/download/v0.41.1/ps5-payload-dev.tar.gz
echo "E811BC2E4676C5BB7F80A8FE928D2985DCE599996A5CA6B54DA3E72699287887  ps5-payload-dev.tar.gz" | sha256sum -c -
sudo tar -xzf ps5-payload-dev.tar.gz -C /
export PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk
$PS5_PAYLOAD_SDK/bin/prospero-curl-config --version
```

如果自行组装工具链，请确保 `prospero-curl-config` 可以提供 libcurl 的编译与静态链接参数，并且 `prospero-clang` 能找到 `jpeglib.h`、`libjpeg.a`、`zlib.h` 与 `libz.a`。

### 2. 编译

```sh
git clone https://github.com/ssfly33/ps5-vault.git
cd ps5-vault
make -j"$(nproc)"
# 产物：
#   build/ps5/PS5Vault.elf           （安装器 + helper，内置网页磁贴文件）
#   build/ps5/PS5Vault-helper.elf    （单独 helper）
#   build/app/PSVL00001/sce_sys/     （param.json + icon0.png）
```

### 3. 主机侧测试

`VaultServer.cpp`、`SaveArchive.cpp` 和 `JxrDecode.cpp` 可以在 Linux 上脱离 PS5 编译，用标准 `libcurl`、`libjpeg`、`zlib` 和测试 shim 运行完整的 API 端到端测试（WebDAV 模拟、Telegram 模拟、JXR 缩略图/预览/发送、中文路径、照片哈希去重与旧备份兼容、视频去重、删除、ZIP 存档与保留确认、鉴权等）：

```sh
sudo apt-get install -y clang-18 libcurl4-openssl-dev libjpeg-dev zlib1g-dev python3
mkdir -p build/jxr
JXR=deps/jxrlib
JXR_FLAGS="-O2 -fPIC -w -D__ANSI__ -DDISABLE_PERF_MEASUREMENT -I$JXR -I$JXR/common/include -I$JXR/image/sys -I$JXR/jxrgluelib"
for src in image/sys/adapthuff.c image/sys/image.c image/sys/strcodec.c image/sys/strPredQuant.c \
  image/sys/strTransform.c image/sys/perfTimerANSI.c \
  image/decode/decode.c image/decode/postprocess.c image/decode/segdec.c image/decode/strdec.c \
  image/decode/strInvTransform.c image/decode/strPredQuantDec.c image/decode/JXRTranscode.c \
  image/encode/encode.c image/encode/segenc.c image/encode/strenc.c image/encode/strFwdTransform.c \
  image/encode/strPredQuantEnc.c jxrgluelib/JXRGlue.c jxrgluelib/JXRGlueJxr.c \
  jxrgluelib/JXRGluePFC.c jxrgluelib/JXRMeta.c; do
  clang-18 -std=c11 $JXR_FLAGS -c "$JXR/$src" -o "build/jxr/$(basename "${src%.c}").o"
done
clang-18 -c coreorbis/orbis-shims/titledb.S -o build/titledb.o
clang++-18 -std=c++17 -O1 -g -pthread -DVAULT_HOST_TEST \
  -DGENPLUS_PS5_VERSION='"1.4.0"' -D__ANSI__ -DDISABLE_PERF_MEASUREMENT \
  -Icoreorbis/include-orbis -Icoreorbis/orbis-shims -Itests \
  -I$JXR -I$JXR/common/include -I$JXR/image/sys -I$JXR/jxrgluelib \
  coreorbis/orbis-shims/VaultServer.cpp coreorbis/orbis-shims/SaveArchive.cpp coreorbis/orbis-shims/JxrDecode.cpp \
  tests/vault_host_shim.cpp tests/host_server.cpp build/titledb.o build/jxr/*.o \
  -lcurl -ljpeg -lz -lm -o build/vault_host_server
python3 tests/host_e2e_test.py
```

测试在临时目录中构造采集文件、存档、游戏图标和模拟服务，不会访问真实 PS5 文件或外部网络。

## 项目结构

| 路径 | 说明 |
| --- | --- |
| `coreorbis/orbis-shims/VaultServer.cpp` | HTTP 服务、WebDAV 客户端、Telegram 客户端、后台任务、扫描逻辑、JXR 预览缓存 |
| `coreorbis/orbis-shims/SaveArchive.*` | 通用文件 SHA-256、存档清单哈希、ZIP 打包（zlib DEFLATE，无加密）与压缩包时间戳 |
| `coreorbis/orbis-shims/JxrDecode.*` | jxrlib 封装、HDR→SDR 色调映射、JPEG 输出 |
| `coreorbis/orbis-shims/vault_page.inc` | 内置网页管理器（单文件 HTML/CSS/JS） |
| `deps/jxrlib/` | vendored jxrlib（New BSD，微软 JPEG XR 参考实现） |
| `deps/titledb/` | PS5 游戏标题库快照（MIT，来源 andshrew/PlayStation-Titles） |
| `coreorbis/orbis-shims/titledb.S` / `helper_data.S` | 嵌入游戏标题库与 helper-only ELF 的汇编数据 |
| `coreorbis/orbis-shims/ProsperoHelper.cpp` / `ProsperoJailbreak.*` | helper 服务与沙箱逃逸/端口通信 |
| `installer/installer_main.cpp`、`ProsperoInstall.*`、`install_data.cpp` | ELF 入口：写入并注册网页磁贴、部署 PLDMGR 自启 helper、清理旧目录，然后运行 helper |
| `app/sce_sys/param.json`、`icon0.png` | 网页磁贴声明与图标 |
| `tests/` | 主机侧 API 端到端测试、shim 与 JXR 测试夹具 |
| `docs/` | 图标、横幅与界面截图 |
| `.github/workflows/build.yml` | CI：主机测试、PS5 ELF 构建与产物上传 |

## 排查

- **媒体页没有 PS5 Vault 磁贴**：查看 `/data/ps5vault/logs/installer.log` 中是否有 `tile registration failed` 或 `AppInstallAll ->` 的错误码；确认 `/user/app/PSVL00001/sce_sys/param.json` 和 `icon0.png` 存在。尝试重启 PS5 后重新发送 `PS5Vault.elf`。
- **重启后磁贴能打开但网页全是旧数据/打不开**：网页磁贴只负责打开浏览器，后台 helper 必须正在运行。确认 `/data/pldmgr/autoload.txt` 包含 `local/ps5vault-helper`，并检查 `/data/pldmgr/payloads/local/ps5vault-helper/` 下 ELF 与 `meta.json` 存在；PLDMGR 的自动加载功能必须启用。也可以查看 `/data/ps5vault/logs/installer.log` 中 `helper autostart ready` 或 `helper setup failed`。没有 PLDMGR 时，重启后需手动发送 `PS5Vault-helper.elf`。
- **一张截图都看不到**：13.x 的截图位于 `/user/av_contents/photo/NPXS40087/<游戏 Title ID>/` 并且扩展名是 `.jxr`（缩略图是 `.jxr.jxr`），本版本已识别。仍看不到时查看 helper 日志中是否有扫描权限错误，并核对路径下确有 `.jxr` 文件。
- **JXR 预览显示失败**：接口会返回 HTTP 500，并在 helper 日志写入 `[vault] JXR preview failed for <path>: <reason>`；把日志内容与截图样本一并反馈。原件仍可下载和备份。
- **WebDAV 测试失败**：检查 URL 是否包含 `/dav`、中文路径是否能在 OpenList 后台访问、账号是否具有 WebDAV 写入权限、OpenList 服务是否可从 PS5 访问。自签 HTTPS 证书可尝试“忽略 TLS 证书校验”。
- **Telegram 测试或发送失败**：确认 Bot Token 正确、先与机器人建立会话、群组中已加入机器人、代理可用。错误信息会显示 Telegram API 的返回描述。
- **备份显示跳过但没有上传**：照片在远端已有内容哈希相同的文件（或旧命名对应文件）、视频在远端已有同名同大小文件、存档在远端已有哈希相同的压缩包时均属于预期跳过。照片内容改变时会自动以新哈希名上传，不会覆盖旧版本；如需重新完整上传，可更换网盘根目录，或在 OpenList 中删除对应远端文件。

## 致谢与许可

本项目基于 **[Captures for PS5](https://github.com/The7mirrors/ps5-captures)**，沿用了它的部分平台代码与构建思路；Captures 又基于 **[genplusgxPS5](https://github.com/MisterTemaki/genplusgxPS5)**、**[PS5SX2](https://github.com/Swordpdf/PS5SX2)** 与 **[ps5-native-app-boilerplate](https://github.com/blackbearreloaded)**。感谢 **[ps5-payload-dev SDK](https://github.com/ps5-payload-dev/sdk)** 与 **[pacbrew-repo](https://github.com/ps5-payload-dev/pacbrew-repo)** 提供的工具链及依赖库。纯网页磁贴的安装流程参考了 Payload Manager 与 PS5Upload 项目的做法。

- JPEG XR 解码使用 `deps/jxrlib`（微软 JPEG XR 参考实现，New BSD 许可，见 `deps/jxrlib/LICENSE.md`）。HDR 色调映射管线参考了 ps5upload 项目的开源实现。
- 游戏标题名称数据来自 [andshrew/PlayStation-Titles](https://github.com/andshrew/PlayStation-Titles)（MIT 许可），快照随仓库放在 `deps/titledb/`，保留原始 `LICENSE`。
- 整体项目以 **GNU General Public License v3.0 or later** 发布，详见 [LICENSE](LICENSE)；vendored 第三方组件与继承代码遵循其各自许可。
- 本项目不隶属于 Sony Interactive Entertainment，也未获其认可。“PlayStation”和“PS5”是 Sony Interactive Entertainment Inc. 的商标。使用风险自负。

---

<p align="center"><sub>PS5 Vault 1.4.0 · 本地运行，数据只发往你主动配置的 WebDAV 或 Telegram。</sub></p>
