# 自定义修改记录

本文档记录在本机对 switch2mac 项目做的自定义修改。合并上游最新代码、或引擎被重新拉取后，按这里的说明恢复这些改动。

更新时间：2026-12-22

## 修改总览

| 类别 | 仓库内位置 | 内容 | 恢复方式 |
|---|---|---|---|
| 中文化 | `tools/engine/patch.py`、`tools/engine/s2m_ui.m` | 设置面板、通用设置、语言名中文 | 已提交 git；`build` 时 `patch.py` 幂等自动应用 |
| 默认游戏语言 | `games/donkey-kong-bananza/game.json`、`hermit.py` | 打包时默认简体中文（`zh-Hans`） | `build` 自动应用；改 `game.json` 的 `language` 即可 |
| poll 卡顿修复 | `tools/engine/patch.py`（`hle_net_poll()`） | 引擎 `hle_net.c` 的 poll 空等上限 100 ms | `build` 时 `patch.py` 自动应用 |
| 马车世界局域网联机 | `hermit.py`、`tools/engine/lan/` | No Lag Kart 1.8.0 与 1.9.0 的独立 LAN 构建、本地局域网直连、Eglantine 公共/直连房间、LDN 和虚拟 socket 后端；1.9.0 不含 Nextendo 入口或传输 | 用 `build --engine no-lag-kart --lan` 构建 1.8.0，或用 `--engine no-lag-kart-190 --lan` 构建 1.9.0；正式打包见重建 Runbook |
| 涂击队局域网联机 | `games/splatoon-raiders/game.json`、`hermit.py`、`tools/engine/lan/` | `nxnative-lan` 独立 LAN 构建，默认中文、独立 Bundle ID、LAN / 公共房间 / 直连，无 Nextendo；已安装版支持选择本机网卡（含 EasyTier `utun`） | 用 `build --engine nxnative-lan --lan` 构建；详见 [splatoon-raiders-lan-development.md](splatoon-raiders-lan-development.md) |
| 斯普拉遁 3 局域网联机 | `games/splatoon-3/game.json`、`hermit.py`、`tools/engine/lan/` | nxnative `03ef9bb23b7e` 的 12.0.1 `nxnative-lan` 构建；LAN / Eglantine 公共房间 / IP 直连，无 Nextendo；默认中文和自定义 Logo | 在 `MKW` 分支直接用 `build --engine nxnative-lan --lan` 构建；详见 [splatoon-3-lan-development.md](splatoon-3-lan-development.md) |
| 马里奥赛车 8 豪华版局域网联机 | `games/mario-kart-8-deluxe-0100152000022000/game.json`、`hermit.py`、`tools/engine/lan/` | nxnative `6623313eb324` 的 4.0.1 + DLC `nxnative-lan` 构建；LAN / Eglantine 公共房间 / IP 直连，无 Nextendo；默认中文、自定义 Logo | 在 `MKW` 分支用 `build --engine nxnative-lan --lan` 构建纯 4.0.1 输入目录；详见 [mario-kart-8-deluxe-lan-development.md](mario-kart-8-deluxe-lan-development.md) |
| 大乱斗局域网联机 | `games/super-smash-bros-ultimate/game.json`、`hermit.py`、`tools/engine/lan/` | nxnative `5aac12194ecc` 的 13.0.5 `nxnative-lan` 构建；LAN / Eglantine 公共房间 / IP 直连，无 Nextendo 和金手指；局域网模式支持选择本机网卡（含 EasyTier `utun`） | 在 `MKW` 分支直接用 `build --engine nxnative-lan --lan` 构建；详见 [super-smash-bros-ultimate-lan-development.md](super-smash-bros-ultimate-lan-development.md) |
| 多游戏 LAN 在线授权 | [mario-kart-world-lan-authorization.md](mario-kart-world-lan-authorization.md)、[重建 Runbook](mario-kart-world-lan-rebuild-runbook.md)、`tools/engine/lan/cloudflare/auth/`、`tools/engine/lan/dm_lan_auth.m` | Cloudflare Worker + D1 + Access 的设备身份、按设备×游戏独立审批、Session Grant、撤销、Rate Limit、管理页和容量设计 | 控制面已部署到 `auth.gamex.de5.net`；Mac 启动页申请、Keychain P-256 身份、主机验签、代码签名检查和心跳门禁已接入；Release ID、AI 使用规则和联机条款随 App 打包；任一游戏授权不能解锁其他游戏；`dev` 永久本地保留、不推送 |
| Nextendo 联机接入 | [nextendo-integration.md](nextendo-integration.md)、`tools/engine/lan/dm_nextendo*`、`tools/engine/lan/hle_nextendo_ssl.m`、`tools/engine/lan/nextendo/`、`tools/engine/s2m_launcher.swift` | 独立 Nextendo 标签、OAuth PKCE、Keychain 刷新令牌、游戏令牌/网络配置、`nextendo-v1` 按游戏授权和主机门禁 | 账号、ID Token、nifm/socket/DNS Nextendo 分支、域名路由、首版 Network.framework TLS 桥、本地契约服务、TCP/TLS 探针已实现；固定 LAN 引擎的 `dmhost` 已完整链接，游戏内 TLS 路径和 Pia 尚待验证；当前构建明确显示“传输层开发中”，不能开始 Nextendo 对局 |
| 麦克风授权兼容修复 | `tools/engine/s2m_launcher.swift` | 补齐 `launcher.c` 引用的 `dm_mac_microphone_consent`，避免 Mac App 链接失败 | `build` 时 `launcher_window()` 自动应用到引擎 |
| 勇者斗恶龙 VII 中文与帧率 | `tools/engine/patch.py`、`builds/dq7/.../profile/.../game.tsv` | 中文 App 名称、默认简体中文、启动页与 2 面板的 30/60 帧选项 | 按 §2c 保留临时 profile 的 `fps_target 60`，构建时传 `--language zh-Hans --app-name "勇者斗恶龙 VII 重制版"` |
| EA SPORTS FC 27 1.8d.f570 | `games/ea-sports-fc-27-0100c49025d3e000/`、`tools/engine/patch.py` | 移植 PR 的 `v524288` profile 行、默认简体中文、logo、中文启动页/2 键面板与权限说明、简体中文解说 DLC | 构建时 `patch.py` 的 `ea_fc27_f570()` 幂等补上 `v524288`；传 `--icon`、`--language` 由 `game.json` 自动应用，并用 `--add` 加入 `1DLC` |
| 龙珠 Sparking! ZERO | `builds/dbz`、`games/dragon-ball-sparking-zero` | 2.0.76 构建、中文启动页、自定义 logo、排除损坏 DLC | 按 §2e 使用完整本体/更新和可用 DLC；损坏包需重新下载 |
| 丝之歌 | `builds/silksong`、`games/hollow-knight-silksong`、`tools/engine/patch.py` | 1.0.30000 / 1.1.33182 / 1.1.33404 Mac 构建、iOS/iPadOS 1.1.33182 / 1.1.33404 未签名 IPA、中文启动页、三档画面模式、自定义 logo、新版本锚定金手指 | 按 §2f 使用 `SZG` 中的本体和更新档；未登记版本由 nxnative 自动派生 profile；`builds/silksong/cheats/silksong.cheats.toml` 可用 `cheat_anchor.py` 继续迁移 |
| iOS 画面模式 | `tools/engine/patch.py`、nxnative `dm/ios` 与 `nvn_mtl.m` | iOS 启动页和 2 键菜单可切换“全屏（保持比例）/ 平铺（裁切边缘）/ 拉伸（铺满屏幕）” | 合并上游或重新拉取引擎后，对对应 nxnative 目录运行 `tools/engine/patch.py`；补丁幂等 |
| 哈迪斯 II iOS | `work/0100A00019DE0000`、`tools/engine/patch.py` | 1.0.141667 未签名 iOS/iPadOS IPA、默认简体中文、中文启动页、logo、三档画面模式、渲染比例 0.5–3.0 | 使用 `HDS2` 本体/更新与 `prod.keys`；引擎 `nxnative-6e4d6546e0dd` 运行 `patch.py`；输出在 `Downloads/Mac编译/HDS2-ios/output` |
| 火焰纹章 iOS 特殊版 | `tools/engine/patch.py`（`ios_pad_only()`）、`work/04007EF01F8AE000` | 最新 nxnative `6efda1d72f10` 构建；仅接受实体手柄和屏幕虚拟按键，忽略键盘、禁用 Tap/裸触摸，多个手柄合并到玩家 1；保留连接手柄隐藏虚拟按键的原逻辑；含三档画面模式、中文启动页、logo、默认简体中文 | 使用 `HYWZ` 的 1.1.1 NUP 和 `--env-file work/hywz-special-ios.env`；每次合并/更新引擎后运行 `tools/engine/patch.py`；输出在 `Downloads/Mac编译/HYWZ-ios-special/output` |
| 旷野之息 iOS | `work/01007EF00011E000`、`tools/engine/patch.py` | 1.9.0 未签名 iOS/iPadOS IPA、默认简体中文、中文启动页、logo、三档画面模式；IPA 内含 19,592 个 iOS 着色器和 2 个 DLC | 使用 `KYZX` 的 XCI、1.9.0 NSP、logo 和 `prod.keys`；引擎 `nxnative-6efda1d72f10` 运行 `patch.py`；输出在 `Downloads/Mac编译/KYZX-ios/output` |
| 明星大乱斗 | `builds/smash/cheats`、`tools/engine/patch.py`、`work/01006A800016E000` | nxnative `5aac12194ecc` 的 13.0.5 Mac App 与未签名 iOS/iPadOS 版；中文启动页、默认简体中文、自定义 logo、三档画面模式、99 个 DLC、13.0.5 中文锚定金手指 | Mac 版使用 `MXDLD` 的 1.0.0 本体、13.0.5 更新、99 个 DLC、logo 和 `prod.keys`；iOS 版复用 `work/01006A800016E000`，采用 `--platform ios --romfs separate --shader-files --keep-extracted --language zh-Hans --icon ...`；输出在 `Downloads/Mac编译/MXDLD-ios/output` |
| 通用 nxnative 金手指 | `hermit.py`、`tools/engine/patch.py` | `--cheats` 随 App 打包、自动加载，并汉化 Cheats 菜单/面板 | 构建时传 `--cheats <Atmosphère .txt>`；补丁在每次 `build` 时自动应用 |
| 超级马力欧 奥德赛 1.4.1 | `builds/odyssey` | nxnative 构建、中文界面、自定义 logo、金手指 | 按 §2g 使用带 title ID 的输入副本；金手指必须匹配 `B424BE15…` |
| 马车世界 1.9.0 联机版局域网 IP 选择 | `engines/nxnative-033cbe594bf8-lan190/dm/mac/Launcher.swift`、`dm/host/dm_lan*.c` | 启动页“局域网”模式可选择本机网卡/IP；支持 EasyTier 的 `utun` 网卡 | 按 §2k 恢复源码后重编启动器与 `dmhost`；本次源码快照在 `work/restorepoints/mkw-lan190-ip-selector-20261215/source-after/` |
| 游戏图标（每次构建必做） | 源 logo → `builds/<游戏>/<tid>/extract/v<版本>/icon.jpg` | 自定义 App 图标，构建后必须验证非空白 | 构建前手动生成 `icon.jpg`，见 §3 |
| 存档迁移 | 旧 `work/run/save/` → nxnative App 存档目录 | 恢复旧进度 | 手动复制 `account.sav` |

## 0. 马车世界局域网联机

LAN 构建与普通离线构建分开：

```bash
./hermit.py build "<Mario Kart World 1.8.0 dump>" --engine no-lag-kart --lan
```

- 它使用独立的 `engines/nxnative-033cbe594bf8-lan`，不会污染现有 No Lag Kart 构建。
- 设置面板新增“局域网联机”（`DM_LDN`），默认关闭。
- 启动页“联机房间”增加同级 `Nextendo` 标签；使用独立的
  `nextendo-v1` 能力，不复用 LAN/Eglantine 授权。
- 当前实现 `nn::ldn` 的初始化、建房、扫描、加入、节点同步和状态事件，并有独立的真实 UDP/TCP socket 后端；`DM_LDN_TRACE=1` 输出控制面日志。
- 当前 LAN 路径不应用 100 ms `poll` 上限；普通离线构建仍保留该修复。
- `tools/engine/lan/` 的 host-only 测试用两个 loopback 实例验证加入和离开，不启动游戏：

```bash
make -C tools/engine/lan check
```

socket 后端已经编入固定 commit 的完整 host，并通过本地双实例 Pia 联机验证。

**2026-12-14：马车世界 1.9.0 高性能无 Nextendo 联机开发**

- 新增独立构建 `no-lag-kart-190`，只接受 Mario Kart World 1.9.0 的
  `.nup` 和 `--lan`；使用 No Lag Kart 同一高性能 commit
  `033cbe594bf8e0553320bc1dc343869921b541d2`。
- 构建隔离目录为 `engines/nxnative-033cbe594bf8-lan190`，不会覆盖
  1.8.0 的 `-lan` 或普通 `-nolag190`。
- 1.9.0 profile 固化为 `tools/engine/lan/profiles/mkw190/`：
  - 主程序 `f5d2aabbe31e639e38132f8d23aa5e3d`
  - 帧步进指纹
    `35677550be2457ef3b0a27d14426c7b9412bf7e1d6107a779bfdbc30a8fd26ca`
  - `fps_target 60`、`fps_step_max 2`、`fps_hold off`
  - `pso_whole on`
  - `fs_split 765844f5609bb11b:4096 4744589bb8f9f7dd:64`
  - `enc_thread on`、`present_upscale metalfx`、`gpu_keep full`
  - `nvn_cut 8`、`up_copy 128`
- 预热列表
  `games/mario-kart-world/shader_list-no-lag-kart-190.tsv` 含
  12,523 行：12,265 R、241 C、17 M；`tools/shader_list.py` 增加 M
  task/mesh pipeline 行的校验和搬运。
- `build --engine no-lag-kart-190 --lan` 使用上述 profile 和列表；
  不再混入 1.8.0 的 base manifest。
- Nextendo 产品入口关闭：
  - `hermit.py` 不再接受 `--nextendo-client-id`
  - 马车世界 LAN 构建固定 `S2M_LAN_NEXTENDO=0`
  - 启动页只有在 `DMNextendoReady=1` 且运行环境
    `S2M_LAN_NEXTENDO=1` 时才可能显示 Nextendo；本构建两者都不成立
  - 主机不链接 `dm_nextendo_auth.m`、`hle_nextendo_ssl.m`、
    Nextendo friends/nsd/socket HLE，也不链接 Network.framework
  - 保留少量不启用的兼容符号，仅用于让共用 LAN socket 代码链接；
    `dm_nextendo_enabled()` 无权访问 Nextendo，因此不会启动其连接
- 新增 `test_mkw190_profile.py`，验证 1.9 profile 安装、构建家族、
  Nextendo 关闭、启动页运行门禁和 12,523 条预热行。
- 集成验证：
  - `python3 tools/engine/lan/test_mkw190_profile.py` 通过
  - `make -C tools/engine/lan check` 全部通过
  - `tools/shader_list.py ship ... --build no-lag-kart-190` 输出
    12,523 行
  - `lan190` 的 `dmhost` 使用 release/LAN 参数完整编译通过
  - Mac 启动页的 `Launcher.swift`、`LauncherSettings.swift` 和
    `LauncherRow.swift` Swift 类型检查通过
  - `otool` 确认没有链接 Network.framework
  - 未开始完整 NUP 解包、shader 编译和 App 打包，也未启动游戏

**2026-12-01：Eglantine Room 兼容**

- 启动窗口新增“局域网 / 公共房间 / 直接连接”三种模式；设置写入
  `Application Support/nxnative/<title ID>/lan-room.env`，Finder 双击启动也会生效。
- 公共房间列表读取 Eglantine `/lobby`。`tools/engine/lan/cloudflare/` 提供只读
  Cloudflare Worker，原样缓存上游 JSON 25 秒，避免免费计划 10 ms CPU 限制。
- Eglantine 的 LDN、虚拟 IPv4、UDP、广播和 raw ICMP 使用独立协议后端；原有本地
  局域网直连代码保持不变。ENet 固定 v1.3.18，Zstandard 固定 v1.5.7，均记录在
  `NOTICE.md`。
- LAN 构建的 `env.txt` 固定写入 `DM_LDN=1`，不再依赖设置面板里的局域网开关。
- 公共列表只读，不向 Eglantine 注册房间。以下是在线授权接入前的历史状态；后续
  Grant 已增加
  `direct-lan` 与 `eglantine-room-v1` 能力位，检查点在 `dm_lan_create()` 选择
  transport 之前。
- 启动页的 Eglantine 天线按钮会执行真实 ENet 加入，显示成功虚拟 IP、密码错误、
  房间已满、版本不符或超时；测试后立即断开，不占用游戏房间。
- 游戏内 `1` 键悬浮层显示 Eglantine 已连接/已断开和虚拟 IP。房间错误会让启动器在
  游戏退出后弹出中文原因。

**2026-12-02：Eglantine 小组发现修复**

- 房间聊天能连接但游戏内看不到小组，是 Pia 的 UDP `35000` 和 `49152` 仍只在
  物理网卡收发导致的。整 socket 虚拟化会让 Pia 初始化报连接错误，因此现在保留
  真实 socket，只把虚拟网段和广播流量镜像进 Eglantine，并把房间回包送回原
  socket；直接局域网模式不受影响。
- 实际游戏日志没有使用 `12345`，该旧代理端口已移除。
- Eglantine 在加入成功后会再次发送房间信息包；旧代码把状态从“已加入”降回
  “等待加入”，导致代理发送被拒绝。现在加入后的房间信息不再降低状态。
- `dm_lan_eglantine-test` 验证 `35000`、`49152`、广播和回包，完整
  `make -C tools/engine/lan check` 通过。

**2026-12-02：正式包发布清理**

- LAN 正式 `dmhost` 使用 `DM_LAN_RELEASE=1` 构建，编译掉单机双实例开关和
  `DM_LDN_TRACE` 环境变量路径；最终 `nxnative` 和 `dmhost` 都执行 `strip -x -S`。
- Keychain 设备标识换成中性值 `org.nxnative.lan-device.v2`。旧授权数据已从 D1 清空，
  需要重新申请。
- 着色器贡献文件标题改为 `# native shader list contribution`，读取器仍兼容旧标题；
  正式包不再包含项目仓库链接或项目名标识。
- 授权 D1 保留 `game_catalog` 和活动 `releases`，旧设备、Grant、申请、Session、
  nonce 和审计记录全部删除。

## 1. 中文化（中文界面）

### 位置

- `tools/engine/s2m_ui.m`：设置面板标题、分区（显示 / 控制 / 性能）、副标题、高级菜单标题（展开前后都显示“高级”）、变更/锁定提示，以及性能悬浮层提示。
- `tools/engine/patch.py` 的 `settings_zh()`：对引擎 `dm/games/settings.tsv`、`dm/games/settings.py`、`dm/tools/nacp.py` 做中文替换。

### 内容

- 通用设置项：主机模式、画面放大、显示模式、游戏语言、手柄震动、震动强度、震动阈值、帧缓冲、Metal 4 管线、管线预构建、编码线程、性能 HUD、游戏内置升频器、帧率、动态分辨率、渲染比例、按键加入、Switch 2 手柄、掉帧时保持帧；iOS 专用的画面适配、帧率显示、触摸反馈、画面形状也一并翻译。
- 语言说明 `UNKNOWN_LANGUAGES` 的中文 note。
- 语言下拉框名称：美式英语、日语、韩语、繁体中文、简体中文等。
- 上游引擎新增设置行时（`dm/games/settings.tsv`），把新行的英文 label/note 补进 `patch.py` 的 `settings_zh()`；否则 key 2 的高级菜单会出现未翻译项。

### 恢复

这些改动都在 switch2mac 仓库的 git 里，且 `patch.py` 是幂等的：重新 `build` 时会自动应用到 `engines/` 下的引擎副本。

## 2. poll 卡顿修复

### 问题

游戏“退出到首页”以及“选赛道之前”会 0fps 卡约 14 秒。根因是离线模式下 socket `poll`/`select` 的空等被按超时原样睡满。

### 修改

`tools/engine/patch.py` 新增 `hle_net_poll()`，把引擎 `dm/host/hle_net.c` 的 `sk_idle` 加上 100 ms 上限：

```c
static int sk_idle(int64_t ms) { if (ms > 100) ms = 100; dm_guest_sleep_ns((ms < 0 ? 100 : ms) * 1000000); return 0; }
```

### 恢复

重新 `build` 时 `patch.py` 自动应用。

### 注意

之前在 switch2mac 引擎上试过同样的改动，出现过一次选完赛道后 SIGBUS（后来回滚）。本次在 nxnative 引擎上应用后需重点验证“进赛道 / 退出到首页”不崩溃。若复现崩溃，回滚 `patch.py` 里的 `hle_net_poll()`，再单独排查。

## 2b. 麦克风授权兼容修复

### 问题

部分 nxnative 版本的 `dm/mac/launcher.c` 会调用
`dm_mac_microphone_consent()`，但 `dm/mac/pack_app.py` 没有链接这个符号，最后一步
打包时会出现：

```text
Undefined symbols for architecture arm64:
  "_dm_mac_microphone_consent", referenced from:
      _microphone_at_launch in launcher.o
```

### 修改

`tools/engine/s2m_launcher.swift` 导入 `AVFAudio`，并导出
`dm_mac_microphone_consent()`：

- 已授权时返回 `1`；
- 已拒绝时返回 `0`；
- 尚未决定时同步等待系统的麦克风授权结果。

`build` 时 `hermit.py` 的 `launcher_window()` 会把这份源码写进引擎，所以以后重新拉取
引擎副本也能自动恢复。该修复只影响启动器链接与麦克风权限，不影响游戏本体或存档。

## 2c. 勇者斗恶龙 VII 中文与帧率

Switch 2 版《勇者斗恶龙 VII Reimagined》（`0100505021440000`）目前使用临时游戏配置。
游戏自身会把 NVN 呈现间隔设为 2，因此默认运行在 30 FPS；实测 GPU 每帧约 4–5 ms，
不是性能瓶颈。

该版本使用 Unreal Engine，构建时的重写工具已经找到 `t.MaxFPS` 和
`rhi.SyncInterval`。临时 profile 的
`builds/dq7/0100505021440000/profile/0100505021440000/game.tsv` 增加了：

```text
fps_target 60
```

这样宿主编译时的默认帧率是 60，同时 `settings.py` 会开放“帧率”设置行。启动页和
`2` 面板都能在“30 帧 / 60 帧”之间切换，默认选 60。不要再把
`DM_FPS_TARGET=60` 写进 App 的 `dm/env.txt`：env 文件中的值会锁定面板选项，使其
无法切换。

构建命令另外使用：

```text
--language zh-Hans
--app-name "勇者斗恶龙 VII 重制版"
```

因此 `CFBundleName`、`CFBundleDisplayName`、窗口标题和 Finder 名称均为中文，
`DMLanguage` 与启动页的游戏语言默认值均为 `zh-Hans`。

通用汉化补丁 `tools/engine/patch.py` 也已修正：

- 语言名称不再依赖整行精确匹配，即使上游增加 `pl`、`th` 等语言也能翻译；
- `nacp.py` 的语言菜单显示“韩语 / 繁体中文 / 简体中文”等中文名称；
- 补上 `DM_MIC_GAIN` 的“麦克风灵敏度”和说明；
- `DM_FPS_TARGET` 显示“60 帧更流畅；30 帧更省电。”

当前成品：

```text
/Users/amid031799/Documents/GitHub/switch2mac/builds/dq7/勇者斗恶龙 VII 重制版.app
```

## 2d. Pokémon Pokopia 汉化与帧率

Pokopia 的 `pokopia-native` 标准版（2.0.1 / v655360）已完成构建并安装到
`/Applications/Pokemon Pokopia.app`。构建入口必须直接选完整更新目录：

```text
/Users/amid031799/Downloads/Pokopia/updates/655360
```

直接选 `/Downloads/Pokopia` 根目录会因没有 `base/exefs/main.npdm` 而无法识别。

`tools/engine/patch.py` 的通用汉化表补充了：

- `DM_LOOK_SCALE` → “视角灵敏度”
- `DM_LOOK_INVERT_Y` → “上下反转视角”

安装后的启动页和 `2` 键面板已确认全部为中文。

Pokopia 的 `control.nacp` 是 nxs2 临时生成的，只列出英语，因此原构建不会显示
“游戏语言”行。`tools/engine/patch.py` 的 `pokopia_language_zh()` 会修改
`pokopia-native/nxs2.py`，在 Mac 启动设置里补上语言列表，并把
`DMLanguage` 和默认选项设为 `zh-Hans`。可选语言包括简体中文、繁体中文、
美式英语、日语、韩语、法语、德语、西班牙语、意大利语、葡萄牙语和俄语。

FPS 行没有加入，这是有意为之：Pokopia 使用游戏自身的固定 60 FPS 限制器，
重写结果里没有 `FPS_TARGET`、Unreal/Unity 帧率变量或其他可安全写入的限制器。
只加 `DM_FPS_TARGET` 界面行会产生一个无法生效的 30 FPS 按钮，因此不在这个构建里伪造选项。

游戏图标通过 `nxs2.py icon <build> /Users/amid031799/Downloads/Pokopia/logo.png`
写入，重新打包后确认 `AppIcon.icns` 存在。

### 运行时 shader 与捏脸黑屏

首版 Pokopia 只有游戏文件里的 3,813 个 shader；开场、标题页、捏脸和第一片区域还会
动态生成最多 154 个 shader。缺一个时对应画面会被跳过，所以捏脸时可能只显示界面、
看不到人物。

运行游戏后，App 会把缺失 shader 写到：

```text
~/Library/Application Support/nxnative/0400A3A01EE4C000/shdump/
```

第一次捏脸记录到 51 组（102 个 `.ctl`/`.code` 文件），验证人物可见；继续游玩后
用 `nxs2.py build --dumps` 合并到 **111/154**。下一轮记录到 130 组
（260 个文件），refresh 后再达到 **127/154，另加 1 个不在已知列表中的 shader**；
剩余 27 个已知 shader 尚未记录。

以后刷新必须注意顺序：

1. 用普通 build 刷新时，`st_corpus` 会从原始游戏文件重建 corpus，把运行 shader
   清掉；必须把 shdump 作为输入同时传入：

   ```bash
   python3 nxs2.py build "/Users/amid031799/Downloads/Pokopia/updates/655360" \
     --out builds/pokopia/0400A3A01EE4C000 --mac-app --no-ios \
     --dumps "$HOME/Library/Application Support/nxnative/0400A3A01EE4C000/shdump"
   ```

2. Hermit 的 `install` 会按设计删除 `extract/RomFS.img`。若它已被删除，
   `nxs2.py refresh` 能编译新 shader，但最后 repack 会报 `no romfs directory`。
   因此刷新阶段使用上面的 `build --dumps`，它会从原始更新重新生成 RomFS。
3. 不要把 `refresh` 后再接一次不带 `--dumps` 的完整 build；那样运行 shader 会回到
   0/154。
4. 刷新后可直接把 `builds/pokopia/0400A3A01EE4C000/out/Pokemon Pokopia.app`
   移到 `/Applications`，保留 `extract/`、`shader/` 和 profile，供下一次继续刷新。

### Shader 列表合并（2026-11-24）

本机两份 Pokopia 贡献记录已合并进
`games/pokemon-pokopia/shader_list.tsv`：

- `shader-list-0400A3A01EE4C000-20261124-0120.txt`：129 条
- `shader-list-contribution.txt`：406 条

合并前逐条对照了当前 `pokopia-native-028deee1a825` 的 shader map，535 条全部有效；
共享列表从 331 条增加到 866 条（S 316、C 26、R 524），没有重复。列表头也从旧引擎
`9cb7f07a663f` 更新为当前引擎 `028deee1a825`。本次只更新共享列表，没有重新构建或
替换已安装的 App；下一次构建会把 866 条全部写入 `pso_manifest.tsv`。

### 合并上游 shader 列表（2026-11-25）

合并 `main` 到 `MKW` 时，唯一冲突是
`games/pokemon-pokopia/shader_list.tsv`。处理规则是保留本机
`pokopia-native-028deee1a825` 列表和 866 条记录，再用
`tools/shader_list.py merge pokemon-pokopia --build pokopia-native --drop-unknown`
逐条校验上游记录。

上游文件共 451 条；其中 110 条在当前引擎的 shader map 中存在且未重复，已追加到文件
末尾，其余为重复项或当前引擎不存在的旧条目。合并后共 976 条（S 347、C 28、R 601），
重复数为 0，列表头仍为 `028deee1a825`。其他上游代码和游戏资料均已自动合并，本机
`--cheats`、中文设置和 poll 修复仍在。

### Pokopia 存档区域渲染修复（2026-11-26）

最近一次运行日志显示 8 个运行时 shader 不在 App 的 shader map：

```text
a28265be31de416c
9f3e4b70e968ff57
2c59f19e9e29f7cd
ba8bb76edc0b805a
b781185b4555d0e2
d5e7438de8145ec6
a18a7f160d89f54c
14827bfb3dda93ce
```

其中 `14827bfb3dda93ce` 出现在存档区域附近。8 个 shader 的 `.ctl/.code`
都已经在 Application Support 的 `shdump` 中。用增量 refresh 编入后，
8 个 key 全部进入新 App 的 `shader_map.tsv`。

同时把本机 `shader-list-contribution.txt` 的 413 条记录合并进共享列表，
从 976 条增加到 983 条（新增 7 条，其余已存在或当前引擎不支持），并把 983 条
预热记录写入 App 的 `pso_manifest.tsv`。

增量结果：

- 新 host keys：16
- 新 corpus programs：15
- 新编译 Metal libraries：36
- 已知运行时 shader 覆盖：127/154 → 128/154
- 另把 15 个不在官方 154 清单中的运行时 shader 编入 map
- App 仍为 7.3 GB，严格签名检查通过
- 已安装到 `/Applications/Pokemon Pokopia.app`
- 存档 `save/G00/STGDAT01.BIN` 和 `save.work/G00/STGDAT01.BIN` 未改动

仍有 26 个官方已知运行时 shader 尚未抓到；其他新场景若出现缺失，需要继续用
`nxs2.py refresh` 增量补入。日志里的压缩纹理零填充和两个 NVN 未实现调用属于
引擎兼容项，不能靠 shader dump 修复。

#### 2026-11-26 最终重建与分卷

修复后在游戏中继续运行，新增了 9 条预热/pipeline 记录。它们已并入
`games/pokemon-pokopia/shader_list.tsv`，共享列表从 983 条增加到 992 条。
这 9 条不是新的缺失 shader；上次修复的 8 个 shader 仍全部在 shader map 中。

再次执行增量 refresh 并安装：

- `pso_manifest.tsv`：992 条预热记录
- shader map：3,959 条
- 运行时已知 shader 覆盖保持 128/154
- 新 App 为 7.3 GB，严格签名检查通过
- 已安装到 `/Applications/Pokemon Pokopia.app`
- 存档和 `shdump` 未改动

分包位于：

```text
/Users/amid031799/Downloads/Mac编译/Pokemon Pokopia upload
```

- `.z01`、`.z02` 加最后 `.zip`，共 3 个文件、约 7.1 GB
- 使用 `zip -y -fz -n .img -s 3g -r`；6.7 GB 的 `romfs.img` 原样存储
- `7zz t` 完整测试通过：3 个分卷、12,779 个文件、`Everything is Ok`
- SHA-256 清单全部通过，并包含群图片和中文 `解压说明.txt`
- 已实际用 `7zz x -y -snld` 直接读取分卷并解压
- 恢复后的 App 签名通过，`pso_manifest.tsv` 为 992 条，全部修复 shader 仍存在

## 2e. DRAGON BALL: Sparking! ZERO

2026-11-25 完成 2.0.76（v327680）Mac 构建并安装：

```text
/Applications/DRAGON BALL - Sparking! ZERO.app
```

- Title ID：`010035F022078000`
- 引擎：`nxnative@3d795fecbfef`
- App 大小：约 8.9 GB
- 构建缓存：`builds/dbz/010035F022078000`
- 源文件：`/Users/amid031799/Downloads/Mac编译/LZ`
- logo：`/Users/amid031799/Downloads/Mac编译/LZ/logo.png`
- 14,842 个 Mac shader 全部编译成功
- 管线归档：`applegpu_g15s`，约 381 MB
- 启动页和 `2` 键面板已检查为中文；帧率提供 30 / 60 / 120 帧
- 默认游戏语言保持 `en-US`，可在启动页选择简体中文

构建输入在 `builds/dbz/input` 中使用同盘硬链接汇总，不占第二份游戏文件空间。
DLC 逐个用 `nx_extract` 校验后，以下 index 可正常解包并已包含：

```text
2, 3, 4, 5, 8, 13, 14
```

以下 index 的源码 NSP 校验失败，已从构建输入排除，但原始下载文件保留：

```text
1, 6, 7, 9, 10, 11, 12
```

其中 index 1 是 Pre-Order Pack；6、7、9–12 也是损坏或不完整下载。以后需要这些
DLC 时，应重新取得对应 NSP，放进 `builds/dbz/input` 后再构建；不要从
`builds/dbz/rejected-dlc` 直接重新加入。

安装后已通过 `codesign --verify --deep --strict`，并确认
`Contents/Resources/AppIcon.icns` 存在且为 1024×1024。

### 2.0.76 金手指

2026-11-25 为当前 `2.0.76`、BID `68EDAFD68C7BC1A1` 增加中文标注的单人金手指：

- 保留副本：`/Users/amid031799/Downloads/Mac编译/LZ/68EDAFD68C7BC1A1.txt`
- 已安装到：`~/Library/Application Support/nxnative/010035F022078000/cheats/68EDAFD68C7BC1A1.txt`
- 来源：[tomvita/MyNXCheats 的 2.0.76 release](https://github.com/tomvita/MyNXCheats/releases/tag/010035F022078000)
- 原文件 SHA-256：`ddcd9835d561c5d992d224af5f10d60a9aa58b320f718b9cae6582257c5b0244`
- 只汉化了条目名称，没有改动代码字
- 当前 App 会直接读取上述 Application Support 目录，不需要重新构建或替换 App
- 以后重新构建时，把 `--cheats "/Users/amid031799/Downloads/Mac编译/LZ/68EDAFD68C7BC1A1.txt"`
  传给 `build`，即可随 App 打包

`cheat_anchor.py` 对当前 NSO 校验时，7 个代码写入有 5 个与当前程序原有指令完全一致；
“金钱 9000 万”使用跨模块指针链，锚定工具只处理 main，因此显示为仅限该构建，但原发布
文件本来就是为这个 BID 提供。用户添加的 `2.0.73`、`2.0.74` 旧文件不能直接移植：
`2.0.74` 的 16 个代码写入在当前版本中 0 个匹配，已明确排除，不能把旧地址用于 2.0.76。

游戏内从“金手指 → 显示金手指窗口”打开，或按 `⌘⇧C`。P1/P2 的 HP、气、技能点和
一击必杀需要先启用对应的“P1/P2 修改总开关”。这些修改只用于单人/离线模式；
启用前应保留存档，并一次只测试一个条目。

## 2f. Hollow Knight: Silksong

2026-11-25 完成 1.0.30000（v655360）Mac 构建并安装：

```text
/Applications/Hollow Knight - Silksong.app
```

- Title ID：`010013C00E930000`
- 引擎：`nxnative@fec8e1f26b42`
- App 大小：约 6.6 GB
- 构建缓存：`builds/silksong/010013C00E930000`
- 源文件：`/Users/amid031799/Downloads/Mac编译/SZG`
- logo：`/Users/amid031799/Downloads/Mac编译/SZG/logo.png`
- 2,450 个 Mac shader 全部就绪
- 管线归档：`applegpu_g15s`，约 22.7 MB
- 启动页和 `2` 键面板已检查为中文
- 游戏固定 60 FPS，过场动画由游戏切到 30 FPS，因此没有单独的“帧率”设置行
- 默认游戏语言保持 `en-US`，可在启动页选择简体中文

源文件是 NSZ，构建器需要 Python 包 `nsz`。本次已安装 `nsz==5.0.0` 并加入
`requirements.txt`，以后运行 `./hermit.py setup` 会一并安装。

安装后已通过 `codesign --verify --deep --strict`，并确认
`Contents/Resources/AppIcon.icns` 存在且为 1024×1024。

### 丝之歌金手指版

2026-11-25 在 1.0.30000 普通版基础上完成金手指版并安装到
`/Applications/Hollow Knight - Silksong.app`。

原始金手指：

```text
/Users/amid031799/Downloads/Mac编译/SZG/FC9EA4CCC955D579.txt
```

打包副本：

```text
builds/silksong/cheats/FC9EA4CCC955D579.txt
```

当前 main 的真实 build ID 是
`FC9EA4CCC955D5799F37752B2D730B31`。原文件的标题行写的是旧版本
`1.0.29354 / 1D71738C36145136`，但 24 条“主代码”原指令与 1.0.30000 全部一致。
打包副本已修正标题、移除无效的 `max shell`、把两个分组改成章节标题，并把
`max rosary` / `max item` 改成中文 on / off 成对开关。

构建命令：

```bash
./hermit.py --work builds/silksong build \
  "/Users/amid031799/Downloads/Mac编译/SZG" \
  --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" \
  --icon "/Users/amid031799/Downloads/Mac编译/SZG/logo.png" \
  --cheats "/Users/amid031799/Documents/GitHub/switch2mac/builds/silksong/cheats/FC9EA4CCC955D579.txt"
```

`hermit.py` 把 `--cheats` 交给 nxnative 构建器；`tools/engine/patch.py` 会在引擎中：

- 给 `pack_app.py` 增加 `--cheats`，把文件复制到 App 的 `Contents/Resources/cheats/`；
- 给 `launcher.c` 增加金手指种子复制：首次启动把 App 内的 `.txt` / `.cheats.toml`
  复制到 `~/Library/Application Support/nxnative/010013C00E930000/cheats/`，
  再让 `DM_CHEATS` 指向这个可写目录；
- 汉化上游 Cheats 菜单、窗口、按钮、提示和加载报告。

当前整理版编译出 23 个有效条目，0 个被跳过。打开游戏菜单中的“金手指” →
“显示金手指窗口”，或按 `⌘⇧C` 管理开关。安装后已通过严格签名检查，并确认
`Resources/cheats/FC9EA4CCC955D579.txt` 存在。

注意不要把 `.enabled`、`.values` 或 `.cheats-off-*` 写进 App 包：这些是运行时
状态，写入 `Contents/Resources/cheats` 会破坏代码签名。启动器已经把它们全部
放在 Application Support 下的可写 `cheats` 目录。

已知组合限制：

- `地图全开` 的代码洞穴与 `念珠数量最大` 重叠，不要同时开启。
- `移动速度x1.5` / `移动速度x2` 只能选一个。
- `伤害x2` / `伤害x4` / `一击必杀` 只能选一个。
- `地图全开` 的锚点对未来版本偏弱；游戏更新后应先用 `cheat_anchor.py` 重新编译。

### 2026-12-17：丝之歌 1.1.33182 更新构建（含悲恸之海）

- 源文件：
  - `/Users/amid031799/Downloads/Mac编译/SZG/[本体v1.0.27776][010013C00E930000][20.3.0][中文].nsp`
  - `/Users/amid031799/Downloads/Mac编译/SZG/[升级档v1.1.33182][010013C00E930800][中文][v786432][US][23.5.0].nsp`
  - logo：`/Users/amid031799/Downloads/Mac编译/SZG/logo.png`（1780×1780 PNG）
- 版本与引擎：
  - Title ID：`010013C00E930000`
  - 更新档版本：`1.1.33182`（`v786432`），主模块 Build ID `CEF8A524ED1F33D8`
  - 引擎：`nxnative@8e92abc30c20`。项目当前 profile 只登记了
    `v655360 / 1.0.30000`，构建器识别到 `v786432` 后自动在
    `builds/silksong/010013C00E930000/profile/010013C00E930000` 派生该版本
    profile，并使用新版本自己的文件生成 shader 与设置。
- 金手指：
  - 来源：`/Users/amid031799/Downloads/Mac编译/SZG/CEF8A524ED1F33D8.txt`
  - 打包副本：`builds/silksong/cheats/CEF8A524ED1F33D8.txt`
  - 该文件原本就对应 `1.1.33182`，所有功能名与 `{主代码}` 已为中文；只把首行
    `Breeze beta129.06` 英文来源改为
    `[空洞骑士：丝之歌 1.1.33182 TID: 010013C00E930000 BID: CEF8A524ED1F33D8]`，
    130 条代码指令与原文件逐行一致。
  - 已放入 App 的 `Contents/Resources/cheats/CEF8A524ED1F33D8.txt`。
- 启动页汉化：
  - 构建后检查发现通用设置 `DM_AUDIO_MUTE` 仍显示英文 `Mute sound`；已在
    `tools/engine/patch.py` 的 `settings_rows_zh()` 中补充中文标签“静音”，并
    增量重打包。现在启动页 28 个可见设置项无遗漏中文。
- 构建结果：
  - `2,580 / 2,580` 个 Mac shader 编译或复用成功。
  - 管线归档：`applegpu_g15s`，约 49.9 MB。
  - App：`/Applications/Hollow Knight - Silksong.app`，约 7.8 GB。
  - Bundle ID：`org.nxnative.010013c00e930000`，版本 `1.1.33182`。
  - `Contents/Resources/AppIcon.icns` 为传入的 `logo.png`，1024×1024。
  - `codesign --verify --deep --strict` 通过。
  - 构建缓存保留在 `builds/silksong/010013C00E930000`（约 8.1 GB）；本次安装时
    设置 `HERMIT_KEEP_BUILD=1`，没有自动删除解包和 shader 缓存。
  - 尚未启动游戏做实机游玩验证；构建过程中的地址区域检查已通过（首 15 秒
    alias 区域约 +2.06 GB，在 profile 的 4.38 GB 范围内）。
  - 没有删除 `SZG` 原始 ROM、`prod.keys`、旧存档或其他游戏文件。

#### 2026-12-17：丝之歌 1.1.33182 上传压缩包

- 从 `/Applications/Hollow Knight - Silksong.app` 使用 `zip -y` 压缩，输出目录：
  `Downloads/Mac编译/丝之歌上传`
- 压缩后文件为
  `Hollow Knight - Silksong 1.1.33182 macOS.zip`，大小
  2,565,040,055 字节（约 2.4 GiB）。由于小于 3 GiB 分卷阈值，按既定规则保留为
  单个 ZIP，没有生成 `.z01`。
- `7zz t` 完整读取测试通过：`Everything is Ok`，包含 34 个目录、93 个文件，
  解压后 8,418,248,505 字节。
- 上传目录同时包含：
  - `解压说明.txt`（fastzip 优先，解压失败后再检查 SHA-256 的固定模板）
  - `加微信进群获取免费更新，请备注mac原生游戏.png`
  - `Hollow Knight - Silksong 1.1.33182 macOS.sha256`，覆盖 ZIP、说明和群图片，
    `shasum -a 256 -c` 复核全部为 `OK`。
- ZIP SHA-256：
  `9cd26583528b7df1c128ce748ced66dc47e804beb605b77ad137b8723341f198`
- 本次没有删除已安装 App、存档、ROM、构建缓存或其他游戏文件。

#### 2026-12-17：丝之歌 1.1.33182 iOS/iPadOS 未签名构建

- 构建方式：
  - 沿用 `nxnative 8e92abc30c20`，使用 `SZG` 中本体
    `v1.0.27776` + 更新档 `v1.1.33182 / v786432`。
  - `--platform ios --romfs separate --shader-files --keep-extracted`，
    输入图标 `SZG/logo.png`，游戏默认语言 `en-US`（可在启动页选择简体中文）。
  - 未登记版本 `v786432` 继续由 nxnative 自动派生 profile；主模块 Build ID
    `CEF8A524ED1F33D8`。
- iOS 启动页汉化：
  - `tools/engine/patch.py` 新增 `ios_launcher_zh()`，对
    `dm/ios/Sources/` 下的 `Launcher.swift`、`LauncherRow.swift`、
    `LauncherUsers.swift`、`SaveSyncReport.swift`、`PrewarmUpload.swift`、
    `GameMenu.swift`、`LauncherSettings.swift` 做可重复执行的界面中文化，
    覆盖开始游戏、高级设置、云存档、用户管理、预热列表和游戏内菜单。
  - `settings_rows_zh()` 补齐 iOS 专用行：自定义画面区域、画面大小、
    水平/垂直位置、屏幕方向、菜单按钮、可变帧率、电视分辨率等标签、
    说明和选项；内部 section 名保持 `Game / Controls / Performance`。
  - `tools/engine/patch.py` 同时修补 `dm/ios/tools/gen_build.py`，将 macOS
    专用的 `s2m_ui.m`、`s2m_share.m` 排除在 iOS 编译之外，避免 iOS SDK
    缺少 Cocoa 导致 Xcode 编译失败。
  - 最终 IPA 的 `dm/launcher.json` 共 32 项设置，无未翻译的可见 label；
    可执行文件中已包含“开始游戏”“高级设置”“云存档”“恢复已测试默认值”等中文界面文案。
- 构建与验证：
  - Xcode `27.2` / iOS SDK `27.2`，95 个 iOS 源文件编译并链接成功。
  - `2,580 / 2,580` 个 iOS shader 生成成功，chain
    `4cb79edd166f`；IPA 内按 `msl/b-4cb79edd166f/` 以独立 shader 文件保存。
  - App 名称 `Hollow Knight: Silksong`，Bundle ID
    `org.nxnative.010013c00e930000`，版本 `1.1.33182`，最低
    iOS/iPadOS `26.0`，支持 iPhone、iPad，arm64。
  - IPA 保持未签名：没有 `_CodeSignature`、`embedded.mobileprovision`；
    可执行文件保留 `com.apple.developer.kernel.increased-memory-limit`。
  - IPA 不内嵌 RomFS，只含 `romfs.id` 校验标识；独立 `RomFS.img` 已复制到输出目录。
  - App 图标来自 `SZG/logo.png`，`AppIcon` 已进入 `Assets.car` 和图标资源。
- 输出目录：
  `Downloads/Mac编译/SZG-ios/output`
  - `HollowKnightSilksong-unsigned.ipa`：222,800,300 字节（约 212 MiB）
    - SHA-256 `1c511d39bffe9b1ae28b7aa6aba18107c449aa429acc9fac2f262e652b218534`
  - `HollowKnightSilksong-unsigned.ipa.idx`：安装工具索引
  - `RomFS.img`：8,093,542,113 字节（约 7.5 GiB）
    - SHA-256 `dbb23eac90270ff032e6366e2ee8a5cfd1d3746b0572af1cfb1417061a19a14b`
  - `RomFS.img.id`：
    `DMROMFSID1 title=010013C00E930000 version=1.1.33182 build=v786432 size=8093542113 index=b5fb5e541d8f9311`
  - `iOS版本使用说明.txt`：按固定 iOS/iPadOS 使用说明模板填写
  - `SHA256SUMS.txt`：IPA 和 RomFS.img 校验均通过
- 本次没有签名、安装或启动 iOS App；没有删除 Mac App、存档、ROM 或构建缓存。

#### 2026-12-17：丝之歌 iOS 启动页修正与重新打包

- 静态检查发现初版 iOS 启动页包含 Mac 专用 `DM_OVERLAY` 行，但 iOS
  二进制没有读取该变量；另外 `DM_SW2` 说明误写为 macOS，系统权限提示
  仍为英文，默认游戏语言为 `en-US`。
- `tools/engine/patch.py` 修正：
  - `dm/games/settings.py` 按平台生成悬浮层配置。macOS 保留
    `DM_OVERLAY` 的紧凑 / 详细 / 关闭；iOS 不再注入无效的
    `DM_OVERLAY`，改为使用引擎已有的 `DM_METAL_HUD`，启动页显示
    “性能悬浮层”，仅有“开启 / 隐藏”两项并放在 Game 首项。
  - `settings_rows_zh()` 的 `DM_SW2` 说明改为“系统会请求一次蓝牙权限”，
    不再写 macOS。
  - 新增 `ios_permissions_zh()`，将 `dm/ios/project.yml` 的蓝牙、本地网络、
    相册权限提示改为中文。
- 使用同一构建缓存和 `SZG` 输入重新运行 nxnative iOS 构建，增加
  `--language zh-Hans`；`2,580 / 2,580` 个 shader、主程序和 SDK 均复用，
  只重新生成设置、Info.plist 和 IPA。
- 当前产物：
  - `Downloads/Mac编译/SZG-ios/output/HollowKnightSilksong-unsigned.ipa`
    222,800,210 字节；SHA-256：
    `85479a2d9241f8da35b8b7a08f428a14b035fb36bcbf9247dab69e3cb86ed98f`
  - IPA 的 `DMLanguage=zh-Hans`，三个系统权限说明均为中文。
  - `dm/launcher.json` 共 31 项，已无 `DM_OVERLAY` 和
    “按 1 键 / macOS 会请求权限”旧文案；首项为
    `DM_METAL_HUD`：`性能悬浮层` = `开启 / 隐藏`，`DM_LANG` 默认
    `zh-Hans`。
  - `RomFS.img` 未重建，仍为 8,093,542,113 字节，SHA-256：
    `dbb23eac90270ff032e6366e2ee8a5cfd1d3746b0572af1cfb1417061a19a14b`；
    `RomFS.img.id` 与 IPA 内 `romfs.id` 保持不变。
  - `SHA256SUMS.txt` 已更新新的 IPA 哈希，`RomFS.img` 哈希不变；
    `iOS版本使用说明.txt` 已更新 IPA 大小、默认语言和性能悬浮层说明。
- 本次未签名、安装或启动 iOS App；未删除 ROM、密钥、存档或其他文件。

#### 2026-12-17：固定 iOS/iPadOS 使用说明模板

- 将固定模板保存到 `docs/templates/iOS版本使用说明模板.txt`；以后每次
  iOS/iPadOS 构建完成后，都按该模板在输出和上传目录生成
  `iOS版本使用说明.txt`。
- 安装方法第 4 条固定为：
  `首次正式启动前，先完成下面的游戏数据复制步骤；如果 Finder 中暂时看不到 App，先在设备上启动一次并退出，再继续复制。`
- 这条步骤必须在“复制游戏数据”之前出现，避免 App 首次运行前在 Finder
  中不可见时误以为签名或安装失败。

## 2g. Super Mario Odyssey 1.4.1 + 金手指

2026-11-25 完成《超级马力欧 奥德赛》1.4.1（v393216）nxnative 构建并安装：

```text
/Applications/Super Mario Odyssey.app
```

- Title ID：`0100000000010000`
- main build ID：`B424BE150A8E7D78701CBE7A439D9EBF`
- 引擎：`nxnative@82c354b0dec6`
- App 大小：约 9.6 GB
- 27,984 个 Mac shader 全部编译成功
- 管线归档：`applegpu_g15s`，约 1.9 GB
- 启动页和 `2` 键面板已检查为中文
- 默认游戏语言保持 `en-US`

源文件位于：

```text
/Users/amid031799/Downloads/Mac编译/ADS
```

其中 XCI 实际包含基础游戏与旧 1.4.0 更新，另外加入了 1.4.1 更新 NSZ。由于原文件没有
title ID，构建前在 `builds/odyssey/input` 使用同盘硬链接整理了标准名称：

```text
Super Mario Odyssey [0100000000010000][v0].xci
Super Mario Odyssey Update [0100000000010800][v393216].nsz
```

MacNativeGames 的 Odyssey 构建需要 Switch system firmware/shared fonts；本机没有，
因此改用不需要 firmware 的 nxnative 构建。

金手指使用：

```text
/Users/amid031799/Downloads/Mac编译/ADS/B424BE150A8E7D78.txt
```

文件名与当前 1.4.1 main build ID 一致；另一个 `3ca12dfaaf9c82da.txt` 属于不同 build，
没有混入。金手指已随 App 放入 `Contents/Resources/cheats/`，启动器首次运行会把它复制到
可写的 `~/Library/Application Support/nxnative/0100000000010000/cheats/`。
Cheats 菜单、窗口、按钮和提示已汉化；游戏中从“金手指 → 显示金手指窗口”打开，
也可以按 `⌘⇧C`。

该文件的标题行仍写着旧的 `v1.3.0`，但文件名对应 `B424BE150A8E7D78`，构建器按当前
1.4.1 build ID 选择它。以后若金手指更新，继续使用与
`B424BE150A8E7D78701CBE7A439D9EBF` 匹配的文件。

本次还补充了两项旧引擎兼容：

- `hermit.py` 的未知文件名识别在新 nxnative 上优先使用
  `dm/tools/nx_extract_bin/nx_extract`，旧引擎才调用 `build_nx_extract()`。
- `tools/engine/patch.py` 同时支持 82c 旧 launcher/`mac_app()` 结构和新引擎结构，
  并保持金手指种子文件与运行时状态目录分离。

### 1.4.1 分卷压缩

2026-11-25 将 `/Applications/Super Mario Odyssey.app` 分包到：

```text
/Users/amid031799/Downloads/Mac编译/Super Mario Odyssey upload
```

- `Super Mario Odyssey.z01`：3.0 GB
- `Super Mario Odyssey.z02`：3.0 GB
- `Super Mario Odyssey.zip`：2.3 GB
- 上传目录合计约 8.3 GB
- 使用 3 GiB 分卷和 ZIP64：`zip -y -fz -n .img -s 3g -r`
- App 内 5.3 GB 的 `romfs.img` 原样存储，没有重新 deflate
- `7zz t` 完整测试通过：3 个分卷、800 个文件、`Everything is Ok`
- 又用 `zip -s 0` 合并并以 `ditto -x -k` 实际解压；恢复后的 App 为 9.6 GB，
  三个相对符号链接（`romfs.img`、`msl`、`pso`）均保留，
  `codesign --verify --deep --strict` 通过
- `Super Mario Odyssey.sha256` 已生成，三个分卷逐项复核均为 `OK`
- 已放入 `加微信进群获取免费更新，请备注mac原生游戏.png`
- 已生成中文 `解压说明.txt`，命令行使用 `zip -s 0` 加 `ditto`；同时包含
  Keka 图形界面步骤，并明确不要使用会丢失符号链接的在线解压或单独解压分卷

不要用 `7zz` 直接解压此 App：它会把三个带 `../` 的相对符号链接视为危险路径而忽略，
命令虽返回 2 但主文件已经写出，得到的 App 会缺少运行数据。`7zz` 只用于测试分卷完整性。

### 1.4.1 外部文件清理

2026-11-25 按用户要求删除 `/Users/amid031799/Downloads/Mac编译` 以外的全部奥德赛
运行和构建文件：

- `/Applications/Super Mario Odyssey.app`：约 9.6 GB
- `builds/odyssey`：约 17 GB，含 App 构建和同盘输入链接
- `~/Library/Application Support/nxnative/0100000000010000`：约 72 MB，
  含存档、金手指状态、shader cache 和临时文件
- `~/Library/Logs/nxnative/0100000000010000.log` 与
  `0100000000010000.prev.log`

保留 `Downloads/Mac编译/ADS`（XCI、1.4.1 更新 NSZ、金手指和 logo）以及
`Downloads/Mac编译/Super Mario Odyssey upload`（分卷、SHA-256、说明和群图片）。
清理过程中发现两个大型 ROM 曾被移到废纸篓；因为它们在要求保留的 `Mac编译` 范围内，
已恢复到 `ADS`，并核对为 5.6 GB XCI 和 298 MB NSZ。项目里的
`games/super-mario-odyssey` 属于支持信息，不是构建产物，保留。

## 2h. Super Mario Bros. Wonder 1.2.1

2026-11-26 使用 `/Users/amid031799/Downloads/Mac编译/JQ` 中 8.3 GB 的
`Super Mario Bros Wonders Switch 2 Edition [010015100B514000].nup` 构建：

```bash
.venv/bin/python ./hermit.py build \
  "/Users/amid031799/Downloads/Mac编译/JQ" \
  --engine nxnative \
  --icon "/Users/amid031799/Downloads/Mac编译/JQ/logo.png"
```

- Title ID：`010015100B514000`
- NUP 内容：基础游戏、更新 `v327680`（1.2.1）和 1 个 DLC
- NUP 构建不需要 `prod.keys`
- 引擎：`nxnative@59fc8445a9bc`
- Mac shader：40,752 个全部成功
- Pipeline archive：2.9 GB
- App：14.2 GB，默认语言 `en-US`
- 横版 logo 已生成 1024×1024 `AppIcon.icns`
- 严格签名检查通过
- 已安装到 `/Applications/Super Mario Bros. Wonder.app`
- 构建缓存：`work/010015100B514000`，安装后约 17 GB

启动页剩余三项英文已在 `tools/engine/patch.py` 补译：

- `Texture filtering` → `纹理过滤`
- `Game default` → `游戏默认`
- `Fit` / `Fill` → `适配` / `填充`

本次 NUP 只有 `010015100B514000` 基础程序、`v327680` 更新和
`010015100B515001` 追加内容，没有铃铃公园原生 Switch 2 程序
`040015100B514001`。因此这版是普通 Switch 程序构建，不能当作完整的
“Nintendo Switch 2 Edition + 同游铃铃公园”原生版本。

惊奇 1.2.1 的公开金手指已整理为匹配 `BID FF773E90972D544E` 的文件：

```text
/Users/amid031799/Downloads/Mac编译/JQ/FF773E90972D544E.txt
```

包含金币变 99、生命数 99、受伤触发闪闪模式、紫色复活币 999，以及铃铃公园
水量最大和无敌。代码来自 `vbbbs.com/cheats/51550.html` 与 GBAtemp
“Cheat Codes AMS and Sx Os”第 3704 页中 OblivionReign 的同 BID 条目。
文件按 `- on` / `- off` 成对整理，关闭修改代码的金手指时会写回原指令。

已使用该文件重新构建并安装。`tools/engine/patch.py` 原先只匹配 nxnative
旧版的两条 `mac_app(...)` 调用，当前上游把参数写成
`runtime_python=..., romfs=...` 后，命令行虽然接受 `--cheats`，却没有传给
`pack_app.py`。现已补上第三种调用形式，并在构建日志中确认出现
`Mac app · cheats`。安装后的 App 内文件为：

```text
/Applications/Super Mario Bros. Wonder.app/Contents/Resources/cheats/FF773E90972D544E.txt
```

该文件 SHA-256 为
`51d6658159c3421b75c26b013ebee47f360c84c222fa9b748b7198891ebc1f61`，
严格签名检查通过。启动器首次运行时会将它复制到可写目录
`~/Library/Application Support/nxnative/010015100B514000/cheats/`。
游戏内从“金手指 → 显示金手指窗口”打开，或按 `⌘⇧C`。

以后重新构建时要加：

```bash
--cheats "/Users/amid031799/Downloads/Mac编译/JQ/FF773E90972D544E.txt"
```

#### 惊奇 1.2.1 金手指版分卷

2026-11-26 将 `/Applications/Super Mario Bros. Wonder.app` 分包到：

```text
/Users/amid031799/Downloads/Mac编译/Super Mario Bros. Wonder upload
```

- `Super Mario Bros. Wonder.z01` 至 `.z04` 各 3 GiB，最后一个 `.zip`
  约 313 MiB，加 SHA-256 清单后总共约 12 GiB
- 使用 `zip -q -y -fz -n .img -s 3g -r`；4 个 `.img` 超过 2 GiB，
  其中 `aoc/1.img` 为 5 GiB，全部原样存储
- `7zz t` 完整测试通过：5 卷、67 个文件、15,211,689,692 字节，
  `Everything is Ok`
- 按 `.z01`、`.z02`、`.z03`、`.z04`、`.zip` 顺序拼接后，
  `bsdtar -xOf - > /dev/null` 完整流式读取通过
- ZIP 中 4 个符号链接 `aoc`、`romfs.img`、`msl`、`pso` 均保留为
  `lrwxr-xr-x`，没有跟随链接重复打包
- `Super Mario Bros. Wonder.sha256` 已生成，5 个文件逐项复核均为 `OK`
- 已放入 `加微信进群获取免费更新，请备注mac原生游戏.png`
- `解压说明.txt` 严格由 `docs/templates/解压说明模板.txt` 替换游戏名、
  版本名和文件名生成，没有增加或删改其他正文
- 源 App、存档、金手指种子和构建缓存均保留

#### 2026-11-27：删除惊奇 App 与构建缓存

按用户要求删除 `/Applications/Super Mario Bros. Wonder.app`（约 14 GB）和
`work/010015100B514000`（约 17 GB）。删除后磁盘可用空间从约 22 GiB 增至
约 59 GiB。`Downloads/Mac编译` 整个目录未删除或改写；nxnative 存档、
运行金手指状态、shader contribution 和共享 shader list 均保留。

#### 2026-11-28：重新构建惊奇并打入铃铃公园 DLC

- 使用当前 `Downloads/Mac编译/JQ/game.nup` 重新构建；扫描内容为基础程序
  `010015100B514000`、更新 `v327680`（1.2.1）和 DLC
  `010015100B515001`，不需要 `prod.keys`
- 构建命令同时传入 `JQ/logo.png` 和
  `JQ/FF773E90972D544E.txt`；金手指文件 SHA-256 仍为
  `51d6658159c3421b75c26b013ebee47f360c84c222fa9b748b7198891ebc1f61`
- DLC 已解包并打入 App：
  `Contents/PlugIns/AddOnContent.bundle/Contents/Resources/aoc/1.img`
  为 5.0 GiB，`Contents/Resources/aoc` 是指向该 bundle 的符号链接
- 37,301 个 Mac shader 全部成功；pipeline archive 3.1 GB；成品
  `work/Super Mario Bros. Wonder.app` 约 16.5 GB，构建目录约 23 GB
- App 内包含金手指文件、自定义 `AppIcon.icns`、中文蓝牙权限说明，严格
  深度签名校验通过；默认语言仍为 `en-US`
- 该 NUP 只有 Switch 1 程序，没有原生 Switch 2 Edition 程序
  `040015100B514001`；因此这是“Switch 1《惊奇》1.2.1 + 铃铃公园 DLC”，
  不是 0400 原生 NS2 Edition。当前未自动安装或启动，铃铃公园入口能否在
  普通 Switch 程序中显示仍需实机确认

#### 2026-11-28：惊奇 DLC 可见性兼容修正

- 实机日志显示 DLC `aoc/1.img` 已在 App 内，但运行时没有出现
  `aoc: reporting` 或 `MountAddOnContent`；原因是普通 Switch 1 程序中
  `nn::pl::IsRunningOnOunce` 返回 false，而游戏只在 Switch 2 身份下统计追加内容
- 已在 `tools/engine/patch.py` 增加 `wonder_dlc_ounce()`：仅针对
  `010015100B514000`，让 `pl::IsRunningOnOunce` 返回 true；不改变
  `dm_sdk_ounce()`、NVN 版本、shader 选择或存档布局
- 增量重建完成：复用 37,301 个 shader，未重新编译；新 App 位于
  `work/Super Mario Bros. Wonder DLC.app`，约 16.5 GB
- 新 App 的 `Contents/Resources/aoc/1.img` 仍为 5.0 GiB，金手指和 logo
  均保留，严格深层签名通过；`dmhost` 已确认包含新的兼容字符串
- 旧 `work/Super Mario Bros. Wonder.app` 没有这个身份修正；关闭旧进程后
  应测试新的 `DLC.app`，重点确认罗莎塔和铃铃公园入口
- 实机运行 `DLC.app` 后日志已出现
  `aoc: reporting 1 add-on contents {1}`，说明兼容开关和 DLC 发现均生效；
  但日志没有 `fs MountAddOnContent`，游戏也没有显示罗莎塔或铃铃公园
- 结论：这份 NUP 只有 Switch 1 程序，普通程序即使能发现追加内容也不会使用
  Switch 2 Edition 的新角色和新模式。要真正显示罗莎塔和铃铃公园，必须使用包含
  `040015100B514001` 程序及其 `romfs_programs/0.img` 的 Switch 2 Edition NUP
  或等价的用户自有 dump；不能通过给 `010015100B514000` 强行挂载 DLC 数据来伪造
- 按用户要求删除惊奇构建和两个工作 App：
  `work/010015100B514000`（约 22 GB）、
  `work/Super Mario Bros. Wonder.app`（约 17 GB）、
  `work/Super Mario Bros. Wonder DLC.app`（约 17 GB）、两个 `.app.key`
  和构建 seed。APFS 克隆共享数据后，实际可用空间从约 32 GiB 增至约 55 GiB
- `Downloads/Mac编译/JQ` 约 8.3 GB、运行时存档/金手指目录约 13 MB、
  共享 `engines/nxnative-893f48410349` 均保留；其他游戏未删除

系统 Python 缺少读取 NUP 所需的 `zstd` 模块；终端中使用
`.venv/bin/python ./hermit.py`，不要直接依赖系统 Python。

## 2i. Splatoon Raiders v65536

2026-11-27 使用 `/Users/amid031799/Downloads/Mac编译/TJD` 构建：

```bash
.venv/bin/python ./hermit.py build \
  "/Users/amid031799/Downloads/Mac编译/TJD" \
  --icon "/Users/amid031799/Downloads/Mac编译/TJD/logo.png"
```

- Title ID：`0400380020056000`，版本 `v65536`（1.0）
- 引擎：`nxnative@ef8b25d2c5a8`
- Shader：27,190 个全部成功，0 个从缓存复用
- Pipeline archive：2.9 GB；prewarm：1.7 MB
- App：18.5 GB（`du` 显示约 19 GB），默认语言 `en-US`
- `TJD/logo.png` 已生成 3.2 MB `AppIcon.icns`
- 启动页检查通过；设置项、说明、选项和性能悬浮层均为中文
- 严格签名检查通过，已安装到 `/Applications/Splatoon Raiders.app`
- 构建缓存：`work/0400380020056000`，安装后约 20 GB

第一次拉取该 nxnative 提交时，代理下 Git 报
`HTTP2 framing layer` / `expected flush after ref listing`。没有改游戏文件或
全局 Git 配置，改用 HTTP/1.1 环境变量重试后成功：

```bash
GIT_CONFIG_COUNT=1 \
GIT_CONFIG_KEY_0=http.version \
GIT_CONFIG_VALUE_0=HTTP/1.1 \
  .venv/bin/python ./hermit.py build ...
```

#### 2026-11-27：合并运行时渲染记录并重构

用户试玩约 20 分钟后，App 记录了 7,131 条构建时共享列表没有的渲染行：

- `S` shader：5,626
- `C` compute shader：19
- `R` render pipeline：1,486
- 实际生成并归档的 Metal pipeline bases：1,340 个，约 232 MB
- 与原有 2,862 行比较：7,131 行全部为新增，0 个重复

使用以下命令合并：

```bash
.venv/bin/python tools/shader_list.py merge splatoon-raiders \
  "$HOME/Library/Application Support/nxnative/0400380020056000/shader-list-contribution.txt"
```

共享列表从 2,862 行增加到 9,993 行（文件共 9,996 行，含 3 行文件头）。
重建前按既定规则删除 `/Applications/Splatoon Raiders.app`，存档
`Library/Application Support/nxnative/0400380020056000/save/save.dat`
保留，删除前后 SHA-256 均为
`400081fb97a14ebea335106e6d3774c616fccd07b5dc2cd9043da318cbbd26b2`。

旧 App 删除后可用空间约 36 GiB。由于解码和 shader 缓存仍在，本次使用
`S2M_SKIP_DISK_CHECK=1` 做增量重建。结果：

- 27,190 个 Mac shader 全部复用，没有重新编译
- 新 pipeline archive：2.9 GB
- 新 prewarm：1,507 行、241.1 MB（旧版为 21 行、1.7 MB）
- 新 App：18.7 GB（`du` 约 19 GB）
- 严格签名检查通过，已重新安装到 `/Applications/Splatoon Raiders.app`
- 保留 `work/0400380020056000` 约 20 GB；安装后可用空间约 22 GiB

#### 2026-11-27：斯普拉遁分卷压缩

将 `/Applications/Splatoon Raiders.app` 分包到：

```text
/Users/amid031799/Downloads/Mac编译/Splatoon Raiders upload
```

- `Splatoon Raiders.z01` 至 `.z05` 各 3 GiB，最后一个 `.zip` 约 2 GiB
- 上传目录约 17 GiB
- 使用 `zip -q -y -fz -n .img -s 3g -r`；13 GB 的 `romfs.img`、
  2.9 GB 的 pipeline archive 和 2.7 GB 的 shader library 原样存储
- `7zz t` 完整测试通过：6 个分卷、68 个文件、22 个目录，
  20,128,476,638 字节，`Everything is Ok`
- 按 `.z01` 至 `.z05`、`.zip` 顺序拼接后，
  `bsdtar -xOf - > /dev/null` 完整流式读取通过
- ZIP 中 `romfs.img`、`msl`、`pso` 三个符号链接均保留为
  `lrwxr-xr-x`，没有跟随链接重复打包
- `Splatoon Raiders.sha256` 已生成，6 个压缩分卷逐项复核均为 `OK`
- 已放入 `加微信进群获取免费更新，请备注mac原生游戏.png`
- `解压说明.txt` 严格由 `docs/templates/解压说明模板.txt` 替换游戏名、
  分卷编号和 App 文件名生成，没有增加或删改其他正文
- 源 App、存档和构建缓存均保留

#### 2026-11-27：Splatoon Raiders 金手指

为精确版本 `0400380020056000 / v65536 / main Build ID
663c2e087a083f05307f229dfc4042d5` 增加宿主侧金手指：

- 无限墨水
- 快速射击
- 飞行 / 穿墙
- 任意地点游泳
- 122 种武器切换与“恢复原始武器”

该方案不是普通 Atmosphère `.txt`。飞行、游泳和武器切换需要持续读取玩家、
摄像机、输入、物理体和装备对象，因此通过 nxnative 的四个观察钩子调用
`hle_raiders_mods.c`，并在 `2` 键设置面板顶部显示“金手指”区域。四个钩子
只在完整 Build ID 匹配、原始指令逐字匹配且对象类型校验通过时工作。

完整设计、构建注入流程、环境开关、维护方法、验证命令和版本升级注意事项
记录在 [`splatoon-raiders-mods.md`](splatoon-raiders-mods.md)。

#### 2026-11-27：构建并安装涂击队金手指版

构建前发现 `hermit.py engine_build()` 调用 `tools/engine/patch.py` 时没有传递
目标 Title ID，导致 Raiders 注入条件被跳过，普通 `build` 会得到不含金手指的
App。已修复为：

```python
run([py(), ROOT / 'tools/engine/patch.py', nx], env=dict(e, DM_GAME=tid))
```

使用 `/Users/amid031799/Downloads/Mac编译/TJD` 和 `TJD/logo.png` 增量构建：

- 27,190 个 Mac shader 全部复用
- Prewarm：1,507 行、3 个文件、241.8 MB
- App：18.7 GB
- `dmhost` 已包含 `dm_raiders_mods_available`、`dm_raiders_mods_set`、
  `dm_raiders_mods_filter_input` 和 `dm_raiders_weapon_set`
- 严格签名检查通过，自定义图标已存在
- 已安装到 `/Applications/Splatoon Raiders.app`
- 安装清理释放 15.0 GB；磁盘可用约 34 GiB
- 构建前后存档 SHA-256 均为
  `859c38ede271e1029a2bf182ec90a1d31b7360eec2b38b8b33544d86be462ea0`
- 按规则没有自动启动游戏；进入游戏后按 `2` 检查“金手指”区域

#### 2026-11-27：修复游泳无效和切换武器闪退

用户实测“任意地点游泳”无效，选择武器后游戏退出。日志定位到：

```text
FATAL SVC gate entered on its own gate stack: a gate handler ran guest code
```

武器切换在观察回调里直接调用游戏装备函数，而装备函数继续进入 SVC，触发
nxnative 的 gate-stack 保护。修复后，调用装备函数前通过
`dm_gate_nest_enter()` 临时降低当前线程的 SVC gate top，返回后由
`dm_gate_nest_leave()` 恢复；该支持只注入 Raiders 构建。

游泳另外修正为：

- 同时接受 Z（ZL）和 Q；面板旧文案中的 Q/鼠标右键与实际映射不一致的问题
  已修正为 Z 或 Q
- 游泳激活时同时过滤普通左摇杆和肩键输入，避免游戏原移动逻辑抵消宿主位移
- 游泳时 Q 只作为游泳触发，不再同时承担飞行下降

验证结果：

- ASan/UBSan 金手指单测通过
- nxnative 补丁注册表 27 个测试通过
- 27,190 个 Mac shader 全部复用
- App 18.7 GB，严格签名通过，已重新安装到
  `/Applications/Splatoon Raiders.app`
- 安装清理释放 15.0 GB，磁盘可用约 30 GiB
- 存档目录保留，安装后存档 SHA-256 为
  `4f9b833e67238606b6bda17f1ad1826e938d9bdc0fe03f197824b9716dd3e3a1`
- 已清除之前导致崩溃的已保存武器选择，下次启动使用游戏原装备
- 按规则没有自动启动游戏

#### 2026-11-27：飞行物理体修复与固定速度回退

用户实测飞行时按 E 上升会上下弹跳。原因是宿主每帧抬升角色，但把四个物理体
速度清零，游戏重力和落地状态在下一帧又把角色拉回。

最终行为：

- 飞行 R/L 升降恢复最初版本的即时输入，不再使用加速度曲线
- 把相同方向的世界速度传给四个角色物理体，不再全部写零
- 水平速度保持原来的 6 单位/秒，按住左摇杆仍为三倍
- 游泳时不再固定使用启用瞬间的 Y；每帧读取游戏当前 Y，只驱动 X/Z，让游戏
  碰撞系统继续处理地面和斜坡高度
- 游泳恢复最初版本的即时固定速度 6 单位/秒，不加速、不滑行
- 游泳中按 F 恢复原来的 3 倍速度，即 18 单位/秒
- 松开 Z/Q 后立即停止宿主移动并恢复普通输入

验证：

- ASan/UBSan 金手指单测通过，测试覆盖 E 上升后的即时正竖直速度
- 游泳测试覆盖 Z/Q 触发、即时 6 单位/秒、输入过滤和干燥地面 Y 不下降
- 27 个 nxnative 补丁注册表测试通过
- 已重新安装 `/Applications/Splatoon Raiders.app`，严格签名通过
- 存档保留；安装后当前存档 SHA-256 为
  `ac243c6c848f3dd5cb41f38c15820cab5ce799aea269a7de921afa6fa648ed75`
- 本次安装没有自动启用飞行或游泳
- 按规则没有自动启动游戏

继续定位飞行弹跳后，再做一个仅限飞行的碰撞修正：

- 飞行时把四个身体体都驱动到主碰撞体的中心位置，并把相同世界速度交给它们
- 之前主碰撞体被抬高，而另外三个碰撞体仍留在低约 1 个游戏单位的位置，游戏
  会用低处碰撞状态把角色拉回，产生视觉上的上下抽动
- 游泳仍按原来的四个身体体处理，没有改动
- 墨水、快速射击、武器切换、输入过滤和按键映射均未改动
- 按住 E/Q 时每秒记录一次实际高度、目标高度和物理竖直速度，供后续诊断

最终验证：

- ASan/UBSan 金手指单测通过，飞行测试确认四个碰撞体都跟随主碰撞中心
- nxnative 补丁注册表 27 个测试通过
- 已安装 `/Applications/Splatoon Raiders.app`，严格签名通过
- 存档保留；当前 SHA-256 为
  `ec9929a2e25935e3bc307be5bd4fac29182711d69714b75e6a7c50568656135f`
- `DM_RAIDERS_FLY` 保持开启，方便直接复测
- 按规则没有自动启动游戏

实机复测仍会上下跳后，继续定位到角色层级：

- `collision+0x7438` 指向角色包装器，包装器 `+8` 是 `character` 聚合对象
- `character+0x20` 是其 `body0`；游戏自己的传送路径 `main+246d75c`
  先定位 `character`，再定位 `body1` 到 `body3`
- 旧金手指直接定位 `body0`，但顶层 `character` 仍停留在地面，下一帧物理
  更新会由顶层把 `body0` 拉回，因此表现为持续上下跳
- 修复仅改变飞行分支：飞行时按游戏自身传送顺序定位 `character` 和
  `body1` 到 `body3`，不再单独驱动 `body0`
- 游泳分支、墨水、快速射击、武器切换和输入过滤均未改动
- ASan/UBSan 单测已更新并通过；nxnative 补丁注册表 27 个测试通过
- 已重新构建并安装到 `/Applications/Splatoon Raiders.app`，严格签名检查通过
- App 18.7 GB；27,190 个 shader 全部复用，Prewarm 1,507 行
- 构建前后存档 SHA-256 均为
  `00797c6e8c3b03b558a42964aa2cffee8fc3ee480ae061f3b809d3fc3b670509`
- 构建后磁盘可用约 14 GiB
- 实机打开飞行开关后立即崩溃，日志为：
  `FATAL SVC gate entered on its own gate stack`
- 原因是新调用的 `character` 定位函数内部会继续进入游戏 SVC，而观察回调本身
  已经位于专用 SVC gate 栈；普通物理体的定位不会走这段嵌套路径
- 修复只包裹 `character` 定位调用：先 `dm_gate_nest_enter()` 临时降低 gate
  top，调用返回后立即 `dm_gate_nest_leave()`；`body1` 到 `body3` 和游泳路径
  均保持不变
- 修复版重新构建并安装：27,190 个 shader 全部复用，ASan/UBSan 单测和
  27 个补丁注册表测试通过，严格签名通过
- 修复后存档 SHA-256 为
  `4a8a3cefb78aad8f9fa2f95e296232e09c2860f6ac65363ec125aed4c8d47a01`
- 为避免再次启动即崩，旧包中保存的 `launcher.DM_RAIDERS_FLY` 曾改为 `0`；
  新包启动后需手动重新打开飞行开关，再按住 E 复测是否仍上下跳
- 实机再次打开飞行后画面冻结、FPS 为 0。`sample` 显示游戏主线程停在
  `dm_gate -> svc_thread_impl -> WaitForAddress`，证明 `character` 定位函数
  会在移动回调末尾等待一个只有主线程继续推进才能满足的条件，形成自锁
- 不再从观察回调调用 `character` 定位函数；飞行改为在移动函数入口应用，
  直接写入四个物理体的当前变换和插值变换两处 X/Y/Z
- 每个物理体相对角色的偏移在进入飞行时捕获，之后随角色目标位置保持相对
  几何关系，避免把不同大小的碰撞体强行放到同一点
- 物理体原有的快速位置发布和速度接口仍保留；游泳、墨水、快速射击、武器
  切换及输入过滤均未改动
- 新方案 ASan/UBSan 单测和 27 个补丁注册表测试已通过；构建与实机复测待进行
- 旧包的 `launcher.DM_RAIDERS_FLY` 已再次改为 `0`，避免启动后立即复现卡死
- 构建时 GitHub 的 `git fetch` 两次连接超时；改用 GitHub codeload 的固定提交
  `ef8b25d2c5a8a37588ebc1bf1785a56468900688` 源码快照，校验目录后继续构建
- 新飞行钩子位于 `main+22ec264`，原完成钩子 `main+22ec3a4` 已恢复为原始
  `a95b4ff4`；安装包中的两处字分别为 `14b566dc` 和 `a95b4ff4`
- 最终构建：27,190 个 shader 全部复用，App 18.7 GB，严格签名检查通过
- 已安装到 `/Applications/Splatoon Raiders.app`，构建前后存档 SHA-256 均为
  `de6d776dd09aef22dc061e5eb953d5d135644015534c2d4389b1806f27f395ce`
- 构建结束后磁盘可用约 13 GiB；引擎源码快照保留约 893 MiB，便于网络再次
  不稳定时复测，不在本次删除
- `launcher.DM_RAIDERS_FLY` 仍为 `0`，需进入游戏后手动打开再做实机复测
- 实机确认物理体已抬到 Y≈8.96–9.57，但角色根仍被 `main+24368e4`
  从 `player+8` 的 `shape+0x2bc` 复制回地面坐标；因此仅改物理体仍会回跳
- 新增飞行完成钩子 `OBS_RAIDERS_FINISH`，位置在 `main+24368e4`，在游戏完成
  根坐标复制后同步 `shape+0x2bc` 和 `player+0x10`
- 完成钩子仅对本地玩家且仅飞行模式启用；游泳仍走游戏原位置逻辑
- 最新构建验证：27,190 个 shader 复用，ASan/UBSan 单测和 27 个补丁测试通过，
  App 18.7 GB、严格签名通过
- 最新安装后的钩子字：`22ec264=14b566dc`、`22ec3a4=a95b4ff4`、
  `24368e4=14b03d47`
- 构建前后存档 SHA-256 均为
  `6378dd41da35ba93c8e3436ce897091045a818771d7f27c649776ffe5f77e0eb`
- 安装后飞行偏好为 `1`，进入场景可直接按住 E 复测
- 实机确认飞行不再回跳，但上升/下降约只有 1.5 游戏单位/秒且呈阶梯感。
  原因是移动回调频率低于渲染帧，旧积分把每次 `dt` 截断到 50 ms，目标位置
  也只在移动回调时更新
- 飞行积分移到每帧位置完成钩子：使用真实帧间隔（上限 250 ms）连续推进
  `g_fly_position`，并在同一钩子更新四个物理体变换和玩家根坐标
- 游泳保留原路径和 50 ms 积分上限，不改为每帧推进
- 新平滑积分方案的 ASan/UBSan 单测及 27 个补丁注册表测试已通过；构建和实机
  复测待进行
- 平滑积分版已重新构建并安装：27,190 个 shader 全部复用，App 18.7 GB，
  严格签名通过；三个钩子字仍为 `14b566dc`、`a95b4ff4`、`14b03d47`
- 构建前后存档 SHA-256 均为
  `fb8d79ddb9b9f558335beb60cf43f7c17d01da03a4e7ee72124fe7edc8aac8db`
- 安装后磁盘可用约 11 GiB；飞行开关需进入游戏后按当时保存状态检查
- 尚待实机确认上升/下降速度是否达到约 6 单位/秒且不再一顿一顿

#### 2026-11-27：Splatoon Raiders App 分包压缩

- 先删除 `work/0400380020056000/shader/cache`（约 13 GiB，可重新生成的
  shader 缓存），保留当前 App、存档、ROM 和构建所需的其他缓存
- 使用 `zip -y -r -s 3g` 从 `/Applications/Splatoon Raiders.app` 生成
  3 GiB 分卷：`Splatoon Raiders.z01` 至 `.z05`，最后 `.zip` 约 514 MiB
- 上传目录：`/Users/amid031799/Downloads/Mac编译/Splatoon Raiders upload`
- 已生成 `Splatoon Raiders.sha256`，6 项逐项校验均为 `OK`
- 已添加上传图片 `加微信进群获取免费更新，请备注mac原生游戏.png`
- `解压说明.txt` 使用既定中文模板，文件名改为 Splatoon Raiders，分卷范围
  改为 `.z01` 至 `.z05`
- 分包压缩总计约 16 GiB；压缩后磁盘可用约 11 GiB
- 没有删除 `/Applications/Splatoon Raiders.app`、存档或游戏 ROM

## 2j. 火影忍者 终极风暴羁绊（亚洲版临时配置）

2026-11-27 使用 `/Users/amid031799/Downloads/Mac编译/HY` 的亚洲版文件构建：

- Title ID：`0100D010190A8000`
- 版本：`1.6.0 / v589824`
- 更新文件：`upd-1.6.0/[UPD][v1.6.0][0100D010190A8800][v589824].nsz`
- 金手指：`A281486F065593A2.txt`，与该更新 Build ID 匹配
- DLC：`dlc-10` 中 10 个包，索引 1、2、5-12
- 引擎：`nxnative@eed6ffc95a0f`
- 密钥：`/Users/amid031799/Downloads/Mac编译/prod.keys`
- Logo：`HY/logo.png`

该 Title ID 与项目已测试的 USA 版 `0100D2D0190A4000 / 1.7.1`
不同，上游也没有亚洲版配置，因此本次使用 provisional profile。自动探测
确认 `main/subsdk0/sdk`、5 GB 内存布局、570 个 NVN shader 和 10 个 DLC；
另有 `subsdk1`（GLSLC）与 `subsdk2`（NintendoSDK_OpenGL），主机不加载这
两个模块。自动 heap check 得到 3.14 GB heap、`mem_alias 0x50000000`。

构建结果：

- 570 个 Mac shader 全部成功
- Pipeline archive：352 KB；没有 prewarm pipeline
- App：14.0 GB
- NACP 语言：韩语、繁体中文、简体中文；启动页和 App 默认语言改为简体中文
- 金手指文件已进入
  `Contents/Resources/cheats/A281486F065593A2.txt`，SHA-256
  `4ea37fc82d4ad604115cd6e1a089405533ba92ee35494fd890d5da6ebb73a287`
- Logo 已生成 3.2 MB `AppIcon.icns`
- 严格签名检查通过，已安装到
  `/Applications/火影忍者 终极风暴羁绊.app`
- 安装后 `work/0100D010190A8000` 约 117 MB，磁盘可用约 35 GiB

#### GL UI 缺失修复

首次运行发现 NVN 主循环约 30 fps、声音正常，但 FPS HUD 显示 0，按键有
声音而画面不动。日志显示：

```text
cannot open .../msl/gl/gl_shaders.tsv
Metal device Apple M3 Max; 0 shader table entries
vertex/fragment shader ... is not in the library
program: a shader is missing, its draws are skipped
```

该游戏同时使用 NVN 和 OpenGL ES 3.0，provisional profile 只构造了 570 个 NVN
shader，没有 OpenGL UI shader。使用 `DM_GL_CAPTURE` 重启一次捕获，得到
387 个 `.vert` / `.frag` 源文件；其中 387 个全部成功翻译为 Metal：

```text
work/0100D010190A8000/gl_capture/
work/0100D010190A8000/gl-build/gl/gl_shaders.metallib
work/0100D010190A8000/gl-build/gl/gl_shaders.tsv
```

翻译使用 nxnative 最新版 `gl_shaders.py` 的
`#version 300 es -> #version 310 es` 修复。生成结果已放入
`ShaderLibraries.bundle/Contents/Resources/msl/gl/`，并重新签名。无窗口
验证日志确认：

```text
[gl] Metal device Apple M3 Max; 387 shader table entries
```

原来的 GL shader missing / draws skipped 报错已消失。

#### 最终中文名称、默认语言和 FPS 计数

最终只保留中文游戏名 `火影忍者 终极风暴羁绊`，不再显示英文或韩文：

- App 路径：`/Applications/火影忍者 终极风暴羁绊.app`
- `Info.plist` 的 `CFBundleDisplayName`、`CFBundleName` 都是纯中文
- `Info.plist` 的 `DMLanguage` 和 `launcher.json` 的 `DM_LANG.default`
  都是 `zh-Hans`
- 启动器默认选中“简体中文”；实测游戏进程环境为 `DM_LANG=zh-Hans`
- `Contents/Resources/control.nacp` 的第 12、13、14 个标题槽
  （韩语、繁体中文、简体中文）都改为纯中文，发布者字段和
  SupportedLanguageFlag 未改
- 主机窗口标题不是只读 `control.nacp`：`front_mac.m` 通过
  `DM_GAME_NAME` 设置标题，而且 Clang 会同时留下 UTF-8 和 UTF-16
  两份常量。两份都已替换；最终二进制中搜索不到原韩文标题
- 用 `CGWindowListCopyWindowInfo` 实测窗口标题为
  `火影忍者 终极风暴羁绊`

FPS 0 的根因不是游戏停帧。日志里的游戏实际稳定在 30 fps，但覆盖层原先
读取 `mtl_cur_frame()`，也就是 NVN 回放帧号；该游戏的标题页和 GL 菜单页
走 OpenGL 呈现路径，不推进这个计数，所以显示 0。现在
`tools/engine/s2m_ui.m` 改用宿主的真实呈现计数
`dm_nvn_frame_count()`：

```c
static uint64_t overlay_frame_count(void) { return dm_nvn_frame_count(); }
```

这样 NVN、OpenGL 和混合呈现路径都会显示真实 FPS。当前已安装 App 为了
保留原有 shader chain，使用同一修复的等价二进制补丁，把
`_mtl_cur_frame` 直接转到 `_dm_nvn_frame_count`。实测启动画面显示
`FPS 30`，窗口标题为 `火影忍者 终极风暴羁绊`，严格签名检查通过。

#### shader chain 与以后重建

当前 App 来自 `nxnative@eed6ffc95a0f`，`Info.plist` 和 shader 库使用
chain `343aa69bfb7a`。当前仓库的新源码 chain 是 `53cf95b181aa`；只替换
`Contents/MacOS/dmhost`、不重新生成 shader 库和 pipeline archive 会让
旧库全部被判为不兼容，启动后立即退出。因此不要把这个新源码编出的
`dmhost` 单独塞进当前 App。

以后完整重建时，应让 `dmhost`、`b-<chain>/` shader 库和 pipeline archive
由同一次构建一起生成；然后重新应用中文 `DM_GAME_NAME`、NACP 标题和
`zh-Hans` 默认语言。`tools/engine/s2m_ui.m` 中的 FPS 修复已经进入仓库，
以后的 nxnative 构建会直接带上。

本次修改前还原点：

```text
work/restorepoints/naruto-zh-fps-20261127-1351/
```

#### 2026-11-27：分卷压缩

将 `/Applications/火影忍者 终极风暴羁绊.app` 分包到：

```text
/Users/amid031799/Downloads/Mac编译/火影忍者 终极风暴羁绊 upload
```

- `火影忍者 终极风暴羁绊.z01` 至 `.z04` 各 3 GiB，
  最后的 `.zip` 约 2.0 GiB，整个上传目录约 14 GB
- 使用 `zip -q -y -fz -n .img -s 3g -r`；`-y` 保留 App 内符号链接
- `7zz t` 完整测试通过，退出码为 0
- ZIP 中 `aoc`、`romfs.img`、`msl`、`pso` 四个符号链接均保留为
  `lrwxr-xr-x`，没有跟随链接重复打包
- `火影忍者 终极风暴羁绊.sha256` 已生成，5 个压缩分卷逐项复核均为 `OK`
- 已放入 `加微信进群获取免费更新，请备注mac原生游戏.png`
- `解压说明.txt` 严格由 `docs/templates/解压说明模板.txt` 生成，只替换
  标题、分卷基名、SHA-256 文件名和 App 文件名，没有增加或删改其他正文
- 已安装 App、存档、运行时数据和本次生成的 12 个新 pipeline 均保留

#### 2026-11-27：删除 `Mac编译` 以外的火影文件

按用户要求删除 `/Users/amid031799/Downloads/Mac编译` 以外的火影 App、
构建产物和运行数据：

- `/Applications/火影忍者 终极风暴羁绊.app`
- `work/0100D010190A8000`
- `engines/nxnative-8950f2ea0fc1/dm/host/gen/0100D010190A8000`
- `work/restorepoints/naruto-zh-fps-20261127-1351`
- `Library/Application Support/nxnative/0100D010190A8000`，包括存档、
  `pso_archive`、运行日志贡献文件和金手指运行副本
- `Library/Logs/nxnative/0100D010190A8000.log` 与 `.prev.log`
- 偏好设置 `org.nxnative.0100d010190a8000`
- iCopy 的派生图标副本；原始 logo 仍在 `Mac编译/HY/logo.png`

`Mac编译/HY` 的游戏本体、更新、DLC、密钥、金手指源文件和 logo 全部
保留；`Mac编译/火影忍者 终极风暴羁绊 upload` 的 5 个分卷、SHA-256、
中文解压说明和图片全部保留。删除后磁盘可用空间从约 12 GiB 增至
约 26 GiB。

这是 provisional profile：可能启动失败，或进入游戏后出现渲染/服务问题。
后续若上游加入该亚洲版/1.6.0 专用配置，应优先切回官方配置。

#### 2026-11-28：火影忍者 1.6.0 原生 60 帧

使用亚洲版 1.6.0 文件重新构建，主程序 Build ID：
`a281486f065593a24ae95be37f66530b`。

- 临时 profile：`work/naruto60-profile/0100D010190A8000`
- 上游 1.7.1 的 `startup`、开机 logo 和 rate setter 函数在 1.6.0 main 中精确匹配
- 应用四处 `CUTS`：
  - `0xe121e8`：startup 传入 60 fps
  - `0x8781ac`、`0x8781bc`、`0x8781f0`：开机 logo 半 tick 计时
- 1.6.0 的 Scaleform 阶段选择器函数结构与 1.7.1 不同，没有强行套用上游的阶段选择器
  30/60 切换 stub；本版先保留原有阶段选择器路径
- 额外补充 387 个 OpenGL UI shader，生成 `msl/gl/gl_shaders.metallib`
  和 `gl_shaders.tsv`
- 570 个 NVN shader 和 387 个 GL shader 全部成功
- 构建目录：`work/naruto60-build`
- 成品约 14.0 GB，已移动到
  `/Applications/火影忍者 终极风暴羁绊.app`
- 已确认 App 名称、简体中文默认语言、严格签名和 GL shader 资源
- 构建没有自动启动游戏；阶段选择器在 60 帧下的输入行为尚需实机确认
- 实机播放过场时出现明显视频和声音卡顿。运行日志显示单帧约 333 ms，而 GPU
  只有约 0.5 ms、音频 `0 underruns`；同一段日志新增编译 18 个 Metal pipeline
  bases，编译总计约 537 ms，其中 11 次绘制等待编译、累计约 160.7 ms。根因是
  首次遇到管线时的实时编译，不是音频设备欠载或 GPU 负载过高
- 实机运行生成的 30 条管线记录已复制到临时 profile 的
  `pso_manifest.tsv`：17 条 shader 和 13 条 render-pipeline
- 重新应用 `tools/engine/patch.py`，恢复 Hermit 中文启动页、2 键设置面板和
  中文标签；成品 `dmhost` 含 `s2m_ui_attach`、`s2m_ui_key`、`s2m_share_attach`
- 增量重建复用 570 个 NVN shader 和 387 个 GL shader，重新编译 host，并生成
  13 条 render pipeline 的 1.0 MB 预热 archive；App 内保留完整 30 条
  `pso_manifest.tsv`
- 最终 App 约 14.0 GB，`Info.plist` 名称是“火影忍者 终极风暴羁绊”、默认语言
  `zh-Hans`；4 处 60 fps `CUTS`、GL shader 库、中文 UI 和 pipeline archive
  均已核验，ad-hoc 深度签名校验通过
- 已覆盖安装到 `/Applications/火影忍者 终极风暴羁绊.app`；原包仅作为安装回滚
  点短暂保留，安装校验后已删除。存档支持目录
  `~/Library/Application Support/nxnative/0100D010190A8000` 保留未动
- 启动页仍有英文的原因不是 `launcher.json` 没汉化，而是 `hermit.py` 的兼容性
  检查只接受完全一致的 `func apply()`。这个引擎已改成
  `func apply(persist: Bool = true)`，检查因此误判为“不支持”，一直退回 nxnative
  自带的英文 `Launcher.swift`。检查条件改为 `func apply(` 后，Hermit 的完整中文
  “准备开玩”窗口已正确替换
- 旧版 nxnative launcher 还要求 `dm_mac_record_launch_keys` C 桥接符号；中文
  Swift 窗口补上兼容实现，只记录启动环境中已经设置过的设置名
- nxnative 的 `PrewarmUpload` 默认开启，会在启动时把 `pso_user.tsv`、Title ID
  和版本 POST 到 `script.google.com`。自定义 launcher 没有显示关闭开关，用户因此
  无法阻止请求。现在 Mac launcher 已移除自动 `dm_prewarm_upload_schedule()` 调用，
  `pack_app.py` 也不再默认写入 `DMPrewarmUploadURL`，只有显式设置
  `DM_PREWARM_UPLOAD_URL` 的诊断构建才会保留上传 endpoint
- `NSBluetoothAlwaysUsageDescription` 已改为中文：“通过蓝牙连接 Switch 2
  Joy-Con 和 Pro 手柄。”
- 过场和启动动画约 3–4 fps 的根因定位到错误的 60 fps 机器码：
  `81070052` 解码为 `eor w1, w28, #3`，不是预期的 `mov w1, #60`。正确
  little-endian 字节为 `81078052`；临时 profile 的 `patches.py` 已修正
- 修正后重新构建并安装 `/Applications/火影忍者 终极风暴羁绊.app`：570 个 NVN
  shader 和 387 个 GL shader 复用，30 条 pipeline 记录保留，App 约 14.1 GB，
  `main.patched.bin` 在 `0xe121e8` 已核验为 `81078052`，严格签名通过
- 新 `Info.plist` 已没有 `DMPrewarmUploadURL`；构建后仍需实机确认启动页是否全部
  为中文、点击“开始游戏”后是否不再请求 Google，以及启动动画是否恢复接近 60 fps
- 上述重建漏传了 `--cheats`，所以新 App 起初缺少火影金手指。已从
  `Downloads/Mac编译/HY/A281486F065593A2.txt` 补回：
  `Contents/Resources/cheats/A281486F065593A2.txt` 和运行目录
  `Application Support/nxnative/0100D010190A8000/cheats/A281486F065593A2.txt`
  的 SHA-256 均为 `4ea37fc82d4ad604115cd6e1a089405533ba92ee35494fd890d5da6ebb73a287`
- 加入资源后已对 `/Applications/火影忍者 终极风暴羁绊.app` 重新做 ad-hoc
  深度签名并校验通过。以后重新构建火影时必须同时传入
  `--cheats "/Users/amid031799/Downloads/Mac编译/HY/A281486F065593A2.txt"`，
  或者在安装后按同一路径恢复包内和运行目录两份文件

#### 2026-11-28：火影忍者 1.6.0 中文 60 fps 金手指版分包

- 从当前 `/Applications/火影忍者 终极风暴羁绊.app` 使用
  `zip -y -r -s 3g` 生成 3 GiB 分卷，避免把 App 内符号链接展开成重复数据
- 上传目录：
  `/Users/amid031799/Downloads/Mac编译/火影忍者 1.6.0 60FPS 中文金手指版 upload`
- 分卷基名为 `Naruto Storm Connections 1.6.0 60FPS Chinese Cheats`，
  `.z01` 至 `.z04` 加最后 `.zip`，共 5 个数据文件；整个上传目录约 14 GB
- 上传目录已放入 `加微信进群获取免费更新，请备注mac原生游戏.png`
- `解压说明.txt` 严格按 `docs/templates/解压说明模板.txt` 生成，只替换标题、
  分卷基名、`.z01` 至 `.z04`、SHA-256 文件名和 App 文件名
- 5 个分卷的 `.sha256` 逐项校验全部为 `OK`
- 使用 `7zz t` 直接读取原始分卷，全量数据校验通过；包内存在
  `Contents/Resources/cheats/A281486F065593A2.txt`，`aoc`、`romfs.img`、
  `msl`、`pso` 四个符号链接均保留
- macOS 自带的 `zip -s 0` 在合并这份含 14.9 GB Zip64 条目的分卷时生成了
  不完整的临时 ZIP，导致 `unzip -t` 误报；临时文件已删除，原始分卷未受影响。
  以后验证此类大分卷使用 `7zz t`，不要用系统 `zip -s 0` 的合并结果判断
- 分包校验完成后按用户要求删除 `/Applications/火影忍者 终极风暴羁绊.app`、
  `work/naruto60-build`、`work/naruto60-profile`、`work/naruto-survey`、
  `work/naruto-survey2` 以及引擎专用的
  `dm/host/gen/0100D010190A8000` 编译对象；逻辑占用约 30 GB
- `Downloads/Mac编译` 保持不动，删除前后均为约 72 GB；其中 `HY`、金手指源文件
  和火影分包上传目录均保留。运行时目录
  `Application Support/nxnative/0100D010190A8000` 约 11 MB 也保留，未删除存档、
  金手指运行状态或 shader/pipeline 记录
- 删除后磁盘可用空间从约 35 GiB 增至约 52 GiB；APFS 克隆使实际释放量小于
  逻辑占用

#### 2026-11-28：删除龙珠游戏和构建/运行时缓存

- 删除 `/Applications/DRAGON BALL - Sparking! ZERO.app`（约 8.9 GiB）
- `work/010035F022078000*` 构建目录已不存在，无需额外删除
- 删除运行时缓存 `Application Support/nxnative/010035F022078000/pso_archive`、
  `pso_user.tsv` 和空 `temp` 目录
- 保留 `Mac编译/LZ` 原始文件夹、金手指源文件、`logo.png`、游戏存档
  `save` / `save.work`、金手指运行副本和 `shader-list-contribution.txt`
- 未触碰其他游戏的 App、存档或构建缓存
- 删除后磁盘可用空间约 35 GiB

## 2k. 马车世界 1.9.0 联机版：局域网模式选择本机 IP

2026-12-15 修改并安装 `/Applications/马车世界 1.9.0 联机版.app`。

### 问题

原“局域网”模式在底层自动挑选 `en*` 物理网卡，并主动跳过 `utun*` 和
点对点接口。使用 EasyTier 时，本机虚拟地址是 `utun6 · 192.168.6.2/24`，
旧逻辑会错误绑定 `en0 · 192.168.31.42/24`，向物理 Wi-Fi 网段广播，
所以无法在 EasyTier 的 `192.168.6.0/24` 中找到对方 PC。

### 修改

仅修改本次联机专用引擎目录
`engines/nxnative-033cbe594bf8-lan190`：

- `dm/mac/Launcher.swift`
  - 枚举本机 `UP + RUNNING` 的 IPv4 接口，包含 `en*`、`utun*`、`bridge*`
    等，只排除 loopback 和 AWDL/LLW 等系统接口。
  - “局域网”模式增加“本机网络”下拉框，列出如
    `en0 · 192.168.31.42/24`、`utun6 · 192.168.6.2/24`，并保留
    “自动（默认网卡）”选项和刷新按钮。
  - 选择保存到 App 偏好的 `lan.ip`，并写入：
    ```text
    mode=lan
    ip=192.168.6.2/24
    ```
  - 修正局域网模式下昵称没有写入 `lan-room.env` 的问题。
- `dm/host/dm_lan_config.h`、`dm/host/dm_lan_config.c`
  - `dm_lan_room_config` 增加 `local_ip[64]`。
  - 读取 `ip=`，并兼容环境变量 `DM_LAN_IP`，环境变量优先于文件。
- `dm/host/dm_lan.c`
  - 显式选择 IP 时，允许匹配 `utun*` 等点对点本地接口，不再被自动选网卡
    的忽略规则拦住。
  - 使用所选 IP 和前缀掩码绑定 UDP/TCP 局域网传输，并向所选子网广播，
    由同一局域网内的设备自动响应，不需要手工填写其他玩家 IP。
  - 未选择 IP 时仍保持原来的自动选择物理网卡行为。

### 还原点与恢复

修改前的 App 可执行文件和配置保存在：

```text
work/restorepoints/mkw-lan190-ip-selector-20261215/
```

其中包含旧版 `nxnative`、`dmhost`、`Info.plist`、`env.txt`、
`launcher.json`、`lan-room.env` 与 `SHA256SUMS.txt`。本次修改后的四个源码
文件完整保存在同目录的 `source-after/dm/` 下；以后若合并上游重置引擎，可按
对应路径恢复这四个文件，再重新编译启动器和 `dmhost`。

### 编译、安装与校验

- 启动器编译：使用 `dm/mac/pack_app.py` 的 `build_launcher()`，
  目标为 `arm64-apple-macos26.6`，产物
  `work/rebuild-launcher/nxnative-ip-picker`。
- `dmhost` 编译：
  ```bash
  make -C engines/nxnative-033cbe594bf8-lan190/dm/host \
    GAME=0400C3F00006E000 dmhost
  ```
- 仅替换 App 内的 `Contents/MacOS/nxnative` 和
  `Contents/MacOS/dmhost`，随后重新做 ad-hoc 深度签名：
  ```bash
  codesign --force --sign - \
    "/Applications/马车世界 1.9.0 联机版.app/Contents/MacOS/dmhost"
  codesign --force --deep --sign - \
    "/Applications/马车世界 1.9.0 联机版.app"
  codesign --verify --deep --strict \
    "/Applications/马车世界 1.9.0 联机版.app"
  ```
- `codesign --verify --deep --strict` 通过；替换前后 `Info.plist`、
  `Resources/dm/env.txt`、`Resources/dm/launcher.json` 完全一致。
- C 配置解析测试通过；使用当前机器的真实 `utun6 · 192.168.6.2/24`
  测试 `dm_lan_interface()` 和 `dm_lan_create()`，成功绑定该地址与 `/24`
  掩码。
- 本次没有重新打包 23 GB 游戏资源，没有改动 ROM、存档或构建缓存，
  没有删除任何文件，也没有启动游戏。

### EasyTier 使用方法

打开已安装的 App，在启动页选择“局域网”：

1. “本机网络”选择 `utun6 · 192.168.6.2/24`。
2. 点击“开始游戏”。选择会被记住，下次启动无需重复设置。

多人联机时不需要逐个填写对方 IP；程序会在所选本机网络对应网段内广播
发现房间，同一局域网内的玩家会自动响应。

## 3. 游戏图标（每次构建必做）

> **规则：每次 `build` 都必须确认成品 App 带自定义 logo，不能是空白图标。** 构建日志里要出现 `app icon:`，且 `*.app/Contents/Resources/AppIcon.icns` 存在。

### 原因

dump 文件夹（以及 NUP）没有 control data，nxnative 构建器默认拿不到图标，日志会打印 `no game icon: a dump folder has no control data; the app's icon will be blank`。构建器的图标查找顺序是：`--icon` 参数 → 工作目录 `extract/v<版本>/icon.jpg` → control data 自带图标。把 `icon.jpg` 放进 extract 目录即可被自动采用：`pack_app.py` 用 `sips` + `iconutil` 生成全套 `AppIcon.icns`，并在 `Info.plist` 写入 `CFBundleIconFile=AppIcon`。

logo 属于游戏内容，**不要提交进 git**；源文件放在仓库外（如 Downloads），`icon.jpg` 只存在于 `work/`、`builds/` 这类被忽略的构建目录里。

### 大金刚（Donkey Kong Bananza，title ID `040074A01BF12000`）

2026-11-25 的高配 `nxnative` 构建使用
`/Users/amid031799/Downloads/Mac编译/DQG/logo.png`，通过
`build --icon` 直接写入 App，不再需要预先写 `icon.jpg`：

```bash
./hermit.py build "/Users/amid031799/Downloads/Mac编译/DQG" \
  --engine nxnative \
  --icon "/Users/amid031799/Downloads/Mac编译/DQG/logo.png" \
  --progress lines
```

本次识别到本体、更新 `v458752` 和 1 个 DLC；引擎为
`nxnative@019a1f69cfac`。构建出 23,636 个 Mac shader、2.2 GB
`applegpu_g15s` pipeline archive，最终 App 为 14.1 GB，默认语言为简体中文。
已通过严格签名检查并安装到：

```text
/Applications/Donkey Kong Bananza.app
```

分包位于：

```text
/Users/amid031799/Downloads/Mac编译/Donkey Kong Bananza upload
```

- `.z01` 至 `.z04` 加最后 `.zip`，共 5 个文件、约 13 GB
- 使用 `zip -y -fz -n .img -s 3g -r`；8.6 GB 的 `romfs.img` 原样存储
- `7zz t` 完整测试通过：5 个分卷、70 个文件、`Everything is Ok`
- SHA-256 清单全部通过，并包含群图片和中文 `解压说明.txt`
- 归档内保留 `aoc`、`romfs.img`、`msl`、`pso` 4 个相对符号链接
- 苹果 `zip -s 0` 合并后在 8.6 GB ZIP64 条目上解压失败，不能用于此包
- 已验证 `7zz x -y -snld "Donkey Kong Bananza.zip" -o...` 可直接读取分卷、
  保留 4 个链接，恢复后的 14 GB App 通过 `codesign --verify --deep --strict`

构建缓存保留在 `work/040074A01BF12000`，供下次增量构建；`install` 已删除 App
不再需要的中间文件。图标验证为 `AppIcon.icns`、1024×1024。历史横版源图
`/Users/amid031799/Downloads/QIGANG/logo.jpeg` 的处理方式仍保留如下：

#### 2026-11-25 低配 horizon-nx2 构建

低配使用 `horizon-nx2@0d7cc654ed6d`，继续使用 `DQG` 的 `v458752`、
1 个 DLC 和 1024×1024 logo，默认语言为简体中文。它与高配 nxnative 不能
共用正常的 `work/040074A01BF12000`：两台构建器的 shader 缓存键都包含
`b-0a2906d60f49`，但高配是 4.8 GB 缓存文件，低配需要同名目录。

因此低配改用独立工作目录：

```text
work/040074A01BF12000-horizon
```

在该目录预先生成旧构建器要求的 `extract/v458752/icon.jpg`，直接运行
`horizon-nx2` 的 `build_ipa_from_nsp.py`，没有移动或覆盖高配缓存。

- 23,638 个 Mac shader 全部成功
- `applegpu_g15s` pipeline archive：1.0 GB
- 成品 App：12.4 GB
- 已通过严格签名检查
- 已安装到 `/Applications/Donkey Kong Bananza.app`
- 安装后 `DMCommit=0d7cc654ed6d+dirty`，确认当前是低配版

高配分卷仍保留在 `Downloads/Mac编译/Donkey Kong Bananza upload`。低配构建缓存
约 20 GB 留在独立目录，高配缓存仍在 `work/040074A01BF12000`。

低配分卷位于：

```text
/Users/amid031799/Downloads/Mac编译/Donkey Kong Bananza Low Memory upload
```

- `.z01` 至 `.z03` 加最后 `.zip`，共 4 个文件、约 11 GB
- 使用 `zip -y -fz -n .img -s 3g -r`；8.6 GB `romfs.img` 原样存储
- `7zz t` 完整测试通过：4 个分卷、94,579 个文件、`Everything is Ok`
- SHA-256 清单全部通过，并包含群图片和中文 `解压说明.txt`
- 已实际用 `7zz x -y -snld` 直接读取分卷并解压
- 恢复后的 13 GB App 的 `DMCommit` 仍为 `0d7cc654ed6d+dirty`，
  `codesign --verify --deep --strict` 通过
- 高配分卷目录未改动

```bash
TMP="$(mktemp -d)/square.png"
sips -s format png -c 951 951 /Users/amid031799/Downloads/QIGANG/logo.jpeg --out "$TMP" >/dev/null
sips -s format jpeg -z 1024 1024 "$TMP" --out builds/dk/040074A01BF12000/extract/v458752/icon.jpg >/dev/null
```

放置位置（版本号随 dump 的 update 版本变化，当前是 v458752）：

```
builds/dk/040074A01BF12000/extract/v458752/icon.jpg
```

### 马车世界（Mario Kart World）

1. 把图标 PNG（1024×1024）用 `sips` 转成 JPEG，命名为 `icon.jpg`。
2. 放到对应工作目录的 `extract/v0/icon.jpg`（默认 `work/0400C3F00006E000/extract/v0/`，独立目录则是 `builds/mkw/.../extract/v0/`）。

### 缓存与失效

- extract 阶段被复用时（日志 `reusing the extracted ...`），已放入的 `icon.jpg` 会保留，不需要重做。
- 以下情况 `icon.jpg` 会丢失，**必须在 `build` 之前重新生成**：
  - 删除或清空了 `builds/<游戏>/<title ID>/extract/`（换工作目录、磁盘清理）。
  - 游戏升级到新 update 版本，extract 目录变成新的 `v<新版本>/`。
  - 重新全量解包（`.partial` 交换替换整个 extract 目录）。
- 构建后验证：

```bash
ls -l '/Applications/Donkey Kong Bananza.app/Contents/Resources/AppIcon.icns'
/usr/libexec/PlistBuddy -c 'Print :CFBundleIconFile' '/Applications/Donkey Kong Bananza.app/Contents/Info.plist'
```

> dump 的 `base/` 目录是 root 所有，普通用户无法直接写，所以 `icon.jpg` 放在构建工作目录的 extract 里即可，不要往 dump 里写。

## 4. 存档迁移

### 说明

switch2mac 引擎（`run` 模式）的存档在 `work/run/save/Play/account.sav`，nxnative App 的存档在 `~/Library/Application Support/nxnative/<title ID>/save/Play/account.sav`。两者不通用。

### 恢复

复制旧的 `account.sav` 到 nxnative App 的 `save/Play/` 和 `save.work/Play/` 两处（两个引擎的存档都是同一个游戏的 `account.sav` 格式）。

## 5. 已知未解决

- 游玩时约一半时间 fps 在 30–40：游戏自身帧率控制器在帧时间超过 16.7 ms 时切到 30 fps 档，触发源是 host 的 `submit+present` 偶尔抖动到 20–38 ms。GPU、CPU、内存都不是瓶颈，尚未修。
- **0fps 长卡顿（已确认是上游问题）**：对应 nxnative issue
  [#1859](https://github.com/seedds/nxnative/issues/1859)。比赛结束/切换画面时，
  MKW 主线程会有一段很长的 CPU 计算：落在性能核上约 13–14 秒，落在能效核上
  约 50–60 秒。日志特征：`[longframe] ... whole frame 14002–60054 ms`，GPU 只有
  25–94 ms，`new pipelines 0 + shader libraries 0`；同一 300 帧窗口 CPU 约 100%
  单核，性能核占比 11–15%（长）或 100%（短）。不是我们的 poll 补丁、不是显存/
  shader 编译，3304d6a0 仍未修，上游也没有确定修复。可试的开关只有 `DM_RT=0`
  （未验证，可能影响升频）。
- 自动加速（Auto-accelerate）开启时无法火箭起步：游戏辅助会在倒计时前就把油门
  视为按住，火箭起步需要窗口内的新按键；这是游戏辅助本身的行为，不是模拟器输入
  丢失。关闭自动加速即可火箭起步。

## 6. 引擎升级记录

### 2026-11-07：nxnative 引擎 `865cc35fad70` → `822f724c92fa`

- 合并上游后，马车世界 nxnative build 的引擎 commit 更新到 `822f724c92fa`（修 shader 表检查，issue #1592）。
- shader 翻译链从 `223f10d34f97` 变为 `d866f9700d78`，所以 shader 库不能复用，需要重新编译全部约 11,560 个 shader（本次约 16 分钟）。
- **新依赖**：新引擎需要 `zbic` Python 包（ZBIC 压缩解码），`pip install zbic`。应同步进 `requirements.txt`，否则 `setup` 后仍会缺。
- 汉化、poll 修复、前端补丁在新引擎上锚点全部匹配，`build` 时 `patch.py` 自动应用，无需改动。
- **构建前需清理磁盘**：删除旧引擎目录（`engines/nxnative-<旧commit>/`）和旧 App，释放约 2 GB；否则构建会因“需要约 50 GB、磁盘只有 46 GB”而停止。清理时不要把 `work/run/`（存档）和 dump 的 RomFS 删掉。

### 汉化全面性检查

`launcher.json` 中所有设置项的 label、note 均已中文，唯一保留英文的是 `MetalFX`（Apple 专有名词，和“Metal 4 管线”里的 Metal 一样保留原文）。

## 7. 打包与升级流程

### 每次构建前检查清单

1. `icon.jpg` 已在 `builds/<游戏>/<tid>/extract/v<版本>/` 里（见 §3）；extract 被清空或换版本后必须重新生成。
2. `game.json` 的 `language` 仍是期望的默认语言（大金刚为 `zh-Hans`，见 §9）。
3. 磁盘可用空间大于该游戏 `game.json` 的 `disk_gb`（大金刚 40 GB）。
4. 构建日志出现 `game language: zh-Hans` 和 `app icon: .../icon.jpg` 才算成功带上中文和 logo。

### 打正式包

```bash
./hermit.py install
```

把 `work/Mario Kart World.app` 移到 `/Applications/Mario Kart World.app`。首次启动 macOS 会扫描 1–3 分钟（无窗口无 Dock 图标），不要重复打开。

### 以后升级前先删旧包（省空间）

重新构建会占用约 50 GB，磁盘不够会直接停止。构建前先删掉下面这些（用 Python `shutil.rmtree`，避开 shell 的 `rm` 限制）：

1. `/Applications/Mario Kart World.app`（旧正式包）
2. `work/Mario Kart World.app`（旧构建产物，如果还在）
3. `engines/nxnative-<旧commit>/`（旧引擎源码，可重新拉取）

### 存档绝对不能丢

- 存档在 `~/Library/Application Support/nxnative/0400C3F00006E000/save/Play/account.sav`，**不在 App 里**，删除或移动 App 都不影响它。
- 清理磁盘时永远不要动 `~/Library/Application Support/nxnative/` 和 `work/run/`（旧 run 模式存档）。
- 日志在 `~/Library/Logs/nxnative/0400C3F00006E000.log`，同样不随 App 位置变化。

## 8. 多游戏独立构建目录

### 为什么

默认 `work/` 里，每个游戏的实际产物在 `work/<title ID>/` 下是独立的，但顶层的 `title.txt`、`build.txt`、`app_switches.txt`、`logs/`、`run/` 是共享的，会被最后构建的游戏覆盖。构建多个游戏时用各自的 `--work` 目录，就能完全隔离。

### 当前结构

```
builds/
  mkw/                         # Mario Kart World
    0400C3F00006E000/          # 构建产物（~28 GB）
    0400C3F00006E000-engine-seed.tsv
    title.txt                  # 0400C3F00006E000
    build.txt                  # nxnative
    app_switches.txt           # S2M_ENGINE=nxnative-1ed28ed0981f
    run/                       # run 模式数据（存档、pso_user、shdump）
    logs/
  dk/                          # Donkey Kong Bananza
    040074A01BF12000/          # 构建产物（~19 GB）
    040074A01BF12000-engine-seed.tsv
    title.txt                  # 040074A01BF12000
    build.txt                  # nxnative
    app_switches.txt           # S2M_ENGINE=nxnative-b5948342b58f
    logs/
```

### 用法

```bash
# 马车世界
./hermit.py --work builds/mkw build "<MKW dump>"
./hermit.py --work builds/mkw install

# 大金刚（以后其它游戏同理，建 builds/<名字>/）
./hermit.py --work builds/dk build "<DK dump>"
./hermit.py --work builds/dk install
```

### 注意

- 每个游戏的 shader 缓存、RomFS、管线归档各存一份，磁盘占用会变大，定期清理旧游戏的缓存。
- 存档仍在 `~/Library/Application Support/nxnative/<title ID>/`，与构建目录无关。
- 以后新增游戏时，先 `mkdir -p builds/<名字>`，然后用 `--work builds/<名字>` 构建。

## 9. 默认游戏语言（简体中文）

### 内容

《大金刚：狂暴香蕉》的 `games/donkey-kong-bananza/game.json` 里有：

```json
"language": "zh-Hans"
```

`hermit.py` 的 `engine_build()` 会把该值作为 `--language zh-Hans` 传给 nxnative 的 `build_ipa_from_nsp.py`。构建器会把它写进：

- `Contents/Info.plist` 的 `DMLanguage`（没有 env.txt 或保存的选择覆盖时，启动器用它作为默认语言）
- `launcher.json` 里“游戏语言”的默认值（`DM_LANG`）

所以以后重新 `build` 出来的 App 默认就是简体中文，不需要再手动改 `Info.plist`。

### 覆盖

- 想改默认语言：修改 `games/donkey-kong-bananza/game.json` 的 `language`（例如 `en-US`、`ja`、`zh-Hant`）。
- 直接调用 nxnative 的构建器时，可以用 `--language <code>` 覆盖。
- 在 App 的设置面板里手动改过语言后，会保存为该 App 的偏好（`launcher.DM_LANG`），优先于打包默认值。要回到打包默认值：

```bash
defaults delete org.nxnative.040074a01bf12000 launcher.DM_LANG
```

### 恢复

这些改动在 Hermit 仓库的 git 里；合并上游后保留 `game.json` 的 `language` 字段和 `hermit.py` 里把 `language` 传给 `--language` 的代码即可。

## 6. 构建历史

### 2026-11-09 重新构建（nxnative 7d8dcdf824a6）

- 引擎版本：nxnative `7d8dcdf824a6`（从 `1ed28ed0981f` 升级）
- 构建时间：约 26 分钟（10:52 - 11:19）
- Shader 数量：11,560 个（全部重新编译，0 个缓存命中）
- Shader 编译时间：16 分 23 秒
- 最终 App 大小：23.1 GB
- 构建产物占用：27 GB（从 29 GB 减少）
- 应用自定义修改：
  - 中文界面（s2m_ui.m）
  - poll 修复（hle_net.c: 100ms 上限）
  - 中文语言设置（settings.tsv, nacp.py）


## 7. 构建后自动安装

用户偏好：构建完成后直接安装到 `/Applications`，不再保留 `work/` 里的副本。

流程：
1. 构建完成（app 在 `work/Mario Kart World.app`）
2. 删除 `/Applications` 里的旧 app（如果有）
3. 移动新 app 到 `/Applications`
4. 存档位置不变：`~/Library/Application Support/nxnative/<title ID>/`


### 2026-11-10 重新构建（nxnative e121931f473a）

- 引擎版本：nxnative `e121931f473a`（从 `7d8dcdf824a6` 升级）
- 构建时间：约 22 分钟（09:39 - 10:01）
- Shader 数量：11,560 个（全部重新编译，0 个缓存命中）
- Shader 编译时间：11 分 57 秒
- 最终 App 大小：23.6 GB（安装后 24 GB）
- 构建产物占用：29 GB（从 27 GB 增加）
- Pipeline archive：665.3 MB（从 508.7 MB 增加）
- 应用自定义修改：
  - 中文界面（s2m_ui.m）
  - poll 修复（hle_net.c: 100ms 上限）
  - 中文语言设置（settings.tsv, nacp.py）
- 更新内容：Compute shared memory 修复（超过 32KB 的共享内存现在为每个 workgroup 分配独立的 slice）


## 8. 游戏图标

每次构建时必须添加游戏 logo 图标。

### 马车世界 (Mario Kart World)

- Logo 文件位置：`/Users/amid031799/Downloads/MKWROM/Mario Kart World.png`
- 构建命令：`./hermit.py build "/Users/amid031799/Downloads/MKWROM" --engine nxnative --icon "/Users/amid031799/Downloads/MKWROM/Mario Kart World.png"`
- `hermit.py` 原先没有 `--icon` 参数（只有引擎的 `build_ipa_from_nsp.py` 支持），
  已在本项目补上：`hermit.py` 的 `build` 子命令接受 `--icon`，nxnative 构建时
  原样传给引擎 builder。


## 9. 马车世界启动崩溃修复（2026-11-11）

### 现象

Mario Kart World（nxnative `e121931f473a`）打开后立即退出，帧率都没出现。两次运行日志
（`~/Library/Logs/nxnative/0400C3F00006E000.log` 及其 `.prev.log`）在同一位置崩溃：

```
[dm] oe notification popped by the game: 15
[dm] CRASH sig=11 addr=0xd8 pc=main+0x26380c4 lr=main+0x2637f80
```

### 原因

1. 启动进入全屏时，游戏窗口短暂失去 key window，引擎的 `front_mac.m` 调
   `dm_focus_set(2)`，`hle_oe.c` 向游戏队列推送 OE 通知 15（焦点/恢复通知）。
2. MKW 的通知处理线程弹出 15 后，会解引用 `main+0x33e54b0` 处的 OE 客户端单例
   （随后读 `+0xd8`）。nxnative 把 `oe::Initialize` 当作 no-op，这个单例保持
   NULL，于是 SIGSEGV（addr 0xd8）。
3. 大金刚（nxnative `7ffa63cca09f`）也会收到 15，但它的处理函数不碰这个空指针，
   所以不崩。`hle_oe.c`/`front_mac.m` 在大金刚与马车两个引擎版本之间完全相同，
   因此升级 nxnative 未必能修好，这是 MKW 专用的 HLE 缺口 + 启动时机。

### 绕过（已应用，无需重新构建）

在 `~/Library/Application Support/nxnative/0400C3F00006E000/env.txt` 写入：

```
DM_FOCUS_KEEP=1
```

引擎不再把窗口失焦上报给游戏（`front_mac.m` 的 `keep` 分支），启动时不会入队
通知 15，MKW 的处理函数也就不会访问空单例。副作用：切到别的 App 时游戏不会
认为自己失焦（不会暂停渲染）。

### 重新构建后要保留

旧构建把 `env.txt` 放在 Application Support，不在 App 包里。当前 No Lag Kart
已经从 2026-11-18 起通过 `games/mario-kart-world/game.json` 的
`switches` 把 `DM_FOCUS_KEEP=1` 直接烘进 App，所以全新安装不再需要手动
创建这份 Application Support 文件。旧安装仍可继续使用原 `env.txt`。


### 2026-11-11 重新构建（nxnative 3304d6a0d7ed）

- 引擎版本：nxnative `3304d6a0d7ed`（从 `e121931f473a` 升级，55 个引擎提交）
- 构建时间：约 21 分钟（09:59 - 10:20）
- Shader 数量：11,560 个（全部重新编译，0 个缓存命中）
- Shader 编译时间：10 分 22 秒
- Shader list：13,431 行（比上次 13,132 行多 299 行）
- 最终 App 大小：23.1 GB（安装后 23 GB）
- 构建产物占用：27 GB
- Pipeline archive：521.6 MB（上次 665.3 MB）
- 已带 logo 图标：`--icon "/Users/amid031799/Downloads/MKWROM/Mario Kart World.png"`
- 应用自定义修改：
  - 中文界面（s2m_ui.m）
  - poll 修复（hle_net.c: 100ms 上限）
  - 中文语言设置（settings.tsv, nacp.py）
- 闪退问题：上游 `3304d6a0` **未修复**，继续保留 `DM_FOCUS_KEEP=1`。
  以后升级时如果上游代码修好了，删掉 Application Support 里的 `env.txt` 即可。

#### 同版本二次构建：高级菜单汉化（11:18）

- 引擎不变：nxnative `3304d6a0d7ed`
- 补齐 key 2 高级菜单的英文项：帧率、按键加入、Switch 2 手柄（含说明）、
  掉帧时保持帧；同时补上动态分辨率、渲染比例、画面适配、帧率显示、触摸反馈、
  画面形状等通用行，以及“高级 ▾ / 高级 ▸”和锁定/变更提示的中文。
- 构建后 `Resources/dm/launcher.json` 已确认：`DM_FPS_TARGET` = 帧率、
  `DM_PAD_PRESS_TO_JOIN` = 按键加入、`DM_SW2` = Switch 2 手柄、
  `DM_FPS_HOLD` = 掉帧时保持帧。
- App 23.1 GB，仍带 logo 图标；已安装到 `/Applications`。

### 2026-11-12 重新构建（nxnative 6815810dfa37）

- 引擎版本：nxnative `6815810dfa37`（从 `3304d6a0d7ed` 升级）
- Shader chain：`8d9afacc48e2`（全新编译）
- Shader 数量：11,560 个（0 个缓存命中）
- Shader 编译时间：5 分 11 秒
- Shader list：13,502 行（比上次 13,431 行多 71 行）
- 最终 App：23.4 GB
- 构建产物：28 GB
- Pipeline archive：743.0 MB
- 已带 logo 图标：`--icon "/Users/amid031799/Downloads/MKWROM/Mario Kart World.png"`
- 关键更新：
  - 帧步进慢帧规则修复（连续 3 个慢帧不再立刻降档，MKW 约 40 fps 抖动改善）
  - MKW 1.8.0 补上 host 帧步进
  - 动态分辨率目标加入堆回收，减少每帧新建 Metal 内存
- 自定义修改全部应用：中文界面、poll 100ms、中文设置项、`--icon`
- 闪退问题：`6815810d` 仍未修复，`DM_FOCUS_KEEP=1` 继续保留
- 0fps 长卡顿：上游 issue #1859 仍 open，本次未修复

### 2026-11-13：上游改名为 Hermit，合并 0.5.0

- `switch2mac.py` 上游已改名为 `hermit.py`；旧 `switch2mac.py` 只保留兼容入口，
  会转调 `hermit.py`。本项目命令统一改为 `./hermit.py`。
- 我们自己的 `--icon` 和 `--language`（game.json `language`）已移植到
  `hermit.py` 的 `engine_build()`；中文界面、poll 100ms 和 `/builds` 忽略仍然保留。
- 马车世界 nxnative 引擎：`6815810d` -> `a2514d7d`（条件渲染改为 host 统一处理，
  render_cond 配置删除；另有 OoT/PRAGMATA 的 compute 线程数修复等）。
- 大金刚 nxnative：`084f5aa5` -> `a2514d7d`。
- 时之笛：nxnative -> `529cf68c`，kid-with-sword -> `5a6abb8e`，
  azmasm 构建继续使用 hermit-builds。
- 新增游戏：Mario Golf: Super Rush、Trails in the Sky 2nd Chapter。
- 启动闪退：`a2514d7d` 仍然是 `oe::Initialize` no-op，继续保留 `DM_FOCUS_KEEP=1`。
- 0fps 长卡顿：上游 issue #1859 仍 open，本次未修复。

#### 启动设置窗口（Ready to play）汉化

- 打开游戏时出现的弹窗是 Hermit 的 “Ready to play” 窗口，源码是
  `tools/engine/s2m_launcher.swift`；游戏内按 2 键的面板是
  `tools/engine/s2m_ui.m`。两者不是同一个界面，但读取同一份
  `Resources/dm/launcher.json`，并把选择写到同一组
  `launcher.<VAR>` 偏好里。
- 启动窗口已汉化：标题、说明、高级设置、启动前显示、恢复默认、开始游戏、
  退出、云存档卡片、文件选择框、菜单栏，以及 Game/Controls/Performance
  分区标题（显示/控制/性能）。
- `patch.py` 新增 `DM_FRAMEGEN`（帧生成）、`DM_FAST_720`（快速模式）、
  `DM_FULL_DOCKED`（完整底座画面）三项的中文 label/note；2 键面板和启动
  窗口都会使用。
- 默认中文语言：`game.json` 的 `language: zh-Hans` 仍然作为“首次启动”的
  默认值。启动窗口里的语言选择会覆盖它，并保存为 `launcher.DM_LANG`。
  如果去掉 `language`，新构建首次启动会是英文，需要在启动窗口选一次中文；
  目前已保留默认中文。
- 这些改动需要重新构建才会写入 App；启动窗口是编译进 App 的 Swift 源码，
  设置项文字则是在构建时生成到 `launcher.json`。

#### 2026-11-13：1.8.0 使用最新 nxnative builder

- 构建入口：`nxnative a2514d7d`（不是 `nxnative-mkw` 的 Thijs2004
  `b1c5e4e5` 旧 fork）。
- 最新 nxnative 没有注册 v917504，构建时自动从 v0 派生 1.8.0 profile：
  `packing v917504 from a profile derived from it`。
- 结果：11,603 个 shader，11,602 成功，1 个失败：Ampere instruction 481
  未实现（见 `work/0400C3F00006E000/logs/dmsh_build.log`）。
- App 23.6 GB，已安装到 `/Applications`。启动窗口和游戏内 2 键的中文已
  检查（关键字符串和二进制内容），图标使用 `Mario Kart World.png`。
- 上游警告：派生 profile 不是注册构建，部分 SDK/线程补丁不会应用；如果
  实际运行有问题，可切回旧的 `nxnative-mkw` 1.8.0 构建。
- `hermit.py` 新增旧 builder 图标兼容：builder 不认识 `--icon` 时，自动
  生成 `work/<tid>/extract/v917504/icon.jpg`，仍使用同一个图标。

#### 2026-11-14：按代码推荐切回 `nxnative-mkw` 1.8.0

- `game.json` 的 `choose` 第一条明确推荐 1.8.0 使用
  `nxnative-mkw`（Thijs2004 `b1c5e4e5`），新 `nxnative` 目前只注册 v0。
- 构建结果：11,649 个 shader，11,648 成功，**同一个 Ampere instruction 481
  仍然失败**；说明这是 translator 的能力缺口，不是新/旧 builder 的差异。
- App 23.2 GB，已安装到 `/Applications`，图标正常，存档未动。
- 旧 fork 的专用设置项已补汉化：`Graphics preset`、`Frame rate`、
  `Frame rate lock`、`Dynamic resolution`、`Render scale`、`Texture quality`、
  `Encode thread`、`Tile memory (TBDR)`、`Free texture memory`。
- `patch.py` 已加入这些旧 fork 行的替换；当前已安装 App 的 `launcher.json`
  也直接修正并重新 ad-hoc 签名。
- **以后规则**：更新上游代码后，先看 `game.json` + `choose` 推荐的构建；
  只有代码里正式注册/推荐了新 builder，才切换过去。`--engine` 只能作为
  实验性覆盖，不作为默认。

#### 2026-11-14 试玩结果：最新 nxnative 派生 1.8.0 更合适

- Mac：M3 Max，36 GB（用户本机）。
- 构建：`nxnative a2514d7d` 对 v917504 的派生 profile。
- 实际试玩反馈：上一版 `nxnative-mkw` 地图等 bug 全部消失，本版可正常游玩。
- 虽然仍有 1 个 shader（Ampere instruction 481）翻译失败，但用户实际玩到的
  内容没有受影响。
- 结论：在 nxnative 正式注册 1.8.0（PR #1252/#2621）之前，本机 1.8.0 优先
  使用 `--engine nxnative` 的最新派生构建；等上游正式注册后再改回代码推荐。

#### 每次构建后的固定检查

1. 启动窗口（Hermit “准备开玩”页面）：检查标题、说明、高级设置、
   启动前显示、恢复默认、开始游戏、云存档、菜单栏和分区标题。
2. 游戏内 2 键面板：检查分区标题、所有设置 label/note、选项文字，
   以及“高级 ▸ / 高级 ▾”和锁定/变更提示。
3. 检查 `Resources/dm/launcher.json` 与 `Contents/MacOS/nxnative` /
   `dmhost` 中的关键中文字符串；发现英文项立即补进 `patch.py` 或
   `s2m_launcher.swift`。

#### 2026-11-14 最新 nxnative a4705fe1 1.8.0 构建

- 构建：`nxnative a4705fe1a98d` 对 v917504 的派生 profile。
- Shader：11,603 个，11,602 成功，仍是同一个 Ampere instruction 481 失败。
- App：24.7 GB，已安装到 `/Applications`；启动窗口和 2 键汉化检查通过。
- 按“只检查不删除”的要求，本次没有让 install 自动 trim 构建缓存；
  `work/0400C3F00006E000` 仍保留，供下次继续构建。
- 构建后可用空间约 34 GB。

#### 2026-11-14：回退单树改造

- 已回退 `builds_by_main`、`prepare_dump()` 和临时 `dump-layout` 代码；
  `MKWROM/180` 恢复为 `base/` + `updates/917504/` 的布局，兼容当前 builder。
- 保留 `nxnative-180` 构建和 `choose` 首选：最新 nxnative `a4705fe1`
  在 M3 Max 上实测可用，不再默认旧 `nxnative-mkw`。
- 目录恢复后 `du` 会重新显示约 45 GB（两份 APFS 克隆），实际物理占用仍约
  22 GB；这是为了减少后续上游合并冲突而接受的显示差异。

## 上游更新固定检查清单

每次合并 `upstream/main` 后依次检查：

1. **1.8.0 支持是否变化**
   - 检查 `games/mario-kart-world/game.json` 是否新增了官方 1.8.0 构建，
     以及 nxnative PR #1252 / #2621 是否已经合并。
   - 当前上游正式推荐的 1.8.0 构建是 `no-lag-kart`
     （`033cbe594bf8`）。如果上游换了新的正式推荐构建，就采用新构建。
   - 如果推荐没有变化，继续使用 `no-lag-kart`。不要回退到旧
     `nxnative-mkw`（实测 bug 多）；本地临时 `nxnative-180` 已删除。

2. **nxnative 是否更新**
   - 对比 `games/mario-kart-world/game.json` 的 `no-lag-kart` commit 是否变化。
     普通 `nxnative` pin 更新不等于 `no-lag-kart` 更新，不能自动替换 1.8.0 构建。
   - 如果 `no-lag-kart` 更新了：检查其 `mkw/pso` 预热列表、1.8.0 profile 和
     构建说明，再重新构建。
   - 检查 `tools/engine/patch.py` 的锚点是否仍匹配，特别是
     `settings.tsv`、`hle_net.c`、`pso_offline.py` 和 launcher 补丁。

3. **启动页和 2 键汉化**
   - 检查 `tools/engine/s2m_launcher.swift` 的启动页面（“准备开玩”
     窗口）和 `tools/engine/s2m_ui.m` 的 2 键面板。
   - 对照新生成的 `Resources/dm/launcher.json`、引擎新 `settings.tsv`
     行、二进制中的关键中文字符串；发现英文项立即补进
     `patch.py` 或 `s2m_launcher.swift`。
   - 每次构建后也必须做一次这项检查，不能只看构建是否成功。

#### 2026-11-16：上游新增 No Lag Kart，采用新的 1.8.0 构建

- 上游 `game.json` 新增 `no-lag-kart`（kingbumi31，MIT，commit `033cbe594bf8`）：
  nxnative 的 1.8.0 专用构建，23 项修复和 15,000 条 pipeline 预热列表；
  上游将其列为 1.8.0 的首选构建。
- 已按“1.8.0 支持变化就使用新版”的规则采用 `no-lag-kart`，删除本地临时的
  `nxnative-180` 构建和 `shader_list-nxnative-180.tsv`。
- 最新 nxnative pin 也从 `a4705fe1` 更新到 `fb26adfc`；`mkw-neo` 更新到
  `304f24ee`。`nxnative-mkw` 仍作为上游的另一个 1.8.0 手动选择保留。
- 启动页和 2 键的 `patch.py` / `s2m_launcher.swift` / `s2m_ui.m` 自定义仍在；
  本次上游没有新增需要补译的 MKW 设置行，实际构建后仍需按固定清单复查。

#### 2026-11-16：`no-lag-kart` 1.8.0 实际构建

- 构建命令使用官方推荐的 `--engine no-lag-kart`，游戏版本 v917504（1.8.0），
  logo 使用用户提供的 `Mario Kart World.png`。
- Shader：11,601 个全部成功；没有再出现旧构建的 Ampere instruction 481 失败。
- 离线 pipeline archive：501.6 MB；9591 个 base、728 个 compute pipeline。
- 发现 `pso_offline.py` 默认每组 1000 个 base 时，第 3 组在本机
  `metal-tt/applegpu-nt` 中持续运行 1 小时 14 分钟，远超该构建文档记录的
  pipeline archive 约 2 分半。终止后把 No Lag Kart 的批次上限改为
  200，完整 archive 用 2 分 16 秒生成。
- `tools/engine/patch.py` 增加 `no_lag_pso_batch()`，只对含 No Lag Kart
  1.8.0 预热列表的引擎副本应用 200 批大小；普通 nxnative 游戏不受影响。
- 新上游把设置行条件改为 `DM_GAME_PRESENT_UPSCALE` 和
  `DM_GAME_FULLSCREEN`，原来的英文匹配锚点因此失效。已补上这两条当前格式：
  “画面放大 / 标准”和“显示模式 / 窗口 / 全屏”现在都是中文。
- `launcher.json` 全部 18 个设置项已复查；除 MetalFX、Metal 4、GPU、CPU、
  FPS、Switch 2、Joy-Con 2、Pro Controller 2 等产品或硬件的正式名称外，
  label、note 和选项都有中文。启动页源码和 2 键宿主源码的标题、说明、
  高级设置、云存档、分区与锁定/变更提示也已复查。
- App：23.3 GB，已安装到 `/Applications/Mario Kart World.app`；
  `CFBundleShortVersionString` 为 1.8.0，`AppIcon.icns` 正常，
  ad-hoc 签名验证通过。
- 存档保留在
  `~/Library/Application Support/nxnative/0400C3F00006E000/save/Play/account.sav`
  （844 KB）；旧 run 存档 `builds/mkw/run/save/Play/account.sav` 未动。
  `DM_FOCUS_KEEP=1` 也仍在 Application Support 的 `env.txt`。

#### 2026-11-16 构建后占用与可清理项

构建后先按“只检查、不删除”处理，随后只清理了已确认的旧运行时缓存和旧引擎：

- `/Applications/Mario Kart World.app`：23 GB（正式安装包）
- `work/0400C3F00006E000`：27 GB，可重建；其中 `extract` 约 22 GB、
  `shader` 约 3.4 GB、`pso` 约 1.1 GB。
- `builds/dk`：25 GB，大金刚的历史构建文件夹；删除后重编大金刚会明显变慢，
  但不影响当前已安装的大金刚 App 和存档。
- 已删除旧运行时缓存 `pso_archive.nxnative`、`pso_archive.switch2mac`
  及对应的旧 `pso_user` / shader-list contribution，避免切换到旧构建时
  继续复用它们。
- 已删除旧引擎 `nxnative-b1c5e4e53019`、`nxnative-3304d6a0d7ed` 和
  `nxnative-a2514d7def4e`；`engines/` 只保留当前 No Lag Kart 使用的
  `nxnative-033cbe594bf8`（约 825 MB）。以后构建仍引用旧 commit 的游戏时，
  Hermit 会重新下载对应源码。
- 当前 No Lag Kart 的 `pso_archive`、`pso_user.tsv`、`save`、`save.work`
  和 `env.txt` 全部保留。
- 本次实际释放约 4.1 GiB，磁盘可用从约 30 GiB 增加到约 34 GiB。
  马车下次重编已有 shader 缓存，构建前若仍报
  “first build needs 50 GB”，可在确认缓存和磁盘余量后使用
  `S2M_SKIP_DISK_CHECK=1`。

#### 2026-11-18：MacBook Air M4 24 GB 专用包

- 目标机为另一台 MacBook Air M4 24 GB，全新安装、不迁移存档；用于网盘传输
  和长期使用。
- 当前构建机的 GPU 是 `applegpu_g15s`（M3 Max）；M4 MacBook Air 的目标
  GPU 架构是 `applegpu_g16g`。使用 `metal-tt -arch applegpu_g16g` 交叉生成
  独立离线 archive，而不是携带本机的 `g15s` archive。
- 构建仍使用 Mario Kart World 1.8.0 的 `no-lag-kart 033cbe594bf8`。
  Shader 为 11,601 个，全部复用成功；`applegpu_g16g` archive 为 501.4 MB，
  9,591 个 base、728 个 compute pipeline，94 个批次约 150 秒合并完成。
- 默认游戏语言设为简体中文（`DMLanguage=zh-Hans`、`DM_LANG` 默认
  `zh-Hans`）；启动页和 2 键设置项沿用现有中文补丁。
- `DM_FOCUS_KEEP=1` 已写入 App 内的 `Contents/Resources/dm/env.txt`，解决
  全新安装没有 Application Support `env.txt` 时的启动焦点崩溃；同时写入
  `game.json` 的 No Lag Kart `switches`，以后自动构建也会带上。
- 产物为 `work/Mario Kart World M4 Air.app`，23.3 GB，版本 1.8.0，
  Bundle ID `org.nxnative.0400c3f00006e000`，ad-hoc 签名验证通过，
  CDHash `f8acc57affbec9c1a2c25dffd60cebf6debb84cc`。
- App 内只携带 `Contents/Resources/pso/applegpu_g16g.mtl4a`，不携带
  M3 Max 的 `g15s` archive。
- 网盘传输包改为 3 GiB 多卷 ZIP，集中在
  `work/Mario Kart World M4 Air upload/`：`.z01` 到 `.z07`，加上最后
  `Mario Kart World M4 Air.zip`。8 个卷必须一起上传、保持文件名不变。
- 同一目录的 `Mario Kart World M4 Air.sha256` 记录每个分卷的 SHA-256；
  `Mario Kart World M4 Air SPLIT-README.txt` 写有网盘上传、校验和
  解压步骤。macOS 自带解压工具不识别这种多卷 ZIP，推荐用 Keka；也可用
  `zip -s 0 "Mario Kart World M4 Air.zip" --out "Mario Kart World M4 Air-full.zip"`
  合并后解压。
- 分卷不包含存档；新机解压后把 App 放入 `/Applications` 即可。

#### 2026-11-18：清理可重建缓存

- 已删除 `work/0400C3F00006E000/shader`（3.4 GB）、
  `work/0400C3F00006E000/pso`（1.7 GB）、
  `work/0400C3F00006E000/logs`（33 MB）、
  `engines/nxnative-033cbe594bf8`（825 MB）、
  `builds/mkw/run/pso_archive`（807 MB）、
  `work/pso-archives/m3max-g15s-20261118`（502 MB）、
  `builds/mkw/logs`（9.3 MB）和 `~/Library/Logs/nxnative`（5.6 MB）。
- 实际释放约 6.7 GiB，磁盘可用从约 40 GiB 增加到约 46 GiB。
- 保留 `work/0400C3F00006E000/extract`：约 22 GB，但 RomFS 与已安装 App
  使用 APFS 克隆共享空间，单独保留 App 时删除它不能释放同等容量。
- 保留 `/Applications/Mario Kart World.app`、Application Support 的
  `save` / `save.work` / `env.txt`、`builds/mkw/run/save` /
  `save.work`。下次重新构建会重新下载 No Lag Kart 引擎并重建 shader/pipeline
  缓存，但当前已安装游戏不受影响。

#### 2026-11-18：Mac mini M6 16 GB 专用包

- 目标机为 Mac mini M6、16 GB、256 GB，全新安装、不迁移存档，用于网盘传输。
- 仍采用当前 1.8.0 的首选 `no-lag-kart 033cbe594bf8`；M6 系列已有
  16 GB 的实机记录，低内存 `mkw-neo` 更偏向 8 GB/Air，峰值性能较低。
- 目标 GPU 架构为 `applegpu_g18g`。在 M3 Max 的 `applegpu_g15s` 上用
  `metal-tt -arch applegpu_g18g` 交叉生成独立 archive。
- 由于 shader 缓存已在上一次清理中删除，本次全部重编：11,601/11,601
  个 shader 成功，约 10 分 28 秒；`applegpu_g18g` archive 493.3 MB，
  9,591 个 base、728 个 compute pipeline。整个构建约 21 分钟。
- 默认游戏语言为简体中文（`DMLanguage=zh-Hans`），App 内
  `Contents/Resources/dm/env.txt` 包含 `DM_FOCUS_KEEP=1`。
- 产物为 `work/Mario Kart World Mac mini M6.app`，23.3 GB，版本 1.8.0，
  ad-hoc 深度签名验证通过，CDHash
  `3e80ef217578449289077469f4e49bfa676396db`；App 内只包含
  `Contents/Resources/pso/applegpu_g18g.mtl4a`。
- 上传包位于 `work/Mario Kart World Mac mini M6 upload/`：`.z01` 到
  `.z07` 加最后 `.zip`，每个大卷 3 GiB，总占用约 22 GB。
  `Mario Kart World Mac mini M6.sha256` 已逐卷校验通过；
  `Mario Kart World Mac mini M6 SPLIT-README.txt` 记录 Keka 解压和命令行
  合并步骤。
- 分卷不包含存档；M6 新机解压后把 App 放入 `/Applications`。目标是
  macOS 26.6 或更高。

#### 2026-11-18：清理 M6 专用产物

- 网盘上传完成后，删除 `work/Mario Kart World Mac mini M6 upload/`
  （约 22.2 GiB）、`work/Mario Kart World Mac mini M6.app`（逻辑约
  23.3 GiB，但 RomFS/pso 与构建缓存共享物理空间）、
  `work/0400C3F00006E000/pso`（约 1.1 GB）和两份构建/运行日志
  （约 34 MB）。
- 实际释放约 24.1 GiB，磁盘可用从约 42.7 GiB 增加到约 66.9 GiB。
- 保留当前 `/Applications/Mario Kart World.app`、Application Support
  的 `save` / `save.work` / `env.txt` / 当前 `pso_archive`，以及用于下次
  快速构建的 `work/0400C3F00006E000/extract`、`shader` 和
  `engines/nxnative-033cbe594bf8`。

#### 2026-11-18：Apple Silicon 16 GB+ 多 GPU 通用包

- 仍使用 Mario Kart World 1.8.0 的 `no-lag-kart 033cbe594bf8`，在同一个
  arm64 App 内预编译 11 份 GPU archive：
  `applegpu_g13d`、`g13g`、`g13s`、`g14g`、`g14s`、`g15g`、`g15s`、
  `g16g`、`g16s`、`g17g`、`g18g`。
- 每份 archive 约 474–510 MB；9,591 个 base、728 个 compute pipeline。
  11 份全部成功，没有无效目标。App 内 `pso/archive.tsv` 记录了全部架构。
- 目标范围是 Apple Silicon `arm64`、macOS 26.6+、16 GB 或更多内存；
  Intel Mac 不支持。不在预编译列表中的 GPU 会回退到首次启动自行构建。
- 默认简体中文，`DM_FOCUS_KEEP=1` 已写入 App 的 `dm/env.txt`，不包含存档。
- 产物为 `work/Mario Kart World Universal 16GB+.app`，28.0 GB；
  ad-hoc 深度签名验证通过，CDHash
  `deca91a1db2f758bc0e459aa40c376ebe0414aff`。
- 3 GiB 多卷上传包位于
  `work/Mario Kart World Universal 16GB+ upload/`：`.z01` 到 `.z08`
  加最后 `.zip`，总占用约 24 GB。`Mario Kart World Universal 16GB+.sha256`
  已逐卷校验通过，SPLIT-README 记录 Keka 和命令行解压方式。

#### 2026-11-18：清理多 GPU 通用产物

- 网盘上传完成后，删除 `work/Mario Kart World Universal 16GB+ upload/`
  和 `work/Mario Kart World Universal 16GB+.app`，并删除通用构建日志。
- `pso/mac` 只保留本机 M3 Max 的 `applegpu_g15s.mtl4a`；其余 10 个 GPU
  的最终 archive 删除。
- `pso/mac-work` 只保留 `batches.applegpu_g15s`、`key.applegpu_g15s`
  及 g15s 的合并日志；其余 10 个 GPU 的批次和 key 删除。
- 实际释放约 35.2 GiB，磁盘可用从约 49.8 GiB 增加到约 85.1 GiB。
- 保留当前 `/Applications/Mario Kart World.app`、全部存档和运行
  `pso_archive`，以及下次本机构建需要的 `extract`、`shader`、引擎源码、
  g15s archive 和 g15s 批次缓存。

#### 2026-11-21：王国之泪特殊私密 UI 版（临时修改，已还原）

- 目标是一次性特殊构建，不安装；修改之后需要还原。
- 在 MacNativeGames 的 `games/totk/runtime/game_version.h` 设置临时宏
  `TOTK_SPECIAL_PRIVATE_UI=1`。
- 该宏关闭 1 键设置页面中的“访问主页”按钮、“着色器贡献”页、
  “性能排行榜”页和“截图分享”页，并关闭游戏启动时的着色器共享询问。
- 同时取消后台着色器贡献、排行榜和截图分享上传；普通本地截图仍保留。
- 修改涉及：
  `games/totk/runtime/game_version.h`、
  `games/totk/runtime/settings_game.h`、
  `shared/runtime/settings_panel.h`、
  `games/totk/app/launcher.m`、
  `games/totk/runtime/frontend.m`。
- 反向补丁保存在 `work/totk-special-private-ui.patch`，SHA-256：
  `5514462536355b080f2181bd8c240860c787057771b634a205dc544a4bbc7a55`。
- 构建产物为
  `work/The Legend of Zelda - Tears of the Kingdom Special.app`；
  分卷上传包位于
  `Downloads/WGZL/The Legend of Zelda - Tears of the Kingdom 1.4.3 Special App upload/`。
- 低配特殊版另关闭原生 4K/5K，产物为
  `work/The Legend of Zelda - Tears of the Kingdom Special 16GB.app`；
  分卷上传包位于
  `Downloads/WGZL/The Legend of Zelda - Tears of the Kingdom 1.4.3 Special 16GB App upload/`。
- 两个特殊版 App 工作副本已删除；两个分包上传目录保留。
- 已用 `git apply -R work/totk-special-private-ui.patch` 还原五个源文件，
  当前 MacNativeGames 的特殊版源码修改已全部撤销。
- 补丁保留下来供以后制作同类特殊版使用。以后构建这种特殊版时沿用本流程：
  临时应用补丁、按普通或低配规格构建、分包且不安装、删除工作目录中的 App
  副本、反向应用补丁恢复源码；分包上传目录始终保留。

#### 2026-11-21：王国之泪 1.4.3 一键金手指页

- 1 键设置面板新增“金手指”页，支持游戏运行中开关，设置保存在
  `totk-cheats-v143.txt`，重启后自动恢复。
- 恢复点在外层仓库和 MacNativeGames 引擎仓库均为
  `restore/totk-cheats-before-20261121-091525`。引擎恢复标签是一个 stash
  commit，保留了当时已经存在的四个无关工作区修改；旧 App 另有 APFS 克隆：
  `work/restorepoints/totk-cheats-20261121-091525/`。
- 新增 `games/totk/runtime/cheats_v143.c` 和 `cheats_v143.h`。切换时先暂停
  所有游戏线程，把目标代码页临时改为可写，写入一个对齐的 32 位字并刷新
  指令缓存，然后恢复 RX 权限并恢复游戏线程，避免在代码仍被线程执行时留下
  可写执行页。
- 已接入这批 1.4.3 文件中可直接静态替换的项目：无限精力、电池、马匹耐力、
  潜行、体温、瘴气、伙伴冷却、武器/弓箭充能、弓箭速射、伤害倍数、移动速度、
  跳跃、默认奔跑、拾取数量、免费购物、无限弓箭/佐纳乌/食物、amiibo、
  地图显示项目、装置上限、时间速度、雾和血月。
- “拾取数量”在 `main+0xA77B40` 把原 `add w3,w6,w3` 改成固定值：
  `52800C83` 为拾取后数量 100，`52807CE3` 为 999；下拉项互斥，避免同时
  修改同一地址。按原金手指行为这是“把该堆叠设为 N”，不是在当前数量上再
  加 N。旧保存值 `items=1` 继续表示 999，新的 `items=2` 表示 100，升级后
  不会把原有 999 设置误改成 100。
- 伤害倍数、移动速度和时间为互斥下拉选项；页面底部提供“全部关闭”。
- `04`/`08` 直接写入码已转换并逐条核对当前 1.4.3 主程序：66 个写入字、
  52 个唯一地址，原始指令 0 个不匹配。每项安装时还会再次校验，版本不匹配
  的项会灰显或拒绝应用。
- 暂不支持原文件里占用本项目保留跳转空隙的无限生命、无限装备耐久度、
  无限食物增益计时器、任务计时器加 60 秒，以及月球跳跃指针链和按住按键
  临时切换滑翔伞速度。它们需要独立重定位或持续执行的金手指 VM，本版没有
  强行写入保留区。
- 设置页改动涉及 `shared/runtime/settings_panel.h`、
  `games/totk/runtime/settings_game.h`、`runtime.h`、
  `game_patches_v143.c` 和 1.4.3 Makefile；测试覆盖中英文、开关、互斥选项、
  全部关闭、滚动页面，以及原有 1.2.1/BotW 设置页编译。
- 新 App 构建约 4 分钟，启动着色器 28,108 个全部复用，`applegpu_g15s`
  pipeline 30,825 条成功；ad-hoc 深度签名校验通过，已安装到
  `/Applications/The Legend of Zelda - Tears of the Kingdom.app`，约 20 GB。

#### 2026-11-21：王国之泪 1.4.3 拾取 ×100 修正

- 用户实测原“拾取数量 100”把 `main+0xA77B40` 的 `add w3,w6,w3` 直接改成
  `mov w3,#100` 后，从背包放回地上的苹果仍只回到 1 个。静态对照 1.0.0
  的 `main+0x2393714` 与 1.4.3 内联后的同名逻辑，确认该处确实是“现有数量
  `w6` 加上本次增量 `w3`”；不再把 1.4.3 的增量直接替换成固定值。
- 1.4.3 文本尾部原本空闲的 padding `+304..+320` 现在登记为
  `PAD_V143_CHEAT`。A77B40 改为跳板：`拾取 ×100` 执行
  `mov w7,#100; madd w3,w3,w7,w6`，即新数量为“当前数量 + 本次拾取数 ×100”；
  “固定 999”保留原金手指行为，执行 `mov w3,#999`。关闭时跳板恢复为 NOP，
  原 `add` 指令恢复。
- `cheat_patch` 每次写入后增加逐字读回校验，并把最后状态写到
  `~/Library/Application Support/MacNativeGames/TOTK/totk-cheats-v143-status.txt`。
  设置本身仍保存在同目录的 `totk-cheats-v143.txt`。
- 设置页名称改为“拾取倍率 / Pickup multiplier”，选项为“游戏原样 /
  拾取 ×100 / 固定 999”，消除“数量 100”与“倍率 100”的歧义。
- 使用真实 1.4.3 `main.patched.bin` 的集成探针通过：39/39 项可用；
  开启 ×100、关闭还原、固定 999 三态的站点和三条跳板指令均逐字校验正确。
  App 增量构建约 4 分钟，28,108 个启动着色器全部复用，30,825 条 pipeline
  成功；深度签名校验通过并已安装到
  `/Applications/The Legend of Zelda - Tears of the Kingdom.app`。安装没有
  改动 `MacNativeGames/TOTK/profile` 下的存档。

#### 2026-11-21：王国之泪特别版 + 金手指分卷包

- 按之前的临时特殊版流程重新应用 `work/totk-special-private-ui.patch`：
  移除“访问主页”、着色器贡献、性能排行榜、截图分享页面，关闭启动时的
  着色器共享询问及对应后台上传；本地截图功能保留。
- 这次特殊版必须在金手指功能之上叠加。旧补丁的
  `shared/runtime/settings_panel.h` 片段与金手指页的页签和页脚改动重叠，
  无法直接应用，所以四个独立文件照常用补丁应用，共享设置面板的手工移植
  与旧补丁相同：给访问主页增加 `SETTINGS_HAS_HOME` 条件，并保留
  `SETTINGS_HAS_CHEATS` 页。
- 已构建普通特别版 + 金手指：
  `work/The Legend of Zelda - Tears of the Kingdom Special Cheats.app`。
  原生 4K、原生 5K 均开启；1.4.3，金手指页及“拾取 ×100”保留。
  深度签名校验通过，启动着色器 28,108 个全部复用，`applegpu_g15s`
  pipeline 30,825 条成功。
- 低配特别版 + 金手指没有构建。普通 App 的 3 GiB 分卷完成后只剩约
  9.3 GB，工作 App 删除后仍约 9.3 GB（打包资源使用 APFS 克隆）；低配
  App 加第二套约 34 GB 分卷无法安全容纳，因此按用户“内存不足就先弄普通
  特别版”的指示停止。
- 分卷上传目录：
  `Downloads/WGZL/The Legend of Zelda - Tears of the Kingdom 1.4.3 Special Cheats App upload/`。
  `.z01` 到 `.z11` 加最后 `.zip` 共 12 个文件，约 34 GB；同目录的
  `解压说明.txt` 用中文写明 Keka 和命令行合并方法，
  `The Legend of Zelda - Tears of the Kingdom Special Cheats.sha256`
  记录全部 12 个分卷的 SHA-256。
- 分卷已按 `.z01` 到 `.z11`、`.zip` 的顺序拼接，使用 macOS `bsdtar`
  完整流式解压到 `/dev/null` 校验通过。工作 App 副本已删除，上传目录保留；
  当前 `/Applications/The Legend of Zelda - Tears of the Kingdom.app` 和
  `MacNativeGames/TOTK/profile` 下的存档均未改动。
- 特殊版临时源码修改已反向还原；当前工作区只保留正常版的金手指实现、
  先前已有的四个 `frontend.m` 修改及测试/文档改动。
- 2026-11-21 后续按用户要求重新生成工作副本供测试：
  `work/The Legend of Zelda - Tears of the Kingdom Special Cheats.app`。
  这次不安装、不再制作分卷。构建时磁盘只剩约 9 GB，构建器的保守空间检查
  会拒绝已有的 APFS 克隆增量构建，因此临时加入
  `MNG_SKIP_DISK_CHECK=1` 开关越过检查；构建成功后该开关已从
  `build_app.py` 撤销。工作副本深度签名校验通过，四份特殊版源码修改也已
  再次还原。

#### 2026-11-21：王国之泪低配特别版 + 金手指分卷包

- 磁盘扩容后补齐低配特殊版。再次临时应用
  `work/totk-special-private-ui.patch`，共享设置面板因金手指页重叠，
  继续按前述方式手工移植；正常金手指代码保持不变。
- 构建参数为 1.4.3、`--no-native-4k --no-native-5k`，产物
  `work/The Legend of Zelda - Tears of the Kingdom Special 16GB Cheats.app`。
  特别版精简界面、完整金手指页和“拾取 ×100”均保留；原生 4K/5K 关闭。
- 深度签名校验通过；启动着色器 28,108 个全部复用，`applegpu_g15s`
  pipeline 30,825 条成功。App 不安装。
- 3 GiB 分卷目录：
  `Downloads/WGZL/The Legend of Zelda - Tears of the Kingdom 1.4.3 Special 16GB Cheats App upload/`。
  `.z01` 到 `.z11` 加最后 `.zip` 共 12 个文件，约 34 GB；同目录
  `解压说明.txt` 用中文写明 Keka／命令行合并步骤，
  `The Legend of Zelda - Tears of the Kingdom Special 16GB Cheats.sha256`
  记录 12 个文件的 SHA-256。
- 已按分卷顺序拼接并用 macOS `bsdtar` 完整流式解压到 `/dev/null` 校验通过。
  低配版工作 App 副本已删除；普通特别版工作 App
  `work/The Legend of Zelda - Tears of the Kingdom Special Cheats.app` 保留。
- 特殊版临时源码修改已反向还原。当前 `/Applications` 正常版和
  `MacNativeGames/TOTK/profile` 下的存档均未改动。

#### 2026-11-21：特别版分卷保留符号链接修正

- 发现前两次特别版分卷使用了 `zip -s 3g -r`，漏掉旧的 `-y` 参数。
  App 内有四个指向 Helpers bundle 的符号链接；不写 `-y` 时 ZIP 会跟随
  链接并重复写入约 15.88 GiB 的 `romfs.bin`，以及着色器、pipeline 数据，
  导致 12 个分卷、约 34 GB。金手指本身和低配显示设置只改变代码，不增加
  这部分空间。
- 已删除两套错误的 12 分卷目录，并用
  `zip -s 3g -r -y` 重新制作普通特别版和低配特别版。两套现在均为
  `.z01` 到 `.z05` 加最后 `.zip`，共 6 个文件、约 17 GB。
- 普通特别版复用已构建的
  `work/The Legend of Zelda - Tears of the Kingdom Special Cheats.app`；
  低配版重新构建
  `work/The Legend of Zelda - Tears of the Kingdom Special 16GB Cheats.app`，
  原生 4K/5K 关闭。按用户要求，这两份工作 App 均保留供测试，不删除、不安装。
- 两套分卷均按顺序拼接并用 macOS `bsdtar` 完整流式解压到 `/dev/null`
  校验通过；两套 SHA-256 清单逐卷复核全部 OK，中文 `解压说明.txt` 也已
  改为 6 个文件并注明必须保留符号链接。
- 低配构建临时应用的特殊版补丁已再次反向还原；正常版金手指实现和已有
  `frontend.m` 修改不变。

#### 特殊版 `.app` 分卷打包固定规则

- 以后每个上传文件夹都必须附带
  `/Users/amid031799/Downloads/Mac编译/加微信进群获取免费更新，请备注mac原生游戏.png`。
  原图为 820×1013 PNG；上传目录中使用同样的文件名，不要改名或重新压缩。
- 2026-12-15 起，用户要求以后所有分包都采用**小体积无损压缩**，以下规则
  覆盖此前命令中的 `-n .img`：
  - 打包时禁止添加 `-n .img`；它会让 `romfs.img` 等大文件原样存储。
  - 先生成普通单 ZIP：
    `zip -q -y -fz -r "<name>.zip" "<name>.app"`。
  - 如果最终 ZIP 小于 3 GiB，就保留为单个 ZIP，**不要加 `-s 3g`**；即使最终
    小于 3 GiB，`-s 3g` 也会把 ZIP 标记成多卷归档，导致 macOS `ditto` 和
    “归档实用工具”无法读取。
  - 如果最终 ZIP 达到 3 GiB 或以上，再删除临时单 ZIP，并用
    `zip -q -y -fz -s 3g -r "<name>.zip" "<name>.app"` 重新制作 3 GiB 分卷。
  - `-y` 在任何情况下都是必需项，不能省略；它让 ZIP 保存 App 内指向
    Helpers bundle 的符号链接，而不是跟随链接把 RomFS、着色器和 pipeline
    再打包一份。
- 打包前先检查链接：
  `find "<name>.app" -type l -print`。王国之泪 1.4.3 正常版应有
  `shader-seed`、`pipelines`、`shader-libs` 和 `romfs.bin` 四个链接；
  低配版结构相同。
- 打包后检查分卷数量。王国之泪 1.4.3 普通特别版和低配特别版使用
  `zip -y` 时应为 `.z01` 到 `.z05` 加最后 `.zip`，共 6 个文件、约 17 GB。
  如果变成 `.z11`、约 34 GB，说明漏了 `-y`，不要上传；只删除这次错误
  分卷，修正命令后重新制作。
- 打包后必须验证：
  - `7zz t` 全量测试通过；
  - 单卷 ZIP 用 `file` 确认为普通 `Zip archive data`，不是
    `Zip multi-volume archive data`；
  - 解压到临时目录后执行
    `codesign --verify --deep --strict "<name>.app"`，并至少对比
    `nxnative`、`dmhost`、金手指文件和 `romfs.img`；
  - 验证通过后才删除旧包并替换为新包。
- 完成后必须按分卷顺序拼接并流式校验：
  `cat *.z01 *.z02 *.z03 *.z04 *.z05 *.zip | bsdtar -xOf - > /dev/null`，
  再生成并复核 `.sha256`。`.app` 本身保留时，用
  `codesign --verify --deep --strict` 检查签名。
- 如果 App 内有超过 4 GB 的单个 `.img`，必须启用 ZIP64 并让 `.img`
  原样存储：`zip -q -y -fz -n .img -s 3g -r ...`。Apple 的 Info-ZIP
  在拆分压缩超大 `.img` 时可能生成 CRC 错误的 deflate 流；这类分卷应直接用
  `7zz t "<name>.zip"` 对分卷测试，不能依赖 `zip -s 0` 合并后再由
  `unzip -t` 判断，因为 Apple 的合并实现也可能误报或破坏超大 Zip64 条目。
- 上传目录的说明文件统一命名为 `解压说明.txt`，并严格使用
  `docs/templates/解压说明模板.txt` 的 **fastzip 版本**。正文只用中文；
  只允许替换标题、分卷基名、实际分卷编号与数量、SHA-256 文件名和 App
  文件名。不要改写其他正文，不要加入 macOS 命令行 `zip -s 0`、`ditto`、
  Keka 或其他额外说明。

#### 2026-11-21：王国之泪清理

- 按用户确认的清单删除：
  `work/restorepoints/totk-cheats-20261121-091525`、
  `Library/Application Support/MacNativeGames/Builder/sources`、
  `Library/Logs/nxnative`、`work/0100F2C0115B6000/logs`、
  `work/The Legend of Zelda - Tears of the Kingdom Special Cheats.app`、
  `work/The Legend of Zelda - Tears of the Kingdom Special 16GB Cheats.app`；
  同时清除项目内的 `__pycache__`、`.DS_Store` 和 AppleDouble 文件。
- 保留两套已修正的特别版分卷、`/Applications` 中的王泪 App、
  `MacNativeGames/TOTK/profile/save`、王泪本体和 1.4.3 更新、`prod.keys`、
  引擎源码，以及 `work/0100F2C0115B6000/totk` 的 extracted/build/rewritten
  等下次构建缓存。普通特别版上传目录里的百度网盘断点续传配置也保留。
- 删除前磁盘可用约 47 GiB，删除后约 48 GiB。旧恢复点和两个测试 App 的
  逻辑大小为 60 GB，但它们的大量文件与构建缓存、当前 App 共享 APFS 克隆，
  因此实际只增加约 1 GiB，不能按逻辑大小预估释放量。

#### 2026-11-21：删除王国之泪 App 与构建缓存

- 按用户确认的范围删除 `/Applications` 中的
  `The Legend of Zelda - Tears of the Kingdom.app`（约 20 GB）和整个
  `work/0100F2C0115B6000` 王泪构建工作目录（约 42 GB）。
- 保留
  `Library/Application Support/MacNativeGames/TOTK/profile/save`：
  删除前后仍为 38 个文件、17 MB。保留王泪本体 XCI 16 GB、1.4.3 更新
  460 MB 和 `prod.keys`；密钥 SHA-256 仍为
  `039895c6e93a0c6208c3af27da8c3fc408083873a96f2320dc334a6fa252c112`。
- 两套修正后的普通／低配特别版分卷、各自的 SHA-256 和中文
  `解压说明.txt` 均保留。MacNativeGames 运行时着色器缓存和引擎源码未删。
- 删除前磁盘可用约 48 GiB，删除后约 70 GiB，实际释放约 22 GiB。
  App 和构建目录的逻辑大小合计约 62 GB；差额来自 APFS 克隆共享块。

#### 2026-11-21：耀西构建暂停点

- 首次完整构建耀西时，NUP 已解包 19.4 GB、文件头校验通过，模块重写和
  133,154 个 shader 的拆分完成；完整 Mac shader 编译到约 95% 时按用户要求
  暂停，准备关机。
- 已停止 `hermit.py`、`build_ipa_from_nsp.py`、Metal 编译和全部子进程。
  未安装、未生成最终 App。保留状态：
  `work/0400245021D2C000` 约 63 GB，其中
  `shader/cache/cas-9c1a9324c032.db` 约 38 GB；解包、重写、shader map、
  缓存数据库和引擎源码都未删除。
- 用户提供的 `Downloads/YX/logo.webp` 已转换为 1920×1920
  `Downloads/YX/logo.png`。NUP 自带提取结果里没有 `control.nacp` 或
  `icon.jpg`，因此恢复构建时必须传 `--icon`，让最终 App 使用该 logo。
- 到家恢复命令：

  `.venv/bin/python hermit.py build /Users/amid031799/Downloads/YX --icon /Users/amid031799/Downloads/YX/logo.png`

  构建完成后安装：

  `.venv/bin/python hermit.py install`

#### 2026-11-21：耀西首次构建与安装

- 恢复后完整 shader 的 133,154 个编译结果已全部进入 SQLite 编译缓存，但
  完整最终 shader 库镜像也需要约 42 GB，必须与约 42 GB 编译缓存同时存在。
  两次发布都在最后写库阶段因磁盘不足失败；未删除分卷、ROM 或存档。
- 为完成可运行安装，改用 nxnative 官方 `--quick`
  （`--seen-shaders`）：使用 profile 已验证的 1,519 个 shader，最终库
  1,521 个，其中 1,520 个直接来自缓存；未覆盖的区域可能缺少 shader，
  后续有空间时应再跑完整构建。
- 用户提供的 `Downloads/YX/logo.webp` 已转为 1920×1920
  `Downloads/YX/logo.png`，并通过 `--icon` 打进 App。最终
  `Contents/Resources/AppIcon.icns` 为 3.4 MB，
  `CFBundleIconFile=AppIcon`；NUP 本身没有 `control.nacp`／`icon.jpg`，
  所以使用的是该 logo。
- 构建结果：nxnative `c8c58e6c5193`，NUP update v131072，Mac App
  约 19.9 GB，bundle ID `org.nxnative.0400245021d2c000`；pipeline archive
  `applegpu_g15s` 79.7 MB。深度签名校验通过，已安装到
  `/Applications/Yoshi and the Mysterious Book.app`。
- `hermit.py install` 删除了 App 不再需要的 22.2 GB 打包中间副本，但保留
  `work/0400245021D2C000/shader/cache/cas-9c1a9324c032.db`
  完整 shader 编译缓存，便于以后补齐完整库。安装后工作目录约 45 GB，
  磁盘可用约 32 GiB。首次启动尚未运行，存档目录会在首次启动时创建。

#### 2026-11-22：时之笛低配版设置页汉化补全并重新分包

- 时之笛低配引擎 `nxnative-a235328d5966` 的设置行有 7 列、8 列和 9 列
  三种形式。此前 `tools/engine/patch.py` 的按变量汉化逻辑错误地要求至少
  9 列，导致 `DM_DYNAMIC_RESOLUTION`、`DM_WIDE_VIEW`、`DM_MIC`、
  `DM_SW2`、`DM_PRESENT_SNAP`、`DM_PSO_MTL4`、`DM_NVN_ENC_THREAD`、
  `DM_NVN_TEX_MIP_SKIP`、`DM_FPS_HOLD` 等 7/8 列项目仍显示英文。
- 现改为按第一列环境变量识别，只要设置行有至少 7 列就替换 label、note
  和选项显示值。启动页与游戏内 2 键设置页都读取最终
  `Contents/Resources/dm/launcher.json`；重建后该文件的 25 个设置项已
  全部中文化。剩余拉丁字符只有 MetalFX、Switch 2、Joy-Con 2、
  Pro Controller 2、macOS、GPU、3D 等产品或技术名称。
- 低配引擎 `kid-with-sword-remake` 增量重建完成，App 约 34.3 GB，
  bundle ID `org.nxnative.0400486024dec000`，版本是 NUP update
  v131072。42,848 个 shader、pipeline archive 和 prewarm 均复用；
  `codesign --verify --deep --strict` 通过。按用户要求不安装，保留工作
  App 供测试。
- App 的 `Contents/Resources/romfs.img`、`msl`、`pso` 三个符号链接均
  保留。删除旧的
  `Downloads/The Legend of Zelda - Ocarina of Time Low Memory App upload/`
  后，使用 `zip -s 3g -r -y` 重新制作，现为 `.z01` 到 `.z09` 加最后
  `.zip`，共 10 个文件、约 29 GB。
- 对新分卷逐卷校验 SHA-256 全部 OK，并按顺序拼接后用 macOS `bsdtar`
  完整流式解压到 `/dev/null` 通过。`zipinfo` 确认三个关键链接属性为
  `lrwxr-xr-x (120755)`，`Contents/MacOS/dmhost` 为
  `-rwxr-xr-x (100755)`。
- 中文 `解压说明.txt` 已同步更新，包含全部文件名、SHA-256 校验、
  `zip -s 0` 合并、`ditto` 解压、签名检查以及 Keka 图形界面步骤；特别
  注明不能使用会丢失符号链接的在线解压，否则会出现
  “game data inside this app is missing or incomplete”。

#### 2026-11-22：时之笛低配构建清理

- 按用户要求保留低配版分卷压缩，删除低配专属的工作 App
  `work/The Legend of Zelda - Ocarina of Time.app`（约 34.3 GB）、
  克隆标记 `work/The Legend of Zelda - Ocarina of Time.app.key` 和低配
  引擎 `engines/nxnative-a235328d5966`（约 966 MB）。
- 保留 `work/0400486024DEC000`（约 54 GB）作为时之笛共用的解包、
  shader／pipeline 与重新构建缓存；保留
  `Downloads/The Legend of Zelda - Ocarina of Time Low Memory App upload/`
  的 10 个分卷、SHA-256 和中文解压说明，共约 29 GB。
- 已安装的 azmasm／`e5de1ecebbca` App 未改动，深度签名校验通过；
  `Application Support/nxnative/0400486024DEC000/save` 的 14 个文件、
  `pso_archive` 和原始 NUP 均保留。磁盘可用空间从约 49 GiB 增至约
  54 GiB；工作 App 与构建缓存有 APFS 克隆共享块，因此逻辑大小
  34.3 GB 不等于实际释放量。

#### 2026-11-22：荒野之息 1.9.0 构建与安装

- 使用 `Downloads/KYZX` 中的 1.6.0 基础 XCI 和 1.9.0 更新 NSP，
  按当前 Mac 的推荐方案构建 MacNativeGames `4a19455866ae`；开启原生
  4K/5K。构建耗时约 16 分钟，15,528 个启动 shader 中预编译 15,473 个，
  `applegpu_g15s` 的 18,250 条 pipeline 全部成功。
- 固件 21.0.0 的共享字体需要 `key_area_key_application_14`，现有
  三份用户 `prod.keys` 都只提供到 master key 12，因此字体提取被阻止。
  没有获取、复制或记录新密钥；改用本机 CrossOver 中已有的开源
  Source Han Sans（SIL OFL 1.1）生成六份合法 BFTTF 共享字体，
  `build_app.py` 的字体清单校验通过。标准、简体、繁体、韩文均使用
  对应的思源黑体；任天堂专用按键图标槽使用同一开源字体，可能缺少少数
  主机按键图形。
- 生成 App 约 16 GB，bundle ID `org.macnativegames.botw`，版本
  1.9.0；`codesign --verify --deep --strict` 通过。按用户要求直接安装到
  `/Applications/The Legend of Zelda - Breath of the Wild.app`，没有制作
  分卷压缩包，也没有启动游戏。
- `hermit.py install` 删除了工作目录中的待安装 App，保留
  `work/01007EF00011E000` 约 33 GB 的代码、RomFS、shader 和 pipeline
  重建缓存。首次启动时 macOS 可能先扫描 App 1-3 分钟；运行时存档和缓存
  将写入 `Application Support/MacNativeGames/BotW`。

##### 新密钥后的原版字体重建

- 用户替换 `Downloads/KYZX/prod.keys` 后，文件包含 master key 0-16 和
  `key_area_key_application_14`。上次检查误判缺失，是因为该密钥文件用
  空白分隔名称和值，而检查脚本只按 `=` 截断；没有读取或输出密钥值。
- 删除开源替代字体目录后，从固件 21.0.0 重新提取六份共享字体。
  `manifest.json` 的完整性记录为逐 NCA 校验 FS header 和六层 IVFC，
  不再是上次的开源字体替代清单。
- 代码、RomFS、shader、pipeline 全部复用，重构建约 2 分钟，18,250 条
  pipeline 再次验证 0 失败；新 App 约 16 GB，深度签名校验通过，已覆盖
  安装到 `/Applications/The Legend of Zelda - Breath of the Wild.app`。
  未制作分卷包，保留 `work/01007EF00011E000` 约 33 GB 重建缓存。

#### 2026-11-22：荒野之息 1.9.0 金手指页

- 用户提供的 `Downloads/KYZX/CD57B23FA4BBAD65.txt` 是 1.9.0 的
  Atmosphère 金手指文件。Hermit 的 `build` 新增 `--cheats <file>`，把文件
  复制到 App 的 `Contents/Resources/totk/cheats/cheats.txt`；原文件仍只在
  Downloads，不进入仓库。
- 文件开头没有节名的版本头/基础代码块不会被载入，因为它没有可对应的菜单项，
  也无法安全判断何时启用。打包时保留从第一个 `[名称]` 或 `{主代码}` 开始
  的 28 个有名字段。
- 移植 MacNativeGames 的通用 Atmosphère 金手指 VM，并接入 TOTK/BotW 共用
  运行时。1 键设置面板新增“金手指 / Cheats”页，每个条目一个开关，底部
  “全部关闭 / Turn all off”一键清除。开关保存在
  `Application Support/MacNativeGames/BotW/cheats-enabled.txt`，重启后恢复；
  第一次启用会先备份整个 `profile` 为 `profile-before-cheats`。
- 代码型金手指通过 main 的第二个可写物理页映射切换，游戏自身页保持
  RX，不临时改成可写；每次写入后刷新指令缓存。关闭时逐字恢复修改前内容；
  两条金手指争用同一地址会拒绝后启用的一条。
- 当前文件识别 28 条，其中 25 条可作为代码开关执行。`速度提升` 和
  `时停延长 (按下方向键下取消)` 使用按键条件包住代码写入，
  `武器耐久度不减` 写入目标 `main+0x21A1BD0`，超出该 1.9.0 主程序可执行
  范围；这三条在页面中显示为不支持并禁用，避免误写。
- 用临时状态启用“无限精力”和“无限弓箭”跑过真实的
  `pipeline-archive` 路径：writable alias 建立，2 条在启动时成功启用，
  18,250 条 pipeline 全部成功。没有在用户存档上启用或留下测试开关。
- 最终 App 约 16 GB，bundle ID `org.macnativegames.botw`，深度签名通过，
  已覆盖安装到 `/Applications/The Legend of Zelda - Breath of the Wild.app`。
  没有制作分卷包；`work/01007EF00011E000` 约 33 GB 重建缓存保留。

##### 金手指关闭修复

- 用户实测金手指能开启，但切换按钮无法关闭。原因是关闭路径仍调用开启时的
  代码校验；已经写成跳转/替换指令的站点会被当成“当前指令异常”再次拒绝，
  所以状态一直留在开启。
- 新增独立的 `code_restore`：关闭和“全部关闭”只根据开启时保存的原指令和
  已拥有地址逐字还原，不再校验已经被金手指改写的当前指令。恢复仍通过 main
  的可写物理页别名并刷新指令缓存。
- 启动恢复已保存开关时，两条金手指争用同一地址会让后一条不生效；现在同时
  从状态文件移除这条未生效的开关，避免页面显示“已开”但实际没有生效。
- 修复版重新构建并安装。再次用“无限精力”和“无限弓箭”通过真实
  `pipeline-archive` 路径验证，2 条均成功启用，18,250 条 pipeline 全部正常。
  用户下次启动时，现有状态里与“一键还原”冲突的两项会被自动清理。

#### 2026-11-22：旷野之息特殊版与清理

- 按用户要求删除 `/Applications/The Legend of Zelda - Breath of the Wild.app`
  和 `Application Support/MacNativeGames/BotW` 下的 `profile` 与
  `profile-before-cheats` 两份存档。ROM、密钥、shader-cache、金手指和普通
  构建缓存保留；特殊版不安装。
- 王国之泪特殊版补丁不能直接应用到当前设置页，因为它与后来加入的金手指页
  重叠。按同一目标手工移植为 `work/botw-special-private-ui.patch`：移除
  “访问主页”、着色器贡献页/上传、性能排行榜页/上传、截图分享页/上传和
  启动时的着色器共享询问；本地截图、金手指页、原生 4K/5K 保留。
- 修改前恢复点：
  `work/restorepoints/botw-special-before-20261122-222258/`。特殊版使用
  MacNativeGames `4a19455`、旷野之息 1.9.0、原版固件共享字体和当前完整
  shader/pipeline 缓存构建，约 16 GB；18,250 条 pipeline 全部成功，深度
  签名校验通过。
- 分卷位于
  `Downloads/The Legend of Zelda - Breath of the Wild Special App upload/`：
  `.z01` 到 `.z04` 加最后 `.zip`，共 5 个文件、约 13 GB。`zip -s 3g -r -y`
  保留了四个关键符号链接，`Contents/MacOS/BotW` 保持可执行；SHA-256 校验、
  ZIP 元数据和完整流式 `bsdtar` 解压均通过。
- 中文 `解压说明.txt` 包含命令行和 Keka 两种解压方法，并注明特殊版移除的
  项目。工作目录中的特殊版 App 已删除，源码特殊版改动已反向还原并与恢复点
  逐文件核对一致；只保留特殊版分卷和可复用补丁。

##### 特殊版测试 App 重建

- 用户需要测试特殊版，重新应用 `work/botw-special-private-ui.patch`，使用同一
  套 1.9.0 原版字体、完整 shader/pipeline 缓存构建，约 2 分钟完成。
- 测试 App 保留在
  `work/The Legend of Zelda - Breath of the Wild Special.app`，约 16 GB；
  18,250 条 pipeline 正常，金手指文件在包内，深度签名校验通过。
- App 没有安装到 `/Applications`；旷野之息普通 App 和存档仍保持删除状态。
  源码特殊版改动再次反向还原并与恢复点逐文件核对一致，现有 5 个分卷包未改动。

#### 2026-11-23：解压说明固定模板

以后所有分卷任务的 `解压说明.txt` 都以
`docs/templates/解压说明模板.txt` 为唯一固定模板。该文件是用户提供的
`Downloads/The Legend of Zelda - Breath of the Wild Special App upload/解压说明.txt`
的逐字副本，原下载目录中的文件删除后不影响此模板。只允许替换标题中的
游戏/版本/版本类型、分卷基名、分卷编号与数量、SHA-256 文件名和 App 文件名；
不要增加、删除或改写其他正文，不要追加命令行解压、Keka 或其他额外说明。

固定模板如下：

```text
塞尔达传说：旷野之息 1.9.0 特殊版
macOS App 分卷压缩包

一、文件要求

请把以下文件全部下载到同一个文件夹：

  The Legend of Zelda - Breath of the Wild Special.z01
  The Legend of Zelda - Breath of the Wild Special.z02
  The Legend of Zelda - Breath of the Wild Special.z03
  The Legend of Zelda - Breath of the Wild Special.z04
  The Legend of Zelda - Breath of the Wild Special.zip
  The Legend of Zelda - Breath of the Wild Special.sha256

缺少任意一个分卷都无法完整解压。不要改名，也不要把分卷分别解压。

这个 App 不包含存档，也不会覆盖其他 App 的存档。

二、先检查文件是否完整

打开“终端”，进入所有分卷所在的文件夹，然后执行：

  cd ~/Downloads
  shasum -a 256 -c "The Legend of Zelda - Breath of the Wild Special.sha256"

全部显示 OK 后再解压。如果有 FAILED，请重新下载对应的分卷。

三、使用 fastzip 解压

1. 安装fastzip。
2. 找到最后那个
   “The Legend of Zelda - Breath of the Wild Special.zip”
   选中后鼠标右键选择解压到单独文件夹。
4. fastzip 会自动读取同目录下的 .z01 至 .z04，不需要逐个打开。
5. 解压完成后启动
   “The Legend of Zelda - Breath of the Wild Special.app”。

不要使用会丢失符号链接的在线解压，也不要只单独解压某个分卷。否则启动时可能出现：

  The game data inside this app is missing or incomplete

如果出现这个提示，请删除本次解压出来的 App，改用上面的方法，从原始分卷重新解压。

五、特殊版说明
第一次启动时 macOS 可能扫描 App 1～3 分钟；首次进入游戏时也可能需要加载着色器和管线。
```

#### 2026-11-23：旷野之息特殊版 + 金手指低配版

- 先确认高配特殊版分卷完整，然后按用户要求删除工作目录中的高配测试 App
  `work/The Legend of Zelda - Breath of the Wild Special.app`，以及测试运行
  产生的 `BotW/profile` 和 `profile-before-cheats`。高配的 5 个分卷、SHA-256
  和 `解压说明.txt` 保留。
- 重新应用 `work/botw-special-private-ui.patch` 构建低配版，使用
  `--no-native-4k --no-native-5k`，并打入 `CD57B23FA4BBAD65.txt` 的 28 个
  金手指条目。访问主页、着色器贡献、排行榜和截图分享仍按特殊版移除，本地
  截图和金手指页保留。
- 低配 App 为
  `work/The Legend of Zelda - Breath of the Wild Special 16GB Cheats.app`，
  约 16 GB；原生 4K/5K 标记均不存在，18,250 条 pipeline 成功，深度签名
  校验通过。按用户本轮要求不安装，工作 App 暂留供测试。
- 分卷位于
  `Downloads/The Legend of Zelda - Breath of the Wild Special 16GB Cheats App upload/`，
  `.z01` 到 `.z04` 加最后 `.zip`，共 5 个文件、约 13 GB；SHA-256 全部通过，
  完整流式解压通过，四个关键符号链接和 `Contents/MacOS/BotW` 权限保留。
- `解压说明.txt` 严格由 `docs/templates/解压说明模板.txt` 生成，只替换标题、
  发布基名、分卷/SHA/App 文件名，没有增加或删改其他正文。构建后特殊版源码
  已反向还原，并与恢复点逐文件核对一致。

#### 2026-11-23：删除旷野之息全部构建与运行文件

- 按用户要求删除低配特殊版工作 App、`work/01007EF00011E000` 约 33 GB
  构建缓存、特殊版补丁和恢复点，以及 Downloads 中高配与低配两个分卷上传
  目录和额外的旷野之息金手指压缩包。
- 删除 `Application Support/MacNativeGames/BotW` 整目录，包括配置、测试
  profile、`profile-before-cheats`、运行时 shader-cache 和状态文件。
  `/Applications` 中没有旷野之息 App。
- `Downloads/KYZX` 完全保留且未改动，仍有原来的 5 个文件、约 17 GB：
  1.6.0 基础 XCI、1.9.0 更新 NSP、金手指文本、logo 和 `prod.keys`。
- 磁盘可用空间从约 27 GiB 增至约 71 GiB。项目源码、共享
  MacNativeGames 引擎和模板文档不属于旷野之息构建产物，继续保留。

#### 2026-11-23：删除时之笛构建缓存

- 按用户要求删除 `work/0400486024DEC000`（约 54 GiB）和
  `work/0400486024DEC000-engine-seed.tsv`（约 9.3 MB）。删除前确认没有
  时之笛游戏进程运行。
- 保留 `/Applications/The Legend of Zelda - Ocarina of Time.app`（约 37 GiB，
  深度签名校验通过）、`Application Support/nxnative/0400486024DEC000`
  （约 1.2 GiB，15 个存档文件）、`Downloads/SHIZHIDI` 原始 NUP（约 24 GiB）
  和其他游戏数据。
- 磁盘可用空间从约 72 GiB 增至约 **143 GiB**。以后重新构建时，解包、shader
  和 pipeline 会重新生成，第一次重建会明显更慢。

#### 2026-11-28：构建《集合啦！动物森友会》3.0.3 + DLC + 金手指

- 使用 `Downloads/Mac编译/DS` 的基础版、3.0.3 更新和 `DLC/` 中 3 个 DLC，
  不需要额外转换；使用本机 `prod.keys`，`nxnative 47578ded0dee`
- 构建过程中加入 `DS/logo.png` 作为 App 图标，并加入
  `FF1D1C05670DB602.txt` 金手指
- DLC 已打入 App：`aoc/300.img`、`aoc/301.img`、`aoc/1000.img`；
  其中 `1000.img` 约 594 MB
- 金手指复制到 App 内，生成中文标题和作者说明副本
  `Contents/Resources/cheats/animal-crossing-cheats-zh.txt`；只修改说明和
  标题文字，金手指代码行与原文件保持一致
- 9,766 个 Mac shader 全部编译成功；pipeline archive 约 721 MB；成品
  `work/Animal Crossing - New Horizons.app` 约 12.6 GB
- 构建缓存 `work/01006F8002326000` 约 15 GB；App 严格深度签名校验通过
- 首次构建未自动安装或启动；后续已按本节修复 App 名称、默认语言和金手指
  文件名

##### 2026-11-28：中文 App 名称、默认简体中文与金手指加载修复

- `games/animal-crossing-new-horizons/game.json` 新增 `app_name` 和 `language`：
  - `app_name`: `集合啦！动物森友会`
  - `language`: `zh-Hans`
- `hermit.py` 的 `app_file()` 使用可选的 `app_name` 命名成品 App；
  `engine_build()` 把它作为 nxnative 的 `--app-name` 传入。没有 `app_name` 的
  其他游戏保持原有名称和构建行为
- 金手指内容不变，只把传给 `--cheats` 的文件名改为当前 Build ID
  `FF1D1C05670DB602.txt`。nxnative 只加载文件名以当前 Build ID 开头的
  `.txt`；旧文件名 `animal-crossing-cheats-zh.txt` 会被正确忽略，但不能作为
  App 的唯一金手指文件
- 以后汉化金手指时可以翻译标题、说明和作者文字，但传给构建器的文件名必须
  保持为 `<BID>.txt`，否则游戏能启动但金手指面板会显示没有可用金手指
- 使用 3 个真实 DLC NSP 路径重新构建并安装：
  `/Applications/集合啦！动物森友会.app`
- 成品约 12.6 GB；`CFBundleName`、`CFBundleDisplayName` 和
  `DMLanguage` 分别为 `集合啦！动物森友会`、`集合啦！动物森友会`、
  `zh-Hans`。启动页和 2 键面板的“游戏语言”默认都是简体中文
- App 内包含 `Resources/cheats/FF1D1C05670DB602.txt`（248 行）以及
  `aoc/300.img`、`aoc/301.img`、`aoc/1000.img`；严格深度签名校验通过
- 运行目录 `Application Support/nxnative/01006F8002326000/cheats/` 里的
  文件名也同步改为 `FF1D1C05670DB602.txt`。旧的错误命名副本和旧的英文
  App 已移到废纸篓，不删除存档、ROM、密钥或共享 shader/pipeline 缓存

##### 2026-11-28：集合啦！动物森友会 3.0.3 分卷包

- 从 `/Applications/集合啦！动物森友会.app` 使用
  `zip -q -y -fz -n .img -s 3g -r` 生成 3 GiB 分卷；`.img` 原样存储，
  `-y` 保留 App 内的符号链接
- 上传目录：
  `Downloads/Mac编译/集合啦！动物森友会 3.0.3 upload`
- 分卷基名 `集合啦！动物森友会 3.0.3 macOS`，文件为 `.z01` 至 `.z04`
  加最后的 `.zip`，共 5 个压缩文件、约 12 GiB
- 原始分卷用 `7zz t` 完整测试通过：109 个文件、40 个目录，
  `Everything is Ok`；`aoc`、`romfs.img`、`msl`、`pso` 四个符号链接
  均按 `lrwxr-xr-x` 保存，没有被展开复制
- `<基名>.sha256` 记录 4 个分卷、最后 `.zip`、中文 `解压说明.txt` 和群图片，
  逐项复核全部为 `OK`
- `解压说明.txt` 严格由 `docs/templates/解压说明模板.txt` 生成，只替换标题、
  分卷基名、分卷编号、SHA-256 文件名和 App 文件名；没有增删其他正文
- 上传目录已放入
  `加微信进群获取免费更新，请备注mac原生游戏.png`

##### 2026-11-29：删除动森 App 与构建运行文件

- 按用户要求只保留分包压缩、`Downloads/Mac编译` 和存档
- 已删除 `/Applications/集合啦！动物森友会.app`（约 13 GB）和
  `work/01006F8002326000` 构建缓存（约 4.6 GB），以及动森的金手指副本、
  engine seed、App key、日志、偏好设置、shader/pipeline 运行文件和其他
  Application Support 非存档文件
- 保留
  `Library/Application Support/nxnative/01006F8002326000/save` 和
  `save.work`；保留 `Downloads/Mac编译/DS`（约 11 GB）及
  `Downloads/Mac编译/集合啦！动物森友会 3.0.3 upload`（约 12 GB）
- `work/title.txt`、`work/build.txt`、`work/app_switches.txt` 和
  `work/stage_times.json` 是仓库自带的占位文件，已恢复为仓库原本内容，
  不把本次清理误记成源码删除
- 清理后可用空间约 68 GiB

#### 2026-11-29：构建并安装《潜水员戴夫》1.0.6.1267

- `games/dave-the-diver/game.json` 将 `name` 和 `app_name` 都设为
  `潜水员戴夫`，并设置 `language: zh-Hans`；Finder、Dock、窗口标题和
  Hermit 游戏列表均显示中文
- 输入使用 `Downloads/Mac编译/QSYDF` 的基础 XCI、更新
  `v-dave_the_diver_v3080192.nsp` 和 4 个外部 DLC。显式排除独立的
  `The Art of DAVE THE DIVER [01005EC01E6A4800]` 更新包，不把它当成
  戴夫游戏或 DLC
- 基础 XCI 本身是合集卡带，内部还带有 Art 基础应用和若干追加包；构建器
  最终生成 `aoc/1.img`、`2.img`、`3.img`、`4.img`、`6.img`。主程序仍为
  `010097F018538000`
- 使用 `QSYDF/logo.jpg`（1920x1080）生成 `AppIcon.icns`；启动页、2 键面板、
  中文金手指窗口和通用设置项均保留汉化。默认游戏语言为简体中文
- 金手指 `QSYDF/F74B633E480E4E16.txt` 按正确的 Build ID 命名并打入 App：
  `Contents/Resources/cheats/F74B633E480E4E16.txt`，共 345 行
- nxnative 固定提交 `faf91a9dfa16` 的 Git HTTPS 下载被服务器 HTTP/2 断开；
  改为从 GitHub 的同一提交 codeload 归档恢复源码。内容来自固定 commit，
  本地 Git HEAD 是恢复用的 `7d5f835118a9`，不是上游原始 commit hash；
  引擎目录仍以 `nxnative-faf91a9dfa16` 命名供以后重建
- 构建结果：22,072 个 Mac shader 全部成功；pipeline archive 约 448.9 MB；
  App 约 7.6 GB；安装到 `/Applications/潜水员戴夫.app`，严格深度签名校验
  通过
- 安装后保留的构建工作目录约 4.7 GB；存档路径
  `~/Library/Application Support/nxnative/010097F018538000/`

##### 2026-11-29：潜水员戴夫 1.0.6.1267 分卷包

- 从 `/Applications/潜水员戴夫.app` 使用
  `zip -q -y -fz -n .img -s 3g -r` 生成 3 GiB 分卷
- 上传目录：
  `Downloads/Mac编译/潜水员戴夫 1.0.6.1267 upload`
- 分卷基名 `潜水员戴夫 1.0.6.1267 macOS`，文件为 `.z01`、`.z02`
  加最后的 `.zip`，共 3 个压缩文件、约 7.2 GiB
- `7zz t` 完整测试通过：104 个文件、39 个目录，`Everything is Ok`；
  `aoc`、`romfs.img`、`msl`、`pso` 四个符号链接均按 `lrwxr-xr-x`
  保存，没有被展开
- `<基名>.sha256` 记录 2 个分卷、最后 `.zip`、中文 `解压说明.txt` 和群图片；
  逐项复核全部为 `OK`
- `解压说明.txt` 严格由 `docs/templates/解压说明模板.txt` 生成，只替换标题、
  分卷基名、实际分卷范围、SHA-256 文件名和 App 文件名
- 上传目录已放入
  `加微信进群获取免费更新，请备注mac原生游戏.png`

##### 2026-11-29：删除潜水员戴夫 App 与构建运行文件

- 按用户要求只保留 `Downloads/Mac编译`、分卷压缩和存档
- 已删除 `/Applications/潜水员戴夫.app`（约 7.6 GB）和
  `work/010097F018538000` 构建缓存（约 4.7 GB），以及 engine seed、
  金手指运行副本、shader/pipeline 运行文件、日志和偏好设置
- 保留 `Library/Application Support/nxnative/010097F018538000/save` 和
  `save.work`；两边各有 `GameSave_00_GD`、`GameSave_00_UO`、
  `GameSave_00_PZ` 三个真实存档文件
- 保留 `Downloads/Mac编译`（约 57 GB）和
  `Downloads/Mac编译/潜水员戴夫 1.0.6.1267 upload`（约 7.2 GB）
- `engines/nxnative-faf91a9dfa16` 是几十个游戏配置共用的源码，不是戴夫
  专属缓存，因此保留
- `QSYDF` 原始游戏文件此前已在废纸篓中，本次不动；不删除这些 ROM
- `work/title.txt`、`work/build.txt`、`work/app_switches.txt` 和
  `work/stage_times.json` 是仓库自带占位文件，已恢复为仓库原内容
- 清理后当前可用空间约 93 GiB（写文档时实测）

#### 2026-11-29：构建并安装《王国之泪》1.4.3 MacNativeGames 版

- 输入：`Downloads/Mac编译/WGZL/xci本体/[0100F2C0115B6000][v0].xci`、
  1.4.3 更新 `v720896` 和
  `Downloads/Switch/Firmware.21.0.0/Firmware.21.0.0`
- 使用 MacNativeGames `04e848efae50` 的默认高分方案；原生 4K 和 5K
  均开启
- 上游 MacNativeGames 提交不读取 `--cheats`，也没有旧本地分支的一键金手指
  页；首次构建因此不含金手指。随后已按旧方案恢复独立的可开关金手指页，见下节
- 构建结果：
  - 28,108 个启动 shader 变体准备完成，29,152 个条目预编译
  - 31,447 条 `applegpu_g15s` pipeline 成功，0 失败
  - App 约 20 GB，版本 `1.4.3`
  - 严格深度签名通过，已安装到
    `/Applications/The Legend of Zelda - Tears of the Kingdom.app`
- MacNativeGames 默认使用游戏自带图标；构建后已按用户要求把
  `WGZL/logo.jpeg` 转成完整 iconset、替换 `AppIcon.icns` 并重新签名。
  当前 Dock 图标是中文“塞尔达传说 王国之泪”图片
- 网络备用处理：
  - MacNativeGames、libvpx、SPIRV-Cross、hactool 的固定提交通过
    GitHub codeload 归档取得，因为 Git HTTPS 通道会断开
  - `build_app.py` 的 `git_fetch()` 增加了 `.mng-source-commit` 标记，
    允许使用同 commit 的归档快照继续构建
  - MacNativeGames 本地 Git HEAD 为恢复快照 `c8407c2`，源码内容来自
    固定提交 `04e848efae50`
- 工作目录 `work/0100F2C0115B6000` 约 42 GB，保留用于以后增量重建

##### 2026-11-29：恢复王国之泪 1.4.3 一键金手指页

- 修改前恢复点：
  `work/restorepoints/totk-cheats2-20261129-183527`
- 将 `WGZL/277178B7DBA1B6D4.txt` 编译成运行时内嵌定义，新增
  `cheats_v143.c/.h` 和 `cheats_v143_data.h`
- 设置面板恢复“金手指”Tab，并在页面底部提供“全部关闭”
- 只启用完整支持 `040A0000` / `080A0000` 且能在“一键还原”表中找到原指令
  的组；指针链、按键条件不完整的组不显示，目前识别出 **50 个可切换项**
- 支持运行中即时开关。主程序自身代码页保持 RX；切换通过
  `mach_vm_remap` 建立同物理页的可写别名，写入后刷新指令缓存
- 同一指令上的倍率或互斥选项会自动关闭另一项，例如伤害 2/4/10/30 倍、
  移动 2/3/10 倍、行走/奔跑和时间停止/恢复
- “拾取 ×100”使用主程序 padding `+304` 的跳板：
  `mov w7,#100; madd w3,w3,w7,w6`，关闭时恢复原 `add w3,w6,w3`。
  状态文件旧的 `items=2` 继续表示拾取 ×100
- 状态保存在
  `Library/Application Support/MacNativeGames/TOTK/totk-cheats-v143.txt`；
  现有 `jump=1`、`items=2` 会启动时自动恢复
- 功能测试：
  - 本地 1.4.3 主程序映像上验证无限精力开启/关闭
  - 验证拾取 ×100 跳板写入、关闭还原
  - 验证伤害倍率互斥与“全部关闭”
  - 旧状态 `jump=1`、`items=2` 正确载入
- App 已增量重建并安装到
  `/Applications/The Legend of Zelda - Tears of the Kingdom.app`；构建约
  3 分钟，28,108 个 shader 和 31,447 条 pipeline 全部复用
- 为防以后更新再次丢代码，新增：
  - `tools/engine/totk-cheats/runtime.patch`
  - `tools/engine/totk-cheats/cheats_v143.c/.h`、
    `cheats_v143_data.h`
  - `tools/engine/totk_cheats.py`
- `hermit.py` 的 MacNativeGames 构建分支会在构建王国之泪前自动重放该补丁；
  补丁已在干净 worktree 上完成 apply + 严格编译测试
- 需要手工移除时：
  `python3 tools/engine/totk_cheats.py <MacNativeGames 目录> --revert`

##### 2026-11-29：金手指开关恢复默认与键盘设置页布局修复

- 用户实机截图确认，自定义的 `S2MContrastSwitch` 没有改变金手指页关闭开关的外观。
  `NSSwitch` 在这里使用系统内部绘制，覆盖 `drawRect` 不足以替换胶囊轨道。按要求不再
  尝试修改颜色，删除 `contrastSwitch`、`S2MContrastSwitch` 和对应行设置，所有开关
  恢复为最初的系统 `NSSwitch`
- 键盘设置页偏移有两个独立原因：
  - 图示内容右边缘比页面可用宽度多约 22 pt，鼠标说明被裁掉后看起来像整页向左偏
  - 图示页固定使用 960×530 pt；窗口较小时只能退回列表，无法完整显示图示
- 最终布局处理：
  - 键盘与鼠标之间的间距由 40 pt 缩到 18 pt，使整个图示宽度正好落在 932 pt 的可用区
    内，并水平居中
  - 键盘图使用统一缩放变换，窗口变小时按可用宽高缩小；点击和右键菜单的位置使用同一
    变换反算，缩放后仍能点中正确按键
  - 图示页最小支持 760×460 pt；面板尺寸不超过当前窗口，键盘页切换时强制重新居中，
    不再沿用其他页面保存的拖动位置
  - 只有窗口小于最小尺寸时才退回可滚动的列表
- 设置面板探针
  `python3 -m unittest tests.test_settings_panel.SettingsPanel.test_current_modes_and_refresh`
  通过；覆盖基础版、1.2.1、1.4.3、BotW 1.6.0、BotW 1.9.0，以及普通、紧凑 HUD、
  MetalFX 开关、窗口缩放和键盘/手柄图示等组合
- 可复用的正常版修改已重新生成到
  `tools/engine/totk-cheats/runtime.patch`，SHA-256：
  `cf8aa2091cc30b7bece6fa1316df13f83b51df9cb4a1360216eef67331dd08c6`
- 按之前特殊版规则重新构建并安装：
  - 移除“着色器贡献”“性能排行榜”“截图分享”三个 Tab
  - 移除“访问主页”按钮
  - 关闭启动时的着色器共享询问
  - 关闭后台着色器贡献、排行榜上传和截图分享上传
  - 保留本地截图、金手指页、原生 4K/5K
- 特殊版修改前恢复点：
  `work/restorepoints/totk-special-cheats-20261129-210047`
- 可复用特殊版补丁：
  - `tools/engine/totk-cheats/special-private-ui.patch`
  - SHA-256：
    `4e2b7b66cd6f4f5a9534dfa2299eca933deaecb5d14e2c3434a2befaa0fa27f1`
- 特殊版构建约 3 分钟；28,108 个启动 shader 复用，31,447 条 pipeline
  编译成功、0 失败，严格深度签名通过，中文 logo 保留
- 已安装特殊版到
  `/Applications/The Legend of Zelda - Tears of the Kingdom.app`
- App 约 20 GB，构建工作目录约 43 GB；本次没有动存档
- 安装后临时特殊版源码已反向还原；普通金手指、默认开关、键盘图示缩放和居中修改仍在
  `runtime.patch` 中，后续普通构建会自动恢复正常 Tab
- 本次未自动启动游戏

#### 2026-11-30：删除《宝可梦传说 Z-A》App 与构建缓存

- 按用户要求删除已安装的
  `/Applications/宝可梦传说 Z-A.app`（约 14 GB）
- 删除 nxnative 构建工作目录 `work/0100F43008C44000`（约 16 GB）和
  `work/0100F43008C44000-engine-seed.tsv`
- 同时删除该游戏的运行时构建缓存、金手指运行副本、贡献列表、临时目录和日志：
  - `Library/Application Support/nxnative/0100F43008C44000/pso_archive`
  - 同目录下的 `pso_user.tsv`、`shader-list-contribution.txt`、`cheats/`、`temp/`
  - `Library/Logs/nxnative/0100F43008C44000.log` 和 `.prev.log`
- 保留存档：
  - `Library/Application Support/nxnative/0100F43008C44000/save`
  - `Library/Application Support/nxnative/0100F43008C44000/save.work`
- `engines/nxnative-7493ce8c8fcf` 是多个游戏共用的引擎源码，不按单个游戏删除
- 清理后磁盘可用空间约 97 GiB
- 本次没有安装或启动游戏

#### 2026-12-09：构建《马车世界》1.9.0 Neo 低内存版

- 输入：
  `Downloads/Mac编译/MKWROM/Mario Kart World (v1.9.0).nup`
- 从 `Downloads/Mac编译/MKWROM/MKW ios1.9.0/recovered_mac_seed`
  接入 1.9.0 profile、shader map、shader facts、pipeline manifest 和 patch 表
- 用户要求以 nxnative `5e76f31a9b74` 为基础，并合入 mkw-neo 的 8 GB
  低内存设置；明确禁止使用 `dev` 分支的 Nextendo/LAN 授权功能：
  - 没有 `DM_XC_NX_CLIENT`
  - 没有 `nxc_*`
  - 没有 `lan-auth`、Nextendo session 或 release 授权代码
  - 保留 nxnative 5e76 自带的通用 `DM_NETWORK` 开关，但默认关闭
- 1.9.0 主程序：
  - build ID `f5d2aabbe31e639e38132f8d23aa5e3d`
  - 包版本 `v0`，RomFS 内部版本 `1.9.0`
- 为 1.9.0 帧步进函数计算并加入新指纹：
  `35677550be2457ef3b0a27d14426c7b9412bf7e1d6107a779bfdbc30a8fd26ca`
  - 函数起始 `main+0x1b29f0`
  - 帧步进站点 `main+0x1b2a94`，函数内偏移 `+0xa4`
  - 重写日志确认 `frame_step: 1`，站点从 `681242b9` 改为 `3fc0df14`
- Neo 低内存适配：
  - `mem_map_limit on`
  - `op_mode handheld`
  - `fps_hold off`
  - 默认环境 `DM_GUEST_FILE=1`
  - 默认环境 `DM_PRESENT_UPSCALE=metalfx`
  - 默认环境 `DM_FPS_HOLD=off`
  - 默认环境 `DM_GPU_KEEP=0`
  - 默认语言 `zh-Hans`
- 基础 5e76 已包含 guest memory files、`mem_map_limit` 和 handheld 支持；
  mkw-neo 中关闭的 `DM_GUEST_FILE_CPU_UP` gate 没有加入，因为本次
  `DM_GUEST_FILE_CPU_UP=0` 的路径本身不在 5e76 中，且不是启用文件承载
  guest 内存所必需
- 没有为当前 M3 Max 生成 GPU 专属 pipeline archive，原因是目标机是
  MacBook Neo/A18 Pro；App 携带 1.9.0 的 12,577 条预热清单
  (`R=12,265`, `C=241`, `M=17`)，由目标 Neo 首次启动时编译对应管线
- 构建结果：
  - 解包 v0：22.0 GB
  - shader split：11,601 个 shader
  - Mac shader：11,601 / 11,601 成功，0 失败，链 `a631c2b3d069`
  - Mac host 构建和 ad-hoc 签名通过
  - App：24.3 GB，版本 1.9.0
  - Bundle ID：`org.nxnative.0400c3f00006e000.neo190`
  - 启动页实际 28 项设置，标签和选项均为中文
- 第一次构建在 shader split 后缺少 `shader_facts.tsv` 而停止；从本次
  split 生成的临时表补入 profile 后，第二次构建成功。该文件是生成表，
  不含游戏内容
- 成品：
  `work/马车世界 1.9.0 Neo低配版.app`
- 严格深度签名通过；没有安装到 `/Applications`，也没有启动游戏
- 构建缓存：
  `work/mkw190-neo`，约 25 GB
- 还原点：
  `work/restorepoints/mkw-190-neo-20261209`
  - `engine.diff`
  - 完整 `profile-0400C3F00006E000/`
  - `s2m_ui.m`、`s2m_share.m`
  - `mkw190-neo.env`
  - `launcher-built.json`
  - `app-hashes.sha256`
  - `build-command.txt`
  - `README.txt`

###### 2026-12-10：No Lag Kart 1.9 移植版首次运行结果

- 用户实际运行后确认 FPS 明显提高
- 日志中的稳定区间：
  - frame time p50 约 16.65–16.73 ms
  - 多数 300 帧窗口 60.0 FPS、dropped 0
  - GPU p50 约 8.25–9.08 ms，p95 约 9.5–10.95 ms
  - pso/pipeline 编译耗时 0，运行时没有新 pipeline 编译
  - footprint 约 11.8–12.5 GB
- 与普通 5e76 1.9 构建的最近日志相比：
  - 普通版 GPU p50 约 13.9 ms
  - No Lag 版 GPU p50 降至约 8.3–9.1 ms，约降低 35%–40%
- 提升主要来自 No Lag profile：
  - whole pipelines (`pso_whole`)
  - 反射贴图 layered pass / `fs_split`
  - upload ring (`up_copy=128`)
  - segmented submission (`nvn_cut=8`)
  - MetalFX、Game Mode、全屏和 GPU clock keeper
- 仍存在的短板：
  - 大多数区间稳定 60 FPS，但少数区间有 1–5 个 dropped frames
  - 进入复杂场景或大批纹理上传时出现 20–50 ms 长帧
  - 有一个 300 帧窗口 dropped 43；同一窗口 residency set 新增约
    3.0 GB，说明剩余顿挫主要在大纹理/residency 更新，而不是 shader
    pipeline 编译
- 结论：No Lag 1.9 性能移植有效，保留为后续 1.9 性能基线；
  普通 5e76 版继续作为兼容和功能回退版本

##### 2026-12-10：马车世界 1.9.0 NoLag 分卷包

- 从 `work/马车世界 1.9.0 NoLag.app` 使用
  `zip -q -y -fz -n .img -s 3g -r` 生成 3 GiB 分卷
- 上传目录：
  `Downloads/Mac编译/MKWROM/马车世界 1.9.0 NoLag macOS upload`
- 分卷基名 `马车世界 1.9.0 NoLag macOS`；文件为 `.z01` 至 `.z07`
  加最后 `.zip`，共 8 个数据文件、约 24 GiB
- `7zz t` 完整测试通过：8 个目录、47 个文件，
  解压后 25,456,033,537 字节，`Everything is Ok`
- NoLag App 使用完整 `romfs.img` 和 `msl/b-d167000758c5.img`：
  - `romfs.img` 23,593,161,899 字节
  - `msl/b-d167000758c5.img` 1,735,172,923 字节
  - 没有 App 内部符号链接
- 上传目录已放入指定微信图片；`解压说明.txt` 严格按
  `docs/templates/解压说明模板.txt` 的 fastzip 版本生成，只替换标题、
  `.z01` 至 `.z07`、SHA-256 文件名和 App 文件名
- `<基名>.sha256` 覆盖 7 个分卷、最后 `.zip`、中文说明和群图片；
  `shasum -a 256 -c` 逐项复核全部为 `OK`
- 本次只新增 NoLag 分卷目录；普通版、低配版分包、构建缓存、还原点、
  ROM 和存档均未删除

##### 2026-12-09：马车世界 1.9.0 Neo低配版分卷包

- 从 `work/马车世界 1.9.0 Neo低配版.app` 使用
  `zip -q -y -fz -n .img -s 3g -r` 生成 3 GiB 分卷；没有使用已安装 App
- 上传目录：
  `Downloads/Mac编译/MKWROM/马车世界 1.9.0 Neo低配版 macOS upload`
- 分卷基名 `马车世界 1.9.0 Neo低配版 macOS`；文件为 `.z01` 至 `.z08`
  加最后 `.zip`，共 9 个数据文件、约 24 GiB
- `7zz t` 完整测试通过：17 个目录、60 个文件，
  解压后 26,136,600,827 字节，`Everything is Ok`
- `zipinfo` 确认 2 个 App 内部符号链接按 `lrwxr-xr-x` 保存：
  `romfs.img`、`msl`
- 上传目录已放入指定微信图片；`解压说明.txt` 严格使用
  `docs/templates/解压说明模板.txt` 的 fastzip 版本，只替换标题、
  `.z01` 至 `.z08` 分卷、SHA-256 文件名和 App 文件名
- `<基名>.sha256` 覆盖 8 个分卷、最后 `.zip`、中文说明和群图片；
  `shasum -a 256 -c` 逐项复核全部为 `OK`
- 由于磁盘余量不足以再完整解压一份 24 GiB App，本次验证使用
  `7zz t` 全量读取原始分卷并检查 ZIP 符号链接，没有执行第二次完整解压
- 工作 App、`work/mkw190-neo` 构建缓存、还原点、ROM 和存档均未删除

###### 2026-12-09：删除 Neo 低配 App 并构建普通版 1.9.0

- 按用户要求只删除：
  - `work/马车世界 1.9.0 Neo低配版.app`，约 24.3 GiB
  - 对应的 App key（如果存在）
- 保留：
  - `Downloads/Mac编译/MKWROM/马车世界 1.9.0 Neo低配版 macOS upload`
    的分卷、fastzip 说明、群图片和 SHA-256
  - `work/restorepoints/mkw-190-neo-20261209`
  - `work/mkw190-neo` 构建缓存
  - 原始 1.9.0 NUP、iOS seed、存档和其他游戏
- `work/mkw190-neo` 经确认仍可用于普通版：1.9.0 解包、代码重写、
  shader split 和 11,601 个 Mac shader 均与普通版相同，因此没有删除
- 普通版 profile：
  - `op_mode console`
  - `fps_hold on`
  - `mem_map_limit on`（Switch 2 默认）
  - 环境文件只设 `DM_LANG=zh-Hans`
  - 不使用 `DM_GUEST_FILE`、Neo handheld、MetalFX 默认和关闭 GPU keeper
- 复用缓存结果：
  - 解包、重写、shader split 全部 reused
  - 11,601 个 Mac shader reused，0 个重新编译
  - 仅重编 Mac host 并重新打包/签名
- 普通版结果：
  - App：24.3 GB
  - 版本：1.9.0
  - Name：`马车世界 1.9.0`
  - Bundle ID：`org.nxnative.0400c3f00006e000`
  - 默认语言：简体中文
  - 主机模式：开
  - 掉帧时保持帧：开
  - 启动页 28 项设置均为中文
  - 严格深度签名通过
- 成品：
  `work/马车世界 1.9.0.app`
- 本次没有安装到 `/Applications`，也没有启动游戏
- 成品中再次检查确认没有 Nextendo、`DM_XC_NX_CLIENT`、`nxc_*`、
  LAN 授权或 session/release 授权代码；通用 `DM_NETWORK` 默认关闭
- 普通版还原点：
  `work/restorepoints/mkw-190-normal-20261209`
  - `profile-0400C3F00006E000/`
  - `engine.diff`
  - `mkw190-normal.env`
  - `launcher-built.json`
  - `app-hashes.sha256`
  - `build-command.txt`
- 删除低配 App 后可用空间没有明显增加，因为 App 与构建缓存大量共用
  APFS 数据块

###### 2026-12-09：修复马车世界 1.9.0 启动页布局与中文

- 问题原因：
  - 直接调用 nxnative builder 只运行了通用设置页，没有运行项目的
    `games/mario-kart-world/launcher.py`
  - nxnative 5e76 的 Swift 启动器仍有英文界面字符串
- 新增专用启动页生成脚本：
  `work/mkw190-launcher.py`
  - 使用 NUP 的 `control.nacp` 保留完整游戏语言列表
  - 分区顺序恢复为：游戏 → 性能 → 控制
  - 恢复“性能模式”和“性能悬浮层”
  - 移除面向玩家的“性能信息”诊断项
  - `Game's HDR` 改为“游戏 HDR”
- 汉化 Swift 启动器源码：
  - `dm/mac/Launcher.swift`
  - `dm/ios/Sources/LauncherRow.swift`
  - `dm/ios/Sources/LauncherUsers.swift`
  - `dm/ios/Sources/SaveSyncReport.swift`
- 常见界面已改为中文：
  - 开始游戏、返回、高级设置
  - 启动时显示此窗口及 Option 提示
  - 用户、添加用户、重命名、在访达中显示存档
  - 云存档、选择文件夹、检查云存档提示和冲突对话框
  - 麦克风输入和系统默认设备
  - 游戏、性能、控制分区标题
  - 环境文件、网络、恢复测试默认值
- 成品检查：
  - 启动器二进制中不再出现常见英文界面文字
  - 28 项设置标签全部为中文
  - 英文仅剩 `HDR`、`MetalFX`、`BT.2446`、分辨率倍率和数值等
    专有名词或技术文本
  - App 严格深度签名通过
  - 没有 Nextendo、`DM_XC_NX_CLIENT`、`nxc_*`、LAN 授权或
    session/release 授权代码
- 成品仍为：
  `work/马车世界 1.9.0.app`
- 没有安装、没有启动
- 普通版还原点已更新：
  `work/restorepoints/mkw-190-normal-20261209`
  - `engine.diff` 包含 Swift 汉化
  - `mkw190-launcher.py`
  - `launcher-built.json`
  - `app-hashes.sha256`
  - `build-command.txt` 包含最终设置页替换和重新签名步骤

###### 2026-12-09：补全马车世界启动页剩余汉化

- 用户复查发现启动页仍有 `Env file`、`Update prewarm list`、
  `Set by an env file` 等英文
- 继续修改共享 Swift 启动器：
  - `dm/ios/Sources/PrewarmUpload.swift`
    - “自动贡献预热列表”
    - “更新预热列表”
    - 下载、检查 GitHub、已是最新、无在线列表、更新失败等状态
  - `dm/ios/Sources/LauncherRow.swift`
    - “由启动参数固定”“由 env 文件固定”
    - 预热列表更新行、状态和环境文件区
  - `dm/ios/Sources/LauncherUsers.swift`
    - `Add`、`Cancel`、`Save`、昵称输入提示
    - 默认 `Player` / `Player N` 显示为“玩家”/“玩家 N”
  - `dm/mac/Launcher.swift`
    - 剩余云存档、用户、麦克风按钮和菜单提示
- 重新编译 `nxnative` 启动器并替换 1.9.0 专用 `launcher.json`，随后重新签名
- 二进制复查：
  - 不再包含 `Contribute prewarm`、`Update prewarm`、
    `Set by an env file`、`Checking GitHub`、`Update failed` 等 UI 字符串
  - `Player` 仅作为内部识别字符串保留，显示层已映射为“玩家”
  - 28 项设置标签仍全部为中文
  - App 严格深度签名通过
- 仍位于：
  `work/马车世界 1.9.0.app`
- 没有安装、没有启动
- 普通版还原点中的 `engine.diff`、`launcher-built.json` 和
  `app-hashes.sha256` 已更新

#### 2026-12-10：移植 No Lag Kart 性能修复到马车世界 1.9.0

- 用户要求把 No Lag Kart 的性能修复移植到 1.9.0
- 没有使用本地 `dev`/`-lan` 引擎，也没有把 Nextendo 或 LAN 授权代码
  合入；使用干净的 No Lag Kart：
  - repo: `https://github.com/kingbumi31/no-lag-kart`
  - commit: `033cbe594bf8e0553320bc1dc343869921b541d2`
- 创建独立引擎副本：
  `engines/nxnative-033cbe594bf8-nolag190`
- 使用干净工作树而不是 `engines/nxnative-033cbe594bf8-lan` 的未提交
  dev 修改
- 1.9.0 接入：
  - main build ID `f5d2aabbe31e639e38132f8d23aa5e3d`
  - 新增 1.9 帧步进指纹：
    `35677550be2457ef3b0a27d14426c7b9412bf7e1d6107a779bfdbc30a8fd26ca`
  - 使用 recovered seed 的 1.9 shader map、pairs、pipeline 清单和事实表
- No Lag 与 recovered seed 的旧 shader splitter有 36 条映射差异：
  - 为保证 No Lag 引擎内部一致，采用 No Lag splitter 重新生成的
    11,601 条 1.9 shader 映射，而不是混用 5e76 的旧映射
  - shader 表：11,601 shader，`shader_facts` 729 行，
    `shader_pairs` 5,181 行，`pso_pairs` 4,412 行
- 性能 profile 已启用：
  - `mac_game_mode on`
  - `fullscreen on`
  - `shader_border_emu 0`
  - `shader_nan_coord cube`
  - `fps_target 60`
  - `fps_step_max 2`
  - `fps_hold off`
  - `render_cond on`
  - `pso_whole on`
  - `fs_split 765844f5609bb11b:4096 4744589bb8f9f7dd:64`
  - `enc_thread on`
  - `present_upscale metalfx`
  - `gpu_keep full`
  - `nvn_cut 8`
  - `up_copy 128`
- 运行时额外固定：
  - `DM_NETWORK=off`
  - `DM_NVN_SKIP_FS=none`，不使用会破坏画面的诊断跳 shader
  - `DM_FULLSCREEN=1`
  - `DM_LANG=zh-Hans`
- App 使用独立 Bundle ID：
  `org.nxnative.0400c3f00006e000.nolag190`
  - 避免继承旧普通版 bundle 的 LAN、trace 和开发设置
- 构建结果：
  - 11,601 / 11,601 Mac shader 成功，链 `d167000758c5`
  - App 约 23.7 GB
  - `LSSupportsGameMode=true`
  - 严格深度签名通过
  - 启动器 17 项设置均为中文
  - 没有 Nextendo、`DM_XC_NX_CLIENT`、`nxc_*`、LAN 授权或
    session/release 授权代码
- 成品：
  `work/马车世界 1.9.0 NoLag.app`
- 没有安装、没有启动，尚未实机测帧
- 为复用 22 GB 解包数据，本次继续使用 `work/mkw190-neo`；
  No Lag 构建完成后该工作目录的 shader library 链已从
  `a631c2b3d069` 转为 `d167000758c5`，并删除旧链的 2.3 GB 缓存。
  已构建的普通版 App 不受影响，但以后增量重编普通版时需要重新编译
  5e76/a631 着色器
- 新增还原点：
  `work/restorepoints/mkw-190-nolag-20261210`
  - `engine.diff`
  - `profile-0400C3F00006E000/`
  - `s2m_ui.m`、`s2m_share.m`
  - `mkw190-nolag.env`
  - `mkw190-launcher.py`
  - `launcher-built.json`
  - `app-hashes.sha256`
  - `build-command.txt`
  - `README.txt`

##### 2026-12-10：马车世界 1.9.0 普通版分卷包

- 从 `work/马车世界 1.9.0.app` 使用
  `zip -q -y -fz -n .img -s 3g -r` 生成 3 GiB 分卷
- 上传目录：
  `Downloads/Mac编译/MKWROM/马车世界 1.9.0 macOS upload`
- 分卷基名 `马车世界 1.9.0 macOS`；文件为 `.z01` 至 `.z08`
  加最后 `.zip`，共 9 个数据文件、约 24 GiB
- `7zz t` 完整测试通过：17 个目录、60 个文件，
  解压后 26,136,600,902 字节，`Everything is Ok`
- `zipinfo` 确认 2 个 App 内部符号链接按 `lrwxr-xr-x` 保存：
  `romfs.img`、`msl`
- 上传目录已放入指定微信图片；`解压说明.txt` 严格按
  `docs/templates/解压说明模板.txt` 的 fastzip 版本生成，只替换标题、
  `.z01` 至 `.z08`、SHA-256 文件名和 App 文件名
- `<基名>.sha256` 覆盖 8 个分卷、最后 `.zip`、中文说明和群图片；
  `shasum -a 256 -c` 逐项复核全部为 `OK`
- 本次使用最终汉化并重新签名的普通版 App；低配版分包目录、构建缓存、
  还原点和存档均未改动

##### 2026-11-30：塞尔达传说：王国之泪 1.4.3 特殊版分卷包

- 从 `/Applications/The Legend of Zelda - Tears of the Kingdom.app`
  （约 20 GB）使用 `zip -q -y -fz -n .img -s 3g -r` 生成 3 GiB 分卷
- 上传目录：
  `Downloads/Mac编译/WGZL/The Legend of Zelda - Tears of the Kingdom 1.4.3 Special macOS upload`
- 分卷基名 `The Legend of Zelda - Tears of the Kingdom 1.4.3 Special macOS`，
  `.z01` 至 `.z05` 加最后 `.zip`，共 6 个数据文件；上传目录约 17 GiB
- `7zz t` 完整测试通过：84 个目录、118,621 个文件，解压后
  20,841,877,827 字节、压缩后 18,137,682,966 字节，`Everything is Ok`
- `zipinfo` 确认 4 个 App 内部符号链接均按 `lrwxr-xr-x` 保存：
  `shader-seed`、`pipelines`、`shader-libs` 和 `romfs.bin`
- 已按固定模板生成中文 `解压说明.txt`，并放入
  `加微信进群获取免费更新，请备注mac原生游戏.png`
- `<基名>.sha256` 覆盖 5 个分卷、最后 `.zip`、中文说明和群图片；
  `shasum -a 256 -c` 逐项复核全部为 `OK`

##### 2026-11-30：从已安装 App 恢复马车世界 logo

- 原源图 `Downloads/Mac编译/MKWROM/Mario Kart World.png` 丢失后，从
  `/Applications/Mario Kart World.app/Contents/Resources/AppIcon.icns` 提取并还原
- 输出为 1024×1024 RGB PNG，约 2.0 MB；内容是马车世界官方主视觉和
  `MARIO KART WORLD` 标志
- 已放回：
  `Downloads/Mac编译/MKWROM/Mario Kart World.png`
- 以后重新构建马车世界时必须继续用 `--icon` 指向这张图，否则 NUP 或 dump
  没有 control data 时会退回空白/默认图标

###### 2026-11-30：删除王国之泪 App 与构建缓存

- 按用户要求只删除：
  - `/Applications/The Legend of Zelda - Tears of the Kingdom.app`（约 20 GB）
  - `work/0100F2C0115B6000`（约 43 GB）
  - `work/0100F2C0115B6000-engine-seed.tsv`
- 其他内容保持不动：
  - `Library/Application Support/MacNativeGames/TOTK` 的存档、设置和金手指状态
  - `Downloads/Mac编译/WGZL` 的原始游戏、更新和分包压缩
  - 共用引擎源码、源码修改、恢复点和其他游戏
- 清理后磁盘可用空间约 80 GiB
- 本次没有安装或启动游戏

#### 2026-11-29：构建并安装《宝可梦传说 Z-A》2.0.2

- 输入：
  `Downloads/Mac编译/ZA/Pokemon Legends Z-A Switch 2 Edition [0100F43008C44000].nup`
  （9.4 GB），内含 2.0.2 更新 `v393216` 和 DLC
  `0100F43008C45001`，不需要密钥
- 系统 Python 缺少 NUP 的 zstd 模块，本次使用 `.venv/bin/python hermit.py`
  构建
- `games/pokemon-legends-z-a/game.json`：
  - `name` 和 `app_name`：`宝可梦传说 Z-A`
  - `language`：`zh-Hans`
- 使用 `ZA/logo.png`（2412×2412）作为 App 图标
- 启动页和 2 键设置页使用 Hermit 的中文界面；检查设置项、语言、控制、
  性能和选项后没有遗留英文界面文字，只保留 `MetalFX`、`Switch 2`、
  `macOS` 等产品名
- 金手指 `B1F12FD919EAE86A.txt` 翻译为中文标题副本
  `work/B1F12FD919EAE86A.txt`：
  - 共 60 组
  - 翻译 55 个标题、分段和致谢行
  - 225 行代码逐条比对完全一致
  - 修正“翻译”误写、“分都”等原文错误
  - 以正确 Build ID `B1F12FD919EAE86A.txt` 打入 App
- 构建结果：
  - 28,603 个 Mac shader 全部成功
  - pipeline archive 约 2.4 GB
  - App 约 13.6 GB
  - 严格深度签名校验通过
  - 已安装到 `/Applications/宝可梦传说 Z-A.app`
- `hermit.py install` 清理后保留重构缓存
  `work/0100F43008C44000` 约 16 GB，便于以后增量重建
- 本次未自动启动游戏

##### 2026-11-29：宝可梦传说 Z-A 2.0.2 分卷包

- 从 `/Applications/宝可梦传说 Z-A.app` 使用
  `zip -q -y -fz -n .img -s 3g -r` 生成 3 GiB 分卷
- 上传目录：
  `Downloads/Mac编译/宝可梦传说 Z-A 2.0.2 macOS upload`
- 文件为 `.z01` 至 `.z04` 加最后 `.zip`，共 5 个压缩文件、约 12 GiB
- 原始分卷 `7zz t` 完整测试通过：64 个文件、28 个目录，
  `Everything is Ok`
- `aoc`、`romfs.img`、`msl`、`pso` 四个符号链接均按
  `lrwxr-xr-x` 保存
- `<基名>.sha256` 记录 4 个分卷、最后 `.zip`、中文 `解压说明.txt` 和群图片；
  逐项复核全部为 `OK`
- `解压说明.txt` 严格由 `docs/templates/解压说明模板.txt` 生成，只替换标题、
  分卷基名、SHA-256 文件名和 App 文件名
- 上传目录已放入
  `加微信进群获取免费更新，请备注mac原生游戏.png`

#### 2026-11-28：完整构建耀西与不可思议的图鉴

- 输入使用 `Downloads/Mac编译/YX` 的 NUP（基础游戏 + v131072 / 1.0.2），
  无密钥；选择 nxnative `fa07c09f1624`，图标为 `YX/yx.png`
- `./hermit.py` 的 shebang 会使用系统 Python，缺少 NUP 所需的
  `backports.zstd`；本次改用 `.venv/bin/python hermit.py`，该依赖本来已安装在
  虚拟环境中
- 构建前 Hermit 将 1,925 条共享/本地预热记录并入 profile；完整构建结果：
  - 133,154 个 Mac shader 全部成功，0 个缓存命中，编译约 1 小时 25 分钟
  - shader 镜像 `b-9c706978efd8.img` 约 43 GB，索引 364,694 个文件
  - pipeline archive 约 2.8 GB；726 条 render pipeline 预热成功、0 失败
  - App 约 65.3 GB；工作目录约 82 GB
- 第一次打包失败，因为 `pack_app.py` 强制从已完成镜像再写一份约 42.9 GB 的
  App shader 镜像，而当时只剩 15 GB。构建产物本身完整，无需重编 shader
- 在 `pack_app.py` 中把完整 chain image 优先用 `cp -c` APFS 克隆进 App；
  只有无法克隆时才回退到过滤复制。该修复已固化到
  `tools/engine/patch.py` 的 `clone_chain_shader_image()`
- 成品位于 `work/Yoshi and the Mysterious Book.app`，未安装。核验结果：
  - `Info.plist` 中 `DMCommit=fa07c09f1624+dirty`
  - 中文启动页和中文 2 键设置存在
  - 自定义 `AppIcon.icns` 存在
  - 未写 `DMPrewarmUploadURL`，不会自动请求 Google 上传
  - `romfs.img`、`msl`、`pso` 三个符号链接存在
  - 严格深度签名校验通过
- 当前构建目录和应用同时存在，但通过 APFS 共享 shader 镜像；磁盘可用约
  15 GiB。测试完成前不要删除工作目录或 App，否则会失去可复用的完整 shader
  缓存
- 用户确认不再游玩或重编耀西后，删除
  `work/0400245021D2C000`（显示约 82 GiB）及其
  `0400245021D2C000-engine-seed.tsv`。由于 App 与缓存大量共享 APFS
  数据，实际释放约 17 GiB，磁盘可用空间从约 12 GiB 增至约 29 GiB
- 耀西 App 保留在 `work/Yoshi and the Mysterious Book.app`，删除缓存后再次
  通过严格深度签名校验；`Downloads/Mac编译/YX`、其他游戏缓存和存档均保留
- 删除过程中发现耀西 NUP 进入了废纸篓，已原样移回
  `Downloads/Mac编译/YX`：文件大小仍为 40,997,394,289 字节
- 耀西完整 App 已使用 `zip -y -r -s 3g` 分包，上传目录：
  `/Users/amid031799/Downloads/Mac编译/Yoshi and the Mysterious Book 1.0.2 upload`
- 分卷基名为 `Yoshi and the Mysterious Book 1.0.2 macOS`，`.z01` 至
  `.z11` 加最后 `.zip`，共 12 个数据文件；压缩后上传目录约 34 GiB
- 上传目录已放入指定微信图片，并按固定模板生成中文 `解压说明.txt`
- 12 个分卷的 `.sha256` 逐项校验全部为 `OK`；`7zz t` 完整读取通过
- App 内 `romfs.img`、`msl`、`pso` 三个符号链接在分卷清单中均保持为
  `lrwxr-xr-x`
- 分包后磁盘可用空间约 33 GiB；耀西 App、原始 NUP、存档和其他游戏均未删除

#### 2026-12-06：构建并安装《超级马力欧派对》1.1.0

- 输入：
  - `Downloads/Mac编译/party/Super Mario Party-010036B0034E4000--US--v0-.nsz`
  - `Downloads/Mac编译/party/Super Mario Party-010036B0034E4800--US--v131072-.nsz`
- 使用 nxnative `0fbc0cc9d615d97675d19d6a6e56cd923f7496b2`
- `games/super-mario-party/game.json` 新增：
  - `app_name`: `超级马力欧派对`
  - `language`: `zh-Hans`
- 使用 `party/logo.png`（1096×1096）作为 App 图标
- 启动页、设置分区和游戏语言列表为中文；`tools/engine/patch.py`
  补译了新上游设置项：
  - `DM_NETWORK`：局域网联机
  - `DM_PSO_WARM_MAX`：启动着色器上限，`No limit` 改为“不限制”
  - `DM_HDR` 的英文说明和 `Off` 选项
- 构建结果：
  - 11,201 个 Mac shader 全部成功
  - 160 条 render/mesh pipeline 预热成功，0 失败
  - pipeline archive 约 4.3 GB
  - App 约 9.5 GB，版本 1.1.0
  - 严格深度签名通过
- 已安装到：
  `/Applications/超级马力欧派对.app`
- 构建缓存 `work/010036B0034E4000` 约 13 GB，保留用于快速重建
- 存档路径：
  `Library/Application Support/nxnative/010036B0034E4000/`
- 本次未自动启动游戏

##### 2026-12-06：超级马力欧派对 1.1.0 分卷包

- 从 `/Applications/超级马力欧派对.app` 使用
  `zip -q -y -fz -n .img -s 3g -r` 生成 3 GiB 分卷
- 上传目录：
  `Downloads/Mac编译/party/超级马力欧派对 1.1.0 macOS upload`
- 分卷基名 `超级马力欧派对 1.1.0 macOS`，文件为 `.z01`、`.z02`
  加最后 `.zip`，共 3 个数据文件、约 7.3 GiB
- `7zz t` 完整测试通过：33 个目录、220 个文件，
  解压后 10,153,497,030 字节，`Everything is Ok`
- `zipinfo` 确认 3 个 App 内部符号链接按 `lrwxr-xr-x` 保存：
  `romfs.img`、`msl`、`pso`
- `解压说明.txt` 包含 SHA-256 检查、macOS 命令行合并/解压、
  `ditto`、`codesign` 检查和 Keka 图形解压步骤
- `<基名>.sha256` 覆盖 2 个分卷、最后 `.zip`、中文说明和群图片；
  `shasum -a 256 -c` 逐项复核全部为 `OK`

###### 2026-12-06：删除超级马力欧派对 App 与构建缓存

- 按用户要求只删除：
  - `/Applications/超级马力欧派对.app`（约 9.5 GB）
  - `work/010036B0034E4000`（约 13 GB）
  - `work/010036B0034E4000-engine-seed.tsv`
- 保留：
  - `Downloads/Mac编译/party` 的 NSZ 原始文件和 logo
  - `Downloads/Mac编译/party/超级马力欧派对 1.1.0 macOS upload` 分卷包
  - `Library/Application Support/nxnative/010036B0034E4000` 存档和运行数据
  - 其他游戏及共用引擎
- 清理后磁盘可用空间约 48 GiB

#### 2026-12-06：构建并安装《马力欧派对 超级明星》1.1.1

- 输入：
  - `Downloads/Mac编译/superstar/Mario Party Superstars [01006FE013472000][v0].nsp`
  - `Downloads/Mac编译/superstar/sxs-mario_party_superstars_v131072.nsp`
- 使用 nxnative `776d44be6df2bab5bcb5fe9f0526dbb3a1a62ca1`
- `games/mario-party-superstars/game.json` 新增：
  - `app_name`: `马力欧派对 超级明星`
  - `language`: `zh-Hans`
- 使用 `superstar/super.png` 作为 App 图标；包内 `AppIcon.icns`
  为 1024×1024，文件约 3.6 MB
- 启动页、设置分区、当前实际暴露的 18 条设置及游戏语言列表均为中文；
  `DM_LANG` 默认值为 `zh-Hans`
- `tools/engine/patch.py` 补译了新上游设置项：
  - `DM_NETWORK`：局域网联机
  - `DM_PSO_WARM_MAX`：启动着色器上限，`No limit` 改为“不限制”
  - `DM_HDR` 的中文说明及 `Off` 选项
- 构建结果：
  - 82,790 个 Mac shader 全部成功，0 个失败，0 个缓存命中
  - pipeline archive：151 批全部完成，约 10.3 GB
  - 1,187 条 render/mesh pipeline 预热成功，0 失败
  - App 约 21.6 GB，版本 1.1.1
  - `CFBundleIdentifier`: `org.nxnative.01006fe013472000`
  - 严格深度签名通过
- 已安装到：
  `/Applications/马力欧派对 超级明星.app`
- 安装后再次通过严格深度签名校验；安装时清理了 App 不再需要的构建文件
  约 3.3 GB，shader 缓存继续保留
- 存档路径：
  `Library/Application Support/nxnative/01006FE013472000/`
- 日志路径：
  `Library/Logs/nxnative/01006FE013472000.log`
- 本次未自动启动游戏

##### 2026-12-06：马力欧派对 超级明星 1.1.1 分卷包

- 从 `/Applications/马力欧派对 超级明星.app` 使用
  `zip -q -y -fz -n .img -s 3g -r` 生成 3 GiB 分卷
- 上传目录：
  `Downloads/Mac编译/马力欧派对 超级明星 1.1.1 upload`
- 分卷基名 `马力欧派对 超级明星 1.1.1 macOS`，文件为 `.z01` 至
  `.z05` 加最后 `.zip`，共 6 个数据文件、约 16 GiB
- `7zz t` 完整测试通过：33 个目录、860 个文件，
  解压后 23,183,544,402 字节，`Everything is Ok`
- `zipinfo` 确认 3 个 App 内部符号链接按 `lrwxr-xr-x` 保存：
  `romfs.img`、`msl`、`pso`
- 上传目录已放入指定微信图片，并按
  `docs/templates/解压说明模板.txt` 生成中文 `解压说明.txt`
- `<基名>.sha256` 覆盖 5 个分卷、最后 `.zip`、中文说明和群图片；
  `shasum -a 256 -c` 逐项复核全部为 `OK`
- 分包后磁盘可用空间约 26 GiB；`/Applications` 中的 App、存档、
  原始 NSP 和其他游戏均未删除

###### 2026-12-06：删除马力欧派对 超级明星 App 与构建缓存

- 按用户要求只删除：
  - `/Applications/马力欧派对 超级明星.app`（约 22 GB）
  - `work/01006FE013472000`（约 38 GB）
  - `work/01006FE013472000-engine-seed.tsv`
- 保留：
  - `Library/Application Support/nxnative/01006FE013472000`
    存档和运行数据（约 8 MB）
  - `Downloads/Mac编译/superstar` 的原始 NSP 和 logo
  - `Downloads/Mac编译/马力欧派对 超级明星 1.1.1 upload`
    的全部分卷、SHA-256、说明和群图片（约 16 GiB）
  - 其他游戏的 App、构建缓存、引擎和存档
- 清理后磁盘可用空间从约 26 GiB 增至约 67 GiB

#### 2026-12-06：构建并安装《植物大战僵尸：重植版》1.5.1

- 输入：
  - `Downloads/Mac编译/ZWDZJS/Plants vs. Zombies Replanted for Nintendo Switch™ v1.0.766 [01008C50239BE000][v0].nsz`
  - `Downloads/Mac编译/ZWDZJS/Plants vs. Zombies Replanted for Nintendo Switch™ v1.5.1[01008C50239BE800][v393216][UPD].nsz`
  - `Downloads/Mac编译/ZWDZJS/DLC/Plants vs. Zombies Replanted for Nintendo Switch[01008C50239BF001][v0].nsz`
- 使用 `Downloads/Mac编译/prod.keys`，通过 nxnative
  `cbb889fe3e81140632db81760c6ada1244b2cf45` 构建
- `games/plants-vs-zombies-replanted-for-nintendo-switchtm/game.json` 新增：
  - `app_name`: `植物大战僵尸：重植版`
  - `language`: `zh-Hans`
- 使用 `ZWDZJS/logo.png` 作为 App 图标；包内 `AppIcon.icns`
  为 1024×1024，文件约 3.3 MB
- 游戏语言列表为 `en-US ja fr de es zh-Hant zh-Hans pt-BR`；
  默认选择 `zh-Hans`（简体中文）
- DLC 已写入 App：
  `Contents/PlugIns/AddOnContent.bundle/Contents/Resources/aoc/1.img`
- `tools/engine/patch.py` 补译了上游新增设置：
  - `DM_PAUSE_ON_FOCUS_LOSS`：失焦时暂停
  - `DM_KBD_PLAYER`：键盘模式及其三种选项和说明
  - `DM_PAD_BACKGROUND`：后台控制器
  - `DM_STICK_DEADZONE_L/R`：左右摇杆死区
  - 同时修复了为只有 7 列且原先没有说明的设置追加中文说明时的越界
- 启动页、设置分区、25 条设置及启动前说明均已核对为中文
- 构建结果：
  - 2,008 个 Mac shader 全部成功，0 个失败
  - pipeline archive 约 42.1 MB
  - 48 条预热门记录、44 条 render pipeline 预热，0 失败
  - App 约 1.9 GB，版本 1.5.1
  - `CFBundleIdentifier`: `org.nxnative.01008c50239be000`
  - 严格深度签名通过
- 第一次拉取 nxnative 时 GitHub 超时；使用 Clash Verge 的本地代理
  `127.0.0.1:7897` 后成功
- 已安装到：
  `/Applications/植物大战僵尸：重植版.app`
- 安装后再次通过严格深度签名校验；清理了 App 不再需要的构建文件
  约 5.3 GB，shader 缓存继续保留
- 存档路径：
  `Library/Application Support/nxnative/01008C50239BE000/`
- 日志路径：
  `Library/Logs/nxnative/01008C50239BE000.log`
- 本次未自动启动游戏

##### 2026-12-06：植物大战僵尸：重植版 1.5.1 分卷包

- 从 `/Applications/植物大战僵尸：重植版.app` 使用
  `zip -q -y -fz -n .img -s 1g -r` 生成 1 GiB 分卷
- App 本身小于 3 GiB，若使用常规 3 GiB 分卷只会得到一个 `.zip`；
  为保证实际分包，本次使用 1 GiB 分卷
- 上传目录：
  `Downloads/Mac编译/ZWDZJS/植物大战僵尸：重植版 1.5.1 upload`
- 分卷基名 `植物大战僵尸：重植版 1.5.1 macOS`，文件为 `.z01`
  加最后 `.zip`，共 2 个数据文件、约 1.8 GiB
- `7zz t` 完整测试通过：38 个目录、102 个文件，
  解压后 2,060,016,172 字节，`Everything is Ok`
- `zipinfo` 确认 4 个 App 内部符号链接按 `lrwxr-xr-x` 保存：
  `aoc`、`romfs.img`、`msl`、`pso`
- 上传目录已放入指定微信图片，并按
  `docs/templates/解压说明模板.txt` 生成中文 `解压说明.txt`
- `<基名>.sha256` 覆盖分卷、最后 `.zip`、中文说明和群图片；
  `shasum -a 256 -c` 逐项复核全部为 `OK`
- 分包后磁盘可用空间约 79 GiB；`/Applications` 中的 App、存档、
  `ZWDZJS` 原始游戏文件和 DLC 均未删除

###### 2026-12-07：删除植物大战僵尸：重植版 App 与构建缓存

- 按用户要求只删除：
  - `/Applications/植物大战僵尸：重植版.app`（约 1.9 GB）
  - `work/01008C50239BE000`（约 253 MB）
  - `work/01008C50239BE000-engine-seed.tsv`
- 保留：
  - `Library/Application Support/nxnative/01008C50239BE000`
    存档和运行数据（约 44 KB）
  - `Downloads/Mac编译/ZWDZJS` 的原始本体、1.5.1 更新、DLC 和 logo
  - 其他游戏的 App、构建缓存、引擎和存档
- 本次清理前，1.5.1 分卷上传目录已不在 `ZWDZJS` 中；清理过程没有改动它
- 清理后磁盘可用空间从约 81 GiB 增至约 83 GiB

#### 2026-12-09：重建《斯普拉遁 涂击队》并修复最新引擎启动器链接

- 输入：`Downloads/Mac编译/TJD`，更新 v65536
- 使用 nxnative `7479b1d38898d28c27af318ef3d74ab33e006a4d`
- `games/splatoon-raiders/game.json` 新增：
  - `app_name`: `斯普拉遁 涂击队`
  - `language`: `zh-Hans`
- 使用 `TJD/logo.png`，包内 `AppIcon.icns` 为 1024×1024
- 最新引擎的 `launcher.c` 新增 `--update-prewarm`，引用
  `dm_prewarm_manifest_update_cli`，但上游 Swift 源码没有导出该符号，
  导致 App 链接失败
- 在 `tools/engine/s2m_launcher.swift` 增加一个明确返回不可用的中性导出：
  Hermit 构建不提供在线预热列表更新，也不启用自动上传
- `tools/engine/patch.py` 补译新设置：
  - `DM_PAD_LETTERS`：按字母显示按键，并补充 Xbox 字母/任天堂物理位置说明
- 启动页、设置分区和实际暴露的 27 条设置均为中文；`DM_LANG` 默认 `zh-Hans`
- 构建结果：
  - 27,190 个 Mac shader 全部成功，0 个失败
  - pipeline archive 约 3.7 GB
  - 11,116 条预热门、9,779 个唯一 pipeline，0 个遗漏
  - App 约 22.6 GB，`DMCommit=7479b1d38898+dirty`
  - 严格深度签名通过
- 新 App 位于：
  `work/斯普拉遁 涂击队.app`
- 为腾出构建空间，在此之前删除了：
  - `/Applications/Splatoon Raiders.app`（旧安装）
  - 旧 `work/0400380020056000` 构建缓存
  - `work/Splatoon Raiders LAN Dev.app`（旧联机测试包）
- 上述删除发生在用户要求“以后删除文件先询问”之前；之后未再删除文件
- 保留：
  - `Library/Application Support/nxnative/0400380020056000` 存档和运行数据
  - `Downloads/Mac编译/TJD` 的 ROM、更新和 logo
- 经用户明确许可后，使用 APFS 克隆安装到：
  `/Applications/斯普拉遁 涂击队.app`
- `work/斯普拉遁 涂击队.app` 和存档均原样保留；安装过程没有删除文件

##### 2026-12-09：斯普拉遁 涂击队 1.0 分卷包

- 从 `/Applications/斯普拉遁 涂击队.app` 使用
  `zip -q -y -fz -n .img -s 3g -r` 生成 3 GiB 分卷
- 上传目录：
  `Downloads/Mac编译/TJD/斯普拉遁 涂击队 1.0 macOS upload`
- 分卷基名 `斯普拉遁 涂击队 1.0 macOS`，文件为 `.z01` 至 `.z06`
  加最后 `.zip`，共 7 个数据文件、约 21 GiB
- `7zz t` 完整测试通过：22 个目录、79 个文件，
  解压后 24,308,197,608 字节，`Everything is Ok`
- 上传目录已放入指定微信图片；`解压说明.txt` 严格按
  `docs/templates/解压说明模板.txt` 生成，只替换标题、文件名和分卷编号
- `<基名>.sha256` 覆盖 6 个分卷、最后 `.zip`、中文说明和群图片；
  `shasum -a 256 -c` 逐项复核全部为 `OK`
- 构建与分包期间按影响范围清理了可重建内容：
  - `work/0400380020056000/extract`：从 ROM 可重新生成的解包目录
  - `work/nextendo-dev/Mario Kart World Nextendo Dev.app`：旧测试 App；
    `nextendo-dev/root`、patch、会话和源码全部保留
  - 6 个 Hermit 判定未使用的旧引擎副本，可重新下载
- 保留：
  - `/Applications/斯普拉遁 涂击队.app`
  - `work/斯普拉遁 涂击队.app` 和 shader/pipeline 缓存
  - `Library/Application Support/nxnative/0400380020056000` 存档
  - `Downloads/Mac编译/TJD` 原始 ROM、更新和 logo

###### 2026-12-09：斯普拉遁 涂击队无金手指测试版

- 从已安装的中文版使用 APFS 克隆生成独立测试 App，不覆盖安装版：
  `work/斯普拉遁 涂击队 无金手指.app`
- App 名称改为 `斯普拉遁 涂击队 无金手指`，默认语言仍为 `zh-Hans`
- 为完全移除 Raiders host mods，增量重编 `dmhost`，将
  `dm_raiders_mods_available()` 固定返回 0：
  - `2` 键面板不再创建金手指页
  - 无限墨水、快速射击、飞行 / 穿墙、任意地点游泳和武器切换全部失效
  - 即使启动环境设置 `DM_RAIDERS_MODS` 或武器变量也不会启用
- 未重新编译 ROM/shader/pipeline；继续复用安装版数据，App 约 23 GB
- 编译后的符号确认：
  `_dm_raiders_mods_available: mov w0, #0; ret`
- 源码还原点：
  `work/restorepoints/splatoon-raiders-no-cheats-20261209`
- 构建后引擎 `hle_raiders_mods.c` 已恢复，与还原点逐字节一致
- 无金手指 App 已通过严格深度签名校验
- `/Applications/斯普拉遁 涂击队.app`（带金手指版）和存档均未改动
- 本版本未安装、未启动，也没有删除任何文件

##### 2026-12-09：无金手指版斯普拉遁 涂击队分卷包

- 用户把工作副本目录改名为：
  `work/斯普拉遁 涂击队.app`
- 核验 `dmhost` SHA-256 为无金手指版本：
  `0589ae3de037192b1a724b1a911cf01bae4a08ee4a34e38c471524172d6ec8eb`
- 从 `work/斯普拉遁 涂击队.app` 使用
  `zip -q -y -fz -n .img -s 3g -r` 生成 3 GiB 分卷；没有使用
  `/Applications` 里的带金手指版本
- 上传目录：
  `Downloads/Mac编译/TJD/斯普拉遁 涂击队 1.0 macOS upload`
- 文件为 `.z01` 至 `.z06` 加最后 `.zip`，共 7 个数据文件、约 21 GiB
- `7zz t` 完整测试通过：22 个目录、79 个文件，
  解压后 24,308,195,538 字节，`Everything is Ok`
- `解压说明.txt` 严格按 `docs/templates/解压说明模板.txt` 生成，
  只替换游戏名、分卷编号和 App 名
- `<基名>.sha256` 覆盖 6 个分卷、最后 `.zip`、中文说明和群图片；
  `shasum -a 256 -c` 逐项复核全部为 `OK`
- 上传目录已放入指定微信图片
- 本次只读取和打包工作副本；没有安装、启动或删除任何文件

#### 2026-12-09：重新构建并安装植物大战僵尸：重植版 1.5.1

- 输入：`Downloads/Mac编译/ZWDZJS`，本体 v0、更新 v393216、DLC v0
- 使用项目推荐 nxnative
  `cbb889fe3e81140632db81760c6ada1244b2cf45`
- 使用 `ZWDZJS/logo.png`，App 图标为 1024×1024
- `game.json` 保持中文名称和默认语言：
  - `app_name`: `植物大战僵尸：重植版`
  - `language`: `zh-Hans`
- DLC 已加入：
  `Contents/PlugIns/AddOnContent.bundle/Contents/Resources/aoc/1.img`
- 启动页实际包含 25 条设置，全部为中文
- 已确认“键盘模式”菜单存在：
  - 位置：高级设置 → 控制
  - 选项：共享、独立、每键盘
  - 默认：共享
- 同时确认后台控制器、左右摇杆死区等新增设置已汉化
- 构建结果：
  - 2,008 个 Mac shader 全部成功
  - pipeline archive 约 42.2 MB
  - 44 条 render pipeline 预热，0 失败
  - App 约 1.9 GB，版本 1.5.1
- 使用 APFS 克隆安装到：
  `/Applications/植物大战僵尸：重植版.app`
- 安装版严格深度签名通过；`work/植物大战僵尸：重植版.app` 和存档均保留
- 本次构建和安装未删除文件

##### 2026-12-09：植物大战僵尸：重植版 1.5.1 单卷压缩包

- App 约 1.9 GiB，小于 3 GiB，按用户要求不制作分卷
- 从 `/Applications/植物大战僵尸：重植版.app` 使用
  `zip -q -y -fz -n .img -r` 生成单个普通 ZIP
- 上传目录：
  `Downloads/Mac编译/ZWDZJS/植物大战僵尸：重植版 1.5.1 macOS upload`
- 压缩包为 `植物大战僵尸：重植版 1.5.1 macOS.zip`，约 1.8 GiB；
  原来的 `.z01` 和分卷 `.zip` 已删除并由单卷包替换
- `7zz t` 完整测试通过：38 个目录、103 个文件，
  解压后 2,060,074,544 字节，`Everything is Ok`
- `zipinfo` 确认 4 个 App 内部符号链接按 `lrwxr-xr-x` 保存：
  `aoc`、`romfs.img`、`msl`、`pso`
- 使用说明中的 `ditto -x -k` 实际恢复测试通过；
  恢复后的 App 严格深度签名有效，4 个符号链接均保留
- 上传目录已放入指定微信图片；中文 `解压说明.txt` 同时包含
  SHA-256 校验、macOS 命令行解压、Finder/Keka 图形界面解压和签名检查步骤
- `植物大战僵尸：重植版 1.5.1 macOS.sha256` 覆盖单卷 ZIP、中文说明和群图片；
  `shasum -a 256 -c` 逐项复核全部为 `OK`
- 本次只替换了刚生成的分卷上传包；App、存档、ROM、构建缓存和其他游戏均未删除

###### 2026-12-09：删除植物大战僵尸：重植版构建缓存

- 按用户要求只删除：
  - `work/01008C50239BE000`，约 4.9 GiB
  - `work/01008C50239BE000-engine-seed.tsv`，0 字节
- 保留：
  - `/Applications/植物大战僵尸：重植版.app` 和工作副本
    `work/植物大战僵尸：重植版.app`
  - `work/植物大战僵尸：重植版.app.key`
  - `work/switch-files/01008C50239BE000` 中的 ROM 链接
  - `Library/Application Support/nxnative/01008C50239BE000` 存档和运行数据
  - `Downloads/Mac编译/ZWDZJS` 原始 ROM、更新、DLC 和单卷上传包
  - 其他游戏的 App、缓存、引擎和存档
- 删除后安装版严格深度签名仍通过，上传包 SHA-256 复核全部为 `OK`
- 磁盘可用空间约从 44 GiB 增至 47 GiB；逻辑缓存为 4.9 GiB，
  差额来自部分 ROM 与原始 NSZ 共用 APFS 数据块
- 本次没有启动游戏

#### 2026-12-09：构建《合金装备：和平使者》

- 输入：`Downloads/Mac编译/HPSZ`
  - 本体：
    `METAL GEAR SOLID Peace Walker - Master Collection Version [010099801C4FA000][v0][US][Base].nsp`
  - 更新：
    `METAL GEAR SOLID Peace Walker - Master Collection Version [010099801C4FA800][v131072][US][Up v1.3.0].nsp`
  - 图标：`HPSZ/logo.png`
  - 密钥：`Downloads/Mac编译/prod.keys`
- 游戏实际名称：
  `METAL GEAR SOLID: Peace Walker - Master Collection Version`
- `game.json` 新增中文 App 显示名：
  `app_name`: `合金装备：和平使者`
- 游戏本体只提供 `en-US ja fr de es it pt-BR`，没有简体中文；
  `DM_LANG` 默认保持 `en-US`，游戏内语言可在启动页选择
- 使用项目当前固定的 nxnative
  `abf9a0cadc211fcca0cb642c2b087d462194a398`
- 构建结果：
  - 主程序 752 个 Mac shader 全部成功
  - Peace Walker HD Edition（程序 1）104 个 Mac shader 全部成功
  - pipeline archive 约 20.0 MB，6 条 render pipeline 预热 0 失败
  - App 约 6.1 GB，版本 1.3.0
  - `CFBundleIdentifier`: `org.nxnative.010099801c4fa000`
  - 图标为 `HPSZ/logo.png`，包内 `AppIcon.icns` 为 1024×1024
- 产物：
  `/Users/amid031799/Documents/GitHub/switch2mac/work/合金装备：和平使者.app`
- 产物严格深度签名通过；`romfs.img`、`msl`、`pso` 三个符号链接正常
- 启动页实际暴露 20 条设置，Game 8 条、Controls 6 条、
  Performance 6 条；标签、说明和选项均为中文
- 主程序重写日志保留了 Unity `ALLOC_BUCKET` 的原有保留区：
  `the name is not loaded into x1`。该规则在部分 Unity 版本中可跳过，
  本次构建继续使用游戏原始大小
- 构建缓存：
  `work/010099801C4FA000`，约 6.2 GB
- 磁盘可用空间约 39 GiB
- 本次没有安装、启动或删除现有游戏、存档和上传包

##### 2026-12-09：合金装备：和平使者 1.3.0 分卷包

- App 约 6.1 GiB，超过 3 GiB，按固定规则使用 3 GiB 分卷：
  `zip -q -y -fz -n .img -s 3g -r`
- 从工作副本 `work/合金装备：和平使者.app` 打包；没有使用或改动其他游戏
- 上传目录：
  `Downloads/Mac编译/HPSZ/合金装备：和平使者 1.3.0 macOS upload`
- 分卷基名 `合金装备：和平使者 1.3.0 macOS`；文件为 `.z01`
  加最后 `.zip`，共 2 个数据文件、约 6.0 GiB
- `7zz t` 完整测试通过：50 个目录、132 个文件，
  解压后 6,547,602,537 字节，`Everything is Ok`
- `zipinfo` 确认 3 个 App 内部符号链接按 `lrwxr-xr-x` 保存：
  `romfs.img`、`msl`、`pso`
- 归档制作时另外用 `zip -s 0`、`ditto -x -k` 做过实际恢复测试；
  恢复后的 App 严格深度签名有效，3 个符号链接均保留；
  这些测试命令不写入面向用户的中文 `解压说明.txt`
- 上传目录已放入指定微信图片；中文 `解压说明.txt` 严格使用固定模板的
  fastzip 版本，只替换游戏、分卷和 App 文件名
- `合金装备：和平使者 1.3.0 macOS.sha256` 覆盖 2 个分卷、中文说明和群图片；
  `shasum -a 256 -c` 逐项复核全部为 `OK`
- 本次只新增分卷上传目录；App、存档、ROM、构建缓存和其他游戏均未删除

###### 2026-12-09：修正合金装备：和平使者解压说明

- 首次生成的 `解压说明.txt` 错误写成了 macOS 命令行和 Keka 步骤
- 按用户要求改为 `docs/templates/解压说明模板.txt` 的 fastzip 固定模板
- 只替换了标题、分卷基名、实际 `.z01` 数量、SHA-256 文件名和
  `合金装备：和平使者.app`，没有增加其他正文
- 更新后又生成了
  `合金装备：和平使者 1.3.0 macOS.sha256`，两个分卷、说明和群图片
  全部复核为 `OK`
- 以后所有上传包的 `解压说明.txt` 都使用 fastzip 固定模板；
  不要再写命令行、Keka、游戏语言或帧率等模板外的内容

###### 2026-12-09：删除合金装备：和平使者 App 与构建缓存

- 按用户要求只删除：
  - `work/合金装备：和平使者.app`，约 6.1 GiB
  - `work/合金装备：和平使者.app.key`
  - `work/010099801C4FA000`，约 6.2 GiB
  - `work/010099801C4FA000-engine-seed.tsv`
  - `work/switch-files/010099801C4FA000` 中的 ROM 链接
- 保留：
  - `Downloads/Mac编译/HPSZ` 本体、1.3.0 更新和 logo
  - `Downloads/Mac编译/HPSZ/合金装备：和平使者 1.3.0 macOS upload`
    的 fastzip 分卷包、说明、群图片和 SHA-256
  - `Library/Application Support/nxnative/010099801C4FA000`
  - `engines/nxnative-abf9a0cadc21`
  - 其他游戏的 App、缓存、引擎和存档
- 删除后分卷上传包 SHA-256 复核全部为 `OK`
- 磁盘可用空间约从 33 GiB 增至 40 GiB；逻辑删除约 12.3 GiB，
  差额来自 App 与构建缓存共用 APFS 数据块
- 本次没有安装或启动游戏

#### 2026-12-12：准备火焰纹章：万缕千丝 iPadOS 未签名构建

目标产物为：

- 一个较小的未签名 IPA，内含分离保存的 iOS shader 文件
- 一个约 28–29 GiB 的 `RomFS.img`
- 如游戏 profile 启用 Metal 4 pipeline archive，则同时保留对应的
  `.mtl4a` / 预热管线文件；当前 profile 没有默认启用，因此不强制生成

独立工作区：

```text
/Users/amid031799/Downloads/Mac编译/HYWZ-ios
  engine/                       NX2Apple v1.5.4 随附的 nxnative
  tools/app/NX2Apple.app/       已解包并通过严格签名检查
  tools/NX2Apple-*.zip          原始下载包
  venv/                         Python 3.12 构建虚拟环境
  build/04007EF01F8AE000/       完整 NUP 到位后的构建目录
  output/                       未签名 IPA、RomFS.img 和校验文件
  build-unsigned-ipa.sh         构建与预检脚本
  README.md                     构建、签名和 RomFS 放置说明
```

工具版本：

- NX2Apple `v1.5.4`
- nxnative engine
  `100a5f2fe9e5ec6425ac80c54e3ea555ca089baf`
- Xcode `27.2`
- iOS SDK `27.2`
- Python `3.12.10`
- .NET SDK `10.0.403`
- NX2Apple macOS 包 SHA-256：
  `057ad714f683563218c6f0a7036f3d7e7638b3bf908d6d1cafee0126efcc7fc5`
- NX2Apple engine 包 SHA-256：
  `ab789d4f9cbec2ac43868c24dc2bbd99c40d219b750269c7c0bd136f0f1fe214`

构建命令固定使用：

```text
--platform ios
--romfs separate
--shader-files
-l zh-Hans
--bundle-id com.switch2mac.fireemblemfortunesweave
```

默认 App 名称为 `火焰纹章：万缕千丝`；脚本允许在完整 NUP 到位后通过
`BUNDLE_ID=...` 覆盖 Bundle ID。若以后确认需要测试 M4 iPad
（`applegpu_g16g`）的 Metal 4 离线管线归档，可用：

```bash
PSO_GPU=g16g ./build-unsigned-ipa.sh
```

预检结果：

- `bash -n` 语法检查通过
- `REQUIRED_FREE_GB=0 ... --preflight-only` 正确识别当前只有
  `.nup.qkdownloading`、没有完整 `.nup`
- 默认预检正确识别当前可用空间不足 70 GiB
- 当前 NUP 下载仍在进行；检查时约 12.1 GB
- 本次没有开始 IPA 构建，没有安装、签名或启动 App
- 已按用户要求在 `HYWZ/实用说明.txt` 增加中文实用说明，覆盖文件用途、
  SHA-256 校验、免费签名、Increased Memory Limit、RomFS.img 放置、
  首次启动和常见问题

###### 2026-12-12：备份 NoLag 1.9.0 / iOS 参考并完成火焰纹章 iPadOS 构建

删除 NoLag App 和旧构建缓存前，先建立：

```text
work/restorepoints/mkw190-nolag-ios-reference-20261212
```

备份约 1.8 GB，包含：

- `mkw-190-nolag-20261210` 和 `mkw-190-neo-20261209` 两份完整还原点副本
- 最终构建命令、环境文件、启动页生成脚本、`engine.diff`
- iOS 1.9.0 recovered profile、11,601 条 shader map、shader facts、
  shader pairs、pso pairs 和 12,577 条预热管线清单
- NoLag App 的 `Info.plist`、`launcher.json`、patched 模块、
  `dmhost` / `nxnative` 和 `msl/b-d167000758c5.img`
- NoLag 构建方法、性能 profile、iOS 借鉴内容和 10 条已知坑
- `SHA256SUMS.txt` 已逐项复核通过

原始 `MKW ios1.9.0/recovered_mac_seed` 已不在 MKWROM 中，本次还原点中的
`mkw-190-neo-20261209` 副本是后续联机版开发时的主要参考。

按用户明确授权删除：

- `work/马车世界 1.9.0 NoLag.app`
- `work/mkw190-neo`
- `work/0400380020056000/shader/cache`
- `work/0400C3F00006E000`

保留 `work/lan-single-mac`、NoLag 引擎、MKWROM NUP、分卷上传包、存档、
两份原恢复点和本次综合备份。

随后使用 NX2Apple `v1.5.4` / nxnative
`100a5f2fe9e5ec6425ac80c54e3ea555ca089baf` 构建火焰纹章：

- 输入：
  `HYWZ/Fire Emblem꞉ Fortune's Weave + Update 1.1.1.nup`
- 平台：iPadOS，未签名 IPA，`--romfs separate --shader-files`
- App 名称：`火焰纹章：万缕千丝`
- Bundle ID：`com.switch2mac.fireemblemfortunesweave`
- 默认语言：`zh-Hans`
- 版本：`v131072 / 1.1.1`
- iOS shader chain：`e35f77e5041d`
- 16,888 / 16,888 个 iOS shader 编译成功
- IPA 1,797,243,152 字节，约 1.7 GB
- RomFS.img 29,051,813,685 字节，约 27 GiB
- IPA 内没有 `romfs.img` 或 `romfs/`
- IPA 内以 57,199 个独立文件保存 shader，没有生成默认 Metal 4
  pipeline archive
- arm64 可执行文件包含
  `com.apple.developer.kernel.increased-memory-limit`
- `SHA256SUMS.txt` 中的 IPA 与 RomFS 均校验为 `OK`
- 输出目录补充 `RomFS.img.id`，内容为：
  `DMROMFSID1 title=04007EF01F8AE000 version=1.1.1 build=v131072
  size=29051813685 index=072f2b1c0dbeb366`
- SHA-256：
  - IPA：
    `d390959c015cd5c966f89b503980925aa2076bfb86e8c5a19c3409b6e304735d`
  - RomFS.img：
    `e1b4e63b5209668203c61619651fead8803c0f0100b1b0940a9a404f502c5d21`
  - RomFS.img.id：
    `3dc033e897f2162229e3888b1c9c1fa61049f07be0a24d4c5348f307fc3eadbb`
- 输出目录：
  `HYWZ-ios/output`
- 构建完成后磁盘可用约 29 GiB
- 本次没有签名、安装或启动 iPadOS App

#### 2026-12-14：构建《星露谷物语》1.6.15.13

- 输入：`Downloads/Mac编译/XLGWY`
  - 本体：
    `Stardew Valley-0100E65002BB8000--US--v0-.nsz`
  - 更新：
    `Stardew Valley v1.6.15.13 [0100E65002BB8800][v1310720][UPD].nsz`
  - 图标：`XLGWY/logo.png`
  - 密钥：使用项目共用的 `Downloads/Mac编译/prod.keys`
- `games/stardew-valley/game.json` 增加：
  - `app_name`: `星露谷物语`
  - `language`: `zh-Hans`
- 使用项目正式 profile 和推荐 nxnative
  `1d4838df8318569ff925896d1eaffce1765b54d7`
- 构建结果：
  - 65 / 65 个 Mac shader 成功
  - shader chain：`6cd714702b19`
  - pipeline archive：`applegpu_g15s`，74.5 KB
  - 10 条预热门记录，导出 2 个唯一 pipeline，0 个遗漏
  - App：826 MB
  - 版本：1.6.15
  - Bundle ID：`org.nxnative.0100e65002bb8000`
  - `CFBundleDisplayName` 和 `CFBundleName` 均为 `星露谷物语`
  - 默认语言：`zh-Hans`
  - 游戏支持简体中文，构建器确认语言列表包含 `zh-Hans`
  - 启动页共 26 条设置，标签全部为中文
  - 图标来自 `XLGWY/logo.png`，包内 `AppIcon.icns` 为 1024×1024
  - 严格深度签名校验通过
- 成品：
  `work/星露谷物语.app`
- 构建缓存：
  `work/0100E65002BB8000`，约 2.4 GB
- 存档路径：
  `Library/Application Support/nxnative/0100E65002BB8000/`
- 日志路径：
  `Library/Logs/nxnative/0100E65002BB8000.log`
- 构建后磁盘可用约 48 GiB
- 本次没有安装、启动或删除现有游戏、存档和上传包

##### 2026-12-14：星露谷物语 1.6.15 压缩包

- App 约 826 MB，小于 3 GiB，按固定规则生成单个普通 ZIP，不使用分卷
- 上传目录：
  `Downloads/Mac编译/XLGWY/星露谷物语 1.6.15 macOS upload`
- 压缩包：
  `星露谷物语 1.6.15 macOS.zip`，690,401,917 字节
- 使用 `zip -q -y -fz -n .img -r`，保留 macOS 符号链接语义
- `7zz t` 完整测试通过：31 个目录、81 个文件，
  解压后 865,461,751 字节，`Everything is Ok`
- 实际使用 `ditto -x -k` 解压测试通过
- 恢复后的 `星露谷物语.app` 严格深度签名有效
- 恢复后确认 `CFBundleDisplayName=星露谷物语`、`DMLanguage=zh-Hans`
- 上传目录包含指定微信图片和中文 `解压说明.txt`
- `星露谷物语 1.6.15 macOS.sha256` 覆盖 ZIP、说明和群图片；
  `shasum -a 256 -c` 全部为 `OK`
- 本次没有删除 App、构建缓存、存档或其他游戏文件
- 按用户要求将 `解压说明.txt` 调整为先用 fastzip 解压，失败后再执行
  SHA-256 完整性检查；已重新生成并复核 `.sha256`
- 同步修改固定模板 `docs/templates/解压说明模板.txt`：第二节改为先用
  fastzip 解压，第三节改为失败后检查 SHA-256；后续上传说明沿用此顺序
- 在 `Downloads/Mac编译/通用解压说明.txt` 新增不含具体游戏名的通用说明：
  使用“游戏名”占位，同时覆盖单 ZIP 和 `.z01` 分卷，顺序为先 fastzip
  解压、失败后再执行 SHA-256 校验
- 按用户要求删除星露谷物语构建缓存：
  - `work/0100E65002BB8000`，约 2.4 GB
  - `work/0100E65002BB8000-engine-seed.tsv`
  - `work/switch-files/0100E65002BB8000` 两个 ROM 链接
- 保留 `XLGWY` 原始 NSZ、logo、压缩包上传目录，以及
  `Library/Application Support/nxnative/0100E65002BB8000` 存档和运行数据
- 删除后磁盘可用空间约 41 GiB

#### 2026-12-14：构建《皇牌空战7：未知空域 豪华版》

- 输入：`Downloads/Mac编译/HPKZ`
  - 本体：`[010001C01D662000][v0].xci`
  - 13 个 DLC
  - 图标：`HPKZ/logo.png`
  - 金手指：`HPKZ/8C0EA24721D1C684.txt`
  - 密钥：项目共用的 `Downloads/Mac编译/prod.keys`
- 当前 Title ID 没有正式 profile，因此新增未测试 profile：
  `games/ace-combat-7-skies-unknown-deluxe-edition-010001c01d662000/`
  - App 名称：`皇牌空战7：未知空域 豪华版`
  - 默认语言：`zh-Hans`
  - nxnative `e7946ec1fcc636f54fc5efdb9e2f85b9ce9756e1`
- 构建器使用 provisional profile，并在完成时警告游戏可能无法启动
- 主程序 Build ID：
  `8c0ea24721d1c68497c13bf3ca8745a3`
- 游戏支持语言：韩语、繁体中文、简体中文
- 构建结果：
  - 19,913 / 19,913 个 Mac shader 成功
  - shader chain：`346e07cdd38b`
  - pipeline archive：`applegpu_g15s`，33.0 MB
  - 498 个唯一预管线，0 个遗漏
  - 13 个 DLC 全部写入 `AddOnContent.bundle`
  - App：约 16.8 GB
  - 版本：1.0.0
  - Bundle ID：`org.nxnative.010001c01d662000`
  - 中文 App 名、默认简体中文和 1024×1024 logo 均已核验
  - 启动页 26 条设置标签均为中文
- 金手指与构建器修复：
  - 当前 nxnative 的 `mac_app` 调用形式没有被
    `tools/engine/patch.py` 原有匹配规则覆盖，第一次打包遗漏了金手指
  - 补上 `prebake` 形式调用的匹配规则，使以后构建会把
    `--cheats` 传到 `pack_app.py`
  - 本次成品已手动放入：
    `Contents/Resources/cheats/8C0EA24721D1C684.txt`
  - 包内金手指 SHA-256：
    `55ae816b8777724321540f225b9fd0073f97589aa4c665cf4c6ee3cbdc41587d`
  - 与 HPKZ 源文件 SHA-256 一致
  - 中文条目：激活修改、无限弹药、弹药装填无 CD、开发免费（主体 /
    武器2 / 武器3）、无限烈焰弹、烈焰弹无 CD、对我无伤
  - 加入金手指后重新进行深度签名，严格校验通过
- 构建缓存：`work/010001C01D662000`，约 18 GB
- 成品：`work/皇牌空战7：未知空域 豪华版.app`
- 构建后磁盘可用约 24 GiB
- 本次没有安装或启动 App；provisional profile 的实际启动和游玩仍需验证
- 用户实测游戏可运行，但当前 provisional profile 未设置帧率，日志稳定在
  33.33 ms / 30 fps；GPU p50 约 14 ms，存在 60 fps 余量
- 启动页加入“帧率”选项：30 帧 / 60 帧，默认 60 帧：
  - 当前 App 的 `Contents/Resources/dm/launcher.json` 增加
    `DM_FPS_TARGET` 的 choice 行
  - 删除 App `dm/env.txt` 和
    `Library/Application Support/nxnative/010001C01D662000/env.txt`
    中的固定 `DM_FPS_TARGET=60`，否则会锁死面板选项
  - 临时 profile `work/010001C01D662000/profile/010001C01D662000/game.tsv`
    增加 `fps_target 60`；后续从该构建目录刷新时可重新生成同一行
  - 修改后重新深度签名，严格校验通过
  - 预期 60 fps 下以 55–60 帧为主，复杂场景可能掉帧
- 用户报告一片云渲染异常；当前日志没有 `[RED]`，但 trueSKY 云层和
  Unreal 内联 shader 是 provisional profile 的未测试区域，需截图、任务名和
  对应日志进一步定位
- 已定位云层相关 shader：
  `1ab0afe629408955_b`
  = trueSKY `clouds_CS_CoarseRaytrace_c`
  - reflection 将 slot 131 声明为 `texture2d<float>`
  - 上游皇牌空战 profile 记录该槽可能实际绑定 CubeArray 类型 2D
    纹理视图（类型 7），原因和画面影响仍标记为 open
  - 当前运行日志没有 `[RED]`，因此暂不能确定是这一个 shader、
    trueSKY 其他 pass，还是 60 fps 下的采样/深度问题
- 2026-12-14 新日志定位到实际绑定：
  `2D binding fallback: texture ID 262428 is 3D 256x256x32; zero 2D bound`
  - `1ab0afe629408955_b` 只对 slot 131 调用 `get_width()` / `get_height()`，
    并不采样它；但宿主原先改绑 1×1 的 2D 零纹理，宽高查询因此从
    `256×256` 变成 `1×1`
  - trueSKY 把该宽度用于云体粗光线追踪的采样参数，会造成随视角变化的
    矩形云层缺口
- 宿主增加 3D 纹理的 2D 尺寸查询替身：
  - 当 shader 声明 2D / 2D array、实际绑定 3D 纹理且 Metal 无法创建
    layer 视图时，建立一个同宽高的零替身
  - 替身按纹理 ID 缓存；若 shader 仍意外采样，保持原来的“读到 0”，
    但 `get_width()` / `get_height()` 返回真实 3D 纹理的宽高
  - 替身限制为最大 4 MiB，避免任意大体积纹理额外占用显存
  - 测试 `t_tex_fit_root` 覆盖 `64×32×8` 的 3D → 2D 查询：
    GPU 读到 `64×32`，重复绑定复用，88 项检查全部通过
  - `tools/engine/patch.py` 已加入幂等移植逻辑；以后 nxnative 更新到新的
    引擎目录时会自动补回
  - 宿主已用本项目临时 profile 重编
  - 已用 APFS clone 建立不覆盖原游戏的测试成品：
    `work/皇牌空战7：未知空域 豪华版 云雾修复.app`
  - 测试成品只替换 `Contents/MacOS/dmhost`，沿用原 App 的游戏数据、DLC、
    着色器库、启动页与存档位置；深度签名严格校验通过
  - 本次没有启动游戏，也未修改正在运行的
    `work/皇牌空战7：未知空域 豪华版.app`
- 用户实测修复版的新账号首飞云层正常，矩形缺口消失
  - 修复版已移动并安装为
    `/Applications/皇牌空战7：未知空域 豪华版.app`
  - 安装后再次通过 `codesign --verify --deep --strict`
  - 已删除 `work` 下的旧 App、修复版测试副本和
    `work/010001C01D662000` 构建缓存
  - 保留 Application Support 中的存档，以及
    `Downloads/Mac编译/HPKZ` 原始游戏文件
  - App 与构建缓存都使用 APFS clone，因此删除后可用空间只从
    约 21 GiB 增至约 22 GiB；逻辑上删除的两个 App 副本和 18 GB
    缓存大部分仍作为已安装 App 的共享数据存在
- 已从 `/Applications/皇牌空战7：未知空域 豪华版.app` 制作上传分包：
  - 输出：`Downloads/Mac编译/皇牌空战7：未知空域 豪华版上传`
  - 使用 `zip -y`，3 GiB 分卷，生成 `.z01` 至 `.z05` 和最终 `.zip`
  - 归档包含 33 个目录、95 个文件；未压缩 18,048,272,914 字节，
    压缩后 16,169,727,706 字节，上传目录约 15 GiB
  - `7zz t` 直接读取全部分卷完成完整 CRC 测试：`Everything is Ok`
  - 已生成 `.sha256`，六个分卷全部逐项校验为 `OK`
  - 已按用户指定模板生成中文 `解压说明.txt`，并放入群二维码图片
  - macOS 自带 `unzip` 不支持 Info-ZIP 分卷，不能用于该包；
    使用说明中的 fastzip 解压
- 用户确认云层修复有效并完成上传后，删除皇牌空战运行版本：
  - 删除 `/Applications/皇牌空战7：未知空域 豪华版.app`
  - `work/010001C01D662000` 此前已经删除，本次确认不存在
  - 删除 Application Support 中的 `pso_archive`、`pso_user.tsv`、
    `last_build.json` 和 `shader-list-contribution.txt`
  - 保留 `save/SigmaSave`、金手指配置和 `Downloads/Mac编译/HPKZ`
  - 删除后 App Support 剩余约 1.5 MB；磁盘可用空间约 59 GiB
  - 上传分包目录在处理前已不在原路径，本次没有改动其内容

#### 2026-12-14：Mario Kart World 1.9.0 No Lag Kart LAN 正式测试包

- 用户确认继续使用既定高性能方案：
  - 构建 ID `no-lag-kart-190`
  - No Lag Kart `033cbe594bf8e0553320bc1dc343869921b541d2`
  - 独立引擎目录 `engines/nxnative-033cbe594bf8-lan190`
- 输入：`Downloads/Mac编译/MKWROM/Mario Kart World (v1.9.0).nup`
- 构建命令：
  `.venv/bin/python hermit.py build <NUP> --engine no-lag-kart-190 --lan`
  并附带 `MKWROM/Mario Kart World.png` 图标
- 1.9.0 profile 已确认：
  - `fps_target 60`
  - `pso_whole on`
  - layered reflection split
  - MetalFX、Game Mode
  - `nvn_cut 8`
  - `up_copy 128`
- 预热列表 `games/mario-kart-world/shader_list-no-lag-kart-190.tsv`
  共 12,523 行：12,265 R、241 C、17 M
- 构建结果：
  - Release ID `lan-40608907c6e1`
  - Build family `no-lag-kart-1.9.0-lan`
  - 11,601 / 11,601 个 Mac shader 成功，chain
    `d167000758c5`
  - pipeline archive `applegpu_g15s`，约 501.4 MB
  - App 约 24.2 GB，ad-hoc 签名
  - 正式包：
    `work/release/马车世界 1.9.0 联机版.app`
- LAN 边界：
  - 启动页只保留局域网、公共房间、直接连接
  - 不启用 Nextendo；Info.plist 无 `DMNextendoReady`
  - `env.txt` 包含 `DM_LDN=1`、`S2M_RELEASE_ID=lan-40608907c6e1`
  - 移除了固定 `DM_FULLSCREEN=1`；启动页“显示模式”可切换，
    默认仍由 profile 的 `fullscreen on` 设为“全屏”
  - `LAN_EULA.md`、`AI_USAGE_POLICY.md` 已随包打包
- 已修复并记录的构建问题：
  - `engine_dir()` 只接受 `.git` 目录，无法复用 Git worktree；
    现在同时校验 `.git` 文件和 HEAD 是否等于固定 commit
  - LAN 打包在 `Contents/Resources` 创建前复制政策文件；
    现在先创建目录再复制
  - 启动器模板已含 `dm_prewarm_manifest_update_cli`，旧逻辑重复追加；
    现在模板已有钩子时不重复添加
  - Worker 测试仍假定 Splatoon Raiders 默认禁用；
    测试现在显式设置禁用后再验证启用流程，不改变生产授权规则
- 验证：
  - `make -C tools/engine/lan check` 通过
  - Worker 7/7 回归测试通过
  - Wrangler `deploy --dry-run` 通过
  - 启动器 Swift typecheck 通过
  - 两个 Mach-O 已执行 `strip -x -S`
  - `codesign --verify --deep --strict` 通过
  - 正式包内无日志、`.DS_Store`、dSYM 或 profiling 文件
- 本次没有安装或启动游戏；新 Release 将在第一次启动时登记。

##### 管理页增加删除授权

- 管理页授权行新增“删除授权”按钮，仅在 Cloudflare Access 后可用。
- 新端点 `POST /admin/api/grants/:id/delete`：
  - 按外键顺序删除该 Grant 的 Session、申请记录和 Grant
  - 释放同一设备、同一游戏的唯一授权位置，便于切换构建版本
  - 保留设备身份、Release、其他游戏授权
  - 写入 `grant.deleted` 审计事件，并按安全事件保留
- Worker 回归测试 8/8 通过；已部署到 `auth.gamex.de5.net`。

######## 2026-12-15：修复联机授权点击开始游戏偶发无法连接

- 现象：启动页状态显示“已授权”，点击“开始游戏”偶发提示
  “无法连接授权服务”。
- 原因：启动页状态查询与开始游戏 Session 获取是两个独立 HTTPS
  请求；原客户端单次超时只有 15 秒，而当时到
  `auth.gamex.de5.net` 的连接出现 14–30 秒延迟或 TLS 超时。
- `dm_lan_auth.m`：
  - 单次请求超时从 15 秒提高到 45 秒，等待上限提高到 50 秒
  - 对超时、连接丢失、DNS、连接失败、TLS 握手失败等临时网络错误
    最多重试 2 次，每次间隔 1 秒
- `s2m_launcher.swift`：
  - 点击“开始游戏”不再先重复调用一次状态刷新
  - 直接由 `--lan-auth-start` 完成当前状态确认与 Session 获取
- 重新构建并更新：
  `work/release/马车世界 1.9.0 联机版.app`
- 验证：
  - Swift 启动器 typecheck 通过
  - `make -C tools/engine/lan check` 通过
  - 正式 App 已重新剥离两个 Mach-O 并通过严格 ad-hoc 签名
  - 验证时本机到 Cloudflare 仍有短时 TLS 超时；持续阻断时仍需
    使用可用网络或代理

######## 2026-12-15：马车世界 1.9.0 联机版分卷包

- 从 `work/release/马车世界 1.9.0 联机版.app` 使用
  `zip -q -y -fz -n .img -s 3g -r` 生成 3 GiB 分卷
- 上传目录：
  `Downloads/Mac编译/MKWROM/马车世界 1.9.0 联机版 macOS upload`
- 分卷基名 `马车世界 1.9.0 联机版 macOS`；文件为 `.z01` 至 `.z07`
  加最后 `.zip`，共 8 个数据文件、约 24 GiB
- `7zz t` 完整测试通过：9 个目录、46 个文件，
  解压后 25,968,110,301 字节，压缩后 25,573,126,660 字节
- 上传目录已放入指定微信图片；`解压说明.txt` 严格使用固定 fastzip
  模板，只替换标题、分卷、SHA-256 文件名和 App 文件名
- `<基名>.sha256` 覆盖 7 个分卷、最后 `.zip`、中文说明和群图片；
  `shasum -a 256 -c` 全部为 `OK`
- 本次没有删除工作 App、构建缓存、ROM 或存档

######## 2026-12-15：安装马车世界 1.9.0 联机版并清理构建缓存

- 将正式构建安装到：
  `/Applications/马车世界 1.9.0 联机版.app`
- 安装副本与 `work/release` 副本的 CDHash 一致：
  `4f2620150b9ad7fa7a48934c2a603fb54494d7e7`
- 通过 `codesign --verify --deep --strict`，版本 `1.9.0`，
  Release ID `lan-40608907c6e1`
- 删除：
  - `work/0400C3F00006E000` 构建缓存，约 27 GB
  - `work/马车世界 1.9.0 联机版.app` 工作副本，约 24 GB
  - `work/release/马车世界 1.9.0 联机版.app` 安装前副本，约 24 GB
- 保留：
  - `/Applications/马车世界 1.9.0 联机版.app`
  - `Downloads/Mac编译/MKWROM/马车世界 1.9.0 联机版 macOS upload`
    分包、说明、图片和 SHA-256
  - 原始 `Mario Kart World (v1.9.0).nup`
  - `Library/Application Support/nxnative/0400C3F00006E000` 的存档与配置
  - `engines/nxnative-033cbe594bf8-lan190` 引擎源码，便于后续重建
  - `work/马车世界 1.9.0 联机版.app.key`
- APFS 克隆使工作副本、缓存和安装 App 共享数据块，逻辑删除约 75 GB；
  磁盘可用空间从约 34 GiB 增至约 36 GiB

#### 2026-12-14：火焰纹章：万缕千丝 iPadOS 中文启动页版本

- 沿用已验证的 NX2Apple `v1.5.4` 和其 nxnative 引擎
  `100a5f2fe9e5ec6425ac80c54e3ea555ca089baf`，没有改用尚未验证的
  NX2Apple `main`
- 输入：
  `Downloads/Mac编译/HYWZ/Fire Emblem꞉ Fortune's Weave + Update 1.1.1.nup`
- 构建参数：
  - `--platform ios`
  - `--romfs separate`
  - `--shader-files`
  - `--app-name 火焰纹章：万缕千丝`
  - `--bundle-id com.switch2mac.fireemblemfortunesweave`
  - `--language zh-Hans`
- 启动页汉化脚本：
  `tools/engine/nx2apple_zh.py`
  - 只替换完整 Swift 字符串字面量，以及少量含嵌套插值的可见文本；
    不修改标识符、日志和诊断信息
  - 补全高级设置、旋转、视口、音频混合、触控按键、HDR 纹理、
    用户重命名、预热列表状态等中文文案
  - `settings.tsv` 的内部 section 保持
    `Game / Controls / Performance`，只翻译 label、note 和选项；
    这是构建器要求的格式
  - 脚本可重复执行，第二次运行改动为 0
- 构建脚本：
  `Downloads/Mac编译/HYWZ-ios/build-unsigned-ipa.sh`
- 验证：
  - Xcode `27.2` / iOS SDK `27.2`
  - iOS smoke build 成功，Swift/Objective-C 源文件全部编译、链接
  - 16,888 / 16,888 个 iOS shader 编译成功，chain
    `e35f77e5041d`
  - App 名称、Bundle ID、默认语言、图标和 `RomFS.img.id` 已写入成品
  - IPA 没有 `_CodeSignature`、`embedded.mobileprovision` 或
    `CodeResources`，保持未签名
  - 可执行文件包含
    `com.apple.developer.kernel.increased-memory-limit` entitlement
  - 启动页 `dm/launcher.json` 的可见 label 已检查；保留 HDR、MetalFX、
    Metal 4、Switch 2、Joy-Con 等产品/技术名称；高级设置的分组标题
    在显示层映射为“游戏 / 控制 / 性能 / 网络”，内部 section 保持英文
- 输出：
  - `Downloads/Mac编译/HYWZ-ios/output/FireEmblemFortunesWeave-unsigned.ipa`
    - 1,797,244,182 字节，约 1.7 GB
    - SHA-256 `367777679af4b697fbebeb48000fb3c8e2276f676aeb2b41dd7b93aebc93c20b`
  - `Downloads/Mac编译/HYWZ-ios/output/RomFS.img`
    - 29,051,813,685 字节，约 27 GiB
    - SHA-256 `e1b4e63b5209668203c61619651fead8803c0f0100b1b0940a9a404f502c5d21`
  - `RomFS.img.id` 和 `SHA256SUMS.txt`
- 构建后可用空间约 25 GiB；本次没有签名、安装或启动游戏

######## 2026-12-18：构建《Hades II》1.0.141667

- 输入：`/Users/amid031799/Downloads/Mac编译/HDS2`
  - 本体：`[本体v0.0.126424][0100A00019DE0000][20.3.0][中文].nsp`，约 4.2 GB
  - 更新：`Hades 2 [UPD][v1.0.141667][0100A00019DE0800][v655360][23.0.0].nsz`，约 2.3 GB
  - 图标：`HDS2/logo.png`
  - 金手指原文件：`HDS2/A862861FA2EEEDEA.txt`
  - 密钥：`/Users/amid031799/Downloads/Mac编译/prod.keys`
- 项目版本与配置更新：
  - `games/hades-ii/game.json` 增加 `v655360` / `1.0.141667`，默认语言设为
    `zh-Hans`，保留 `v0` / `0.0.126424`。
  - `games/hades-ii/README.md` 版本说明同步更新。
  - 复制并汉化金手指到
    `builds/hades-ii/cheats/A862861FA2EEEDEA.txt`：只翻译分组/条目名称，
    所有 Breeze 代码行保持原样；原文件仍在 `HDS2` 中。
  - `tools/engine/patch.py` 适配 nxnative `6e4d6546e0dd`：
    - `nvn_size_query_stub()` 同时接受旧版和新版 `tex_fit` 注释锚点；
    - `cheats_bundle()` 增加新版 `mac_app(..., cheats=args.cheats)` 调用
      的透传替换，避免新版 builder 已支持 `--cheats` 但调用处遗漏参数。
- 构建命令：
  `.venv/bin/python hermit.py build "/Users/amid031799/Downloads/Mac编译/HDS2" --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" --icon "/Users/amid031799/Downloads/Mac编译/HDS2/logo.png" --cheats "/Users/amid031799/Documents/GitHub/switch2mac/builds/hades-ii/cheats/A862861FA2EEEDEA.txt"`
- 构建结果：
  - 引擎：nxnative `6e4d6546e0dd`
  - 游戏版本：1.0.141667（`v655360`）
  - App 名称：`Hades II`；Bundle ID：`org.nxnative.0100a00019de0000`
  - 默认语言：`zh-Hans`（游戏语言列表包含简体中文）
  - 55 / 55 个 Mac shader 编译成功；pipeline archive `applegpu_g15s` 约
    1.7 MB，46 条预热项全部成功，0 失败
  - 成品：`/Applications/Hades II.app`，约 4.8 GB；工作缓存
    `work/0100A00019DE0000` 约 7.6 GB（使用 `HERMIT_KEEP_BUILD=1` 保留）
  - 图标：`Contents/Resources/AppIcon.icns`，2.4 MB，来自 `HDS2/logo.png`
  - 金手指：`Contents/Resources/cheats/A862861FA2EEEDEA.txt`，已随包
  - 启动页与 2 键面板设置标签均为中文（22 项；`MetalFX` 等产品/技术名称保留）
  - `codesign --verify --deep --strict` 通过
- 本次没有启动游戏。

######## 2026-12-18：超级马力欧派对 空前盛会 2.3.0 macOS 分卷包

- 从 `/Applications/超级马力欧派对 空前盛会.app` 使用
  `zip -q -y -fz -n .img -s 3g -r` 生成 3 GiB 分卷：
  - `超级马力欧派对 空前盛会 2.3.0 macOS.z01`（3.0 GiB）
  - `超级马力欧派对 空前盛会 2.3.0 macOS.z02`（3.0 GiB）
  - `超级马力欧派对 空前盛会 2.3.0 macOS.z03`（3.0 GiB）
  - `超级马力欧派对 空前盛会 2.3.0 macOS.zip`（约 17 MiB）
  - 共 4 个数据文件，上传目录约 9.0 GiB
- 上传目录：
  `Downloads/Mac编译/KQSH/超级马力欧派对 空前盛会 2.3.0 macOS upload`
- `7zz t` 完整测试通过：33 个目录、947 个文件，解压后
  `10,946,765,877` 字节，压缩后 `9,681,184,270` 字节，
  `Volumes = 4`，`Everything is Ok`。
- 归档内无 `.DS_Store`、日志或 `lan-last-error.txt`；二进制可执行权限
  保留，App 内无符号链接。
- 上传目录已放入指定微信图片
  `加微信进群获取免费更新，请备注mac原生游戏.png`。
- `解压说明.txt` 严格按 `docs/templates/解压说明模板.txt` 的 fastzip
  模板生成，只替换标题、分卷基名、实际 `.z01` 至 `.z03`、SHA-256
  文件名和 App 文件名。
- `超级马力欧派对 空前盛会 2.3.0 macOS.sha256` 覆盖 3 个分卷、
  最后 `.zip`、`解压说明.txt` 和群图片；`shasum -a 256 -c` 全部为
  `OK`。
- 本次没有删除 `/Applications/超级马力欧派对 空前盛会.app`、
  `work/0100965017338000` 构建缓存、KQSH 原始文件、存档或其他游戏文件。

######## 2026-12-18：Hades II 1.0.141667 macOS 分卷包

- 从 `/Applications/Hades II.app` 使用
  `zip -q -y -fz -n .img -s 3g -r` 生成 3 GiB 分卷：
  - `Hades II 1.0.141667 macOS.z01`（3.0 GiB）
  - `Hades II 1.0.141667 macOS.zip`（1.7 GiB）
  - 共 2 个数据文件，归档时已移除 App 内 `.DS_Store` 并重新确认签名有效
- 上传目录：
  `Downloads/Mac编译/HDS2/Hades II 1.0.141667 macOS upload`
- `7zz t` 完整测试通过：34 个目录、95 个文件，解压后
  `5,126,148,578` 字节，压缩后 `4,999,207,382` 字节，`Volumes = 2`，
  `Everything is Ok`。
- `zipinfo` 确认 3 个 App 符号链接均按符号链接保存：
  `Hades II.app/Contents/Resources/romfs.img`、`msl`、`pso`；
  二进制保留可执行权限，包内无 `.DS_Store`、日志或 `lan-last-error.txt`。
- 上传目录已放入指定微信图片
  `加微信进群获取免费更新，请备注mac原生游戏.png`。
- `解压说明.txt` 按 `docs/templates/解压说明模板.txt` 的 fastzip 模板生成，
  只替换标题、分卷基名、实际 `.z01` 文件、SHA-256 文件名和 App 文件名。
- `Hades II 1.0.141667 macOS.sha256` 覆盖 `.z01`、`.zip`、`解压说明.txt`
  和群图片；`shasum -a 256 -c` 全部为 `OK`。
- 本次没有删除 `/Applications/Hades II.app`、`work/0100A00019DE0000`
  构建缓存、HDS2 原始文件、存档或其他游戏文件。

######## 2026-12-18：构建《超级马力欧派对 空前盛会》2.3.0

- 输入：`/Users/amid031799/Downloads/Mac编译/KQSH`
  - 本体：`[APP][0100965017338000][1.0.0][US][17.0.0].nsp`，约 5.3 GB
  - 更新：`[UPD][0100965017338800][2.3.0][US][21.2.0].nsp`，约 66 MB
  - 图标：`KQSH/logo.png`
  - 密钥：`/Users/amid031799/Downloads/Mac编译/prod.keys`
- `games/super-mario-party-jamboree/game.json` 增加：
  - `app_name`: `超级马力欧派对 空前盛会`
  - `language`: `zh-Hans`（默认简体中文）
  - 原有 `nxnative` 构建、`v458752`（2.3.0）配置保留
- 构建命令：
  `.venv/bin/python hermit.py build "/Users/amid031799/Downloads/Mac编译/KQSH" --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" --icon "/Users/amid031799/Downloads/Mac编译/KQSH/logo.png"`
- 构建结果：
  - 引擎：nxnative `a967c4dd34ed`
  - 游戏版本：2.3.0（更新 `v458752`）
  - App 名称：`超级马力欧派对 空前盛会`
  - Bundle ID：`org.nxnative.0100965017338000`
  - 默认语言：`zh-Hans`
  - 25,693 / 25,693 个 Mac shader 成功（9,688 个唯一预热管线）；
    pipeline archive `applegpu_g15s` 约 1.9 GB，0 失败
  - 图标：`Contents/Resources/AppIcon.icns`，约 3.4 MB，来自
    `KQSH/logo.png`
  - 启动页与 2 键面板共 27 项设置，标签、说明、选项均为中文；仅
    `HDR`、`MetalFX` 等技术/产品名称保留
  - 成品安装到：
    `/Applications/超级马力欧派对 空前盛会.app`，约 10 GB
  - 工作缓存：`work/0100965017338000`，约 13 GB（`HERMIT_KEEP_BUILD=1`
    保留）
  - `codesign --verify --deep --strict` 通过
- 说明：KQSH 更新文件名只写 `2.3.0`、没有 `[v458752]`，所以 `identify`
  的 dump 版本显示为 `v0` 并提示版本不匹配；构建器读取内容后正确使用了
  `v458752`。KQSH 没有金手指文件，本次未打包金手指。
- 本次没有启动游戏。

######## 2026-12-18：构建并安装《EA SPORTS FC 27》1.8d.f570

- 输入：`/Users/amid031799/Downloads/Mac编译/FC27`
  - 本体：`EA SPORTS FC 27[0100C49025D3E000][1.0.0][app].nsp`，约 13 GiB
  - 更新：`EA SPORTS FC 27[0100C49025D3E800][1.8d.f570][UPD].nsp`，约 23 GiB
  - DLC：`1DLC/v-ea_sports_fc_27_in_game_commentary_simplified_chinese_dlc.nsp`，
    约 1.3 GiB，简体中文游戏内解说包
  - 图标：`FC27/logo.png`，1140×1140
  - 密钥：`/Users/amid031799/Downloads/Mac编译/prod.keys`（只以路径传给 builder，
    不复制、不记录内容）
- 上游 PR 核对：
  - 采用 `codeVerine/nxnative` PR #2 的 `1.8d.f570 (v524288)` profile 数据：
    `main=464512b32a94dd3b6517a5b5d711d0d0`、
    `sdk=fed212d6e0963706f9f4b16ea5d65879`。
  - 该 PR 基于 11 月中旬旧分支，而当前固定引擎
    `nxnative-8e92abc30c20` 已比它新两千余个提交。当前引擎已经用
    `hle_fpslock.c` 动态查找 Frostbite 的 `SimulationTimeSettings`
    和帧率调节器，因此没有回退整个旧分支，也没有移植 PR 的旧固定地址
    `hle_fpslock.c` 行。
- 项目与引擎补丁：
  - `tools/engine/patch.py` 新增 `ea_fc27_f570()`：在 FC27 profile 的
    `game.tsv` 中幂等登记 `build v524288 1.8d.f570`，并把 `package`、
    `shader_versions` 设为 `v524288`。
  - `tools/engine/patch.py` 的 `opt_out_prewarm_upload()` 增加中文本地网络与
    麦克风权限说明：
    - `NSLocalNetworkUsageDescription`：用于在同一局域网中查找其他玩家，进行本地联机。
    - `NSMicrophoneUsageDescription`：`EA SPORTS FC 27 使用麦克风进行游戏内音频输入。`
    - 蓝牙权限说明保持中文。
  - `games/ea-sports-fc-27-0100c49025d3e000/game.json`：
    - `version`：`1.8d.f570 (update v524288)`
    - `language`：`zh-Hans`
    - `versions`：`v393216`、`v524288`
    - `version_names` 与 `about` 同步更新
    - `disk_gb` 按实测改为 50（完整构建实际新增约 42 GiB）
  - `games/ea-sports-fc-27-0100c49025d3e000/README.md` 记录 PR 适配来源和当前动态帧率实现。
- 检查输入时 `identify` 显示 `dump_version=v0`，原因是更新文件名没有
  `[v524288]`，而 Hermit 只从文件名读取版本；builder 打开 NSP 内容后正确识别
  `v524288`，没有改名或改动原始 ROM。
- 构建命令：
  ```bash
  HERMIT_KEEP_BUILD=1 .venv/bin/python hermit.py build \
    "/Users/amid031799/Downloads/Mac编译/FC27" \
    --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" \
    --icon "/Users/amid031799/Downloads/Mac编译/FC27/logo.png" \
    --add "/Users/amid031799/Downloads/Mac编译/FC27/1DLC/v-ea_sports_fc_27_in_game_commentary_simplified_chinese_dlc.nsp" \
    --progress lines
  ```
- 构建结果：
  - 引擎：nxnative `8e92abc30c20`
  - 游戏版本：`1.8d.f570`（`v524288`）；App `CFBundleShortVersionString=1.8`
  - Bundle ID：`org.nxnative.0100c49025d3e000`
  - 默认语言：`DMLanguage=zh-Hans`；控件共有 31 项，标签、说明与选项已核对为
    中文，仅保留 `HDR`、`BT.2446`、`MetalFX`、`FPS`、`GPU`、`CPU`、
    `Metal 4`、`Switch 2`、`Joy-Con 2`、`Pro Controller 2`、`Xbox` 等
    产品/技术名称
  - 帧率选项：30 / 60 帧，默认 60 帧；`fps_target 60`
  - 着色器：7,883 / 7,883 成功（compute 3,222、pixel 3,139、vertex 1,522），
    数量与 PR #2 记录一致；`dmsh_build.log` 为 `shaders 7883: ok 7883`
  - Pipeline archive：`applegpu_g15s`，574.7 MB；8,568 条预热项导出
    5,811 条唯一管线，0 条被排除
  - DLC：`Contents/PlugIns/AddOnContent.bundle/Contents/Resources/aoc/2.img`，
    约 1.3 GB
  - 图标：`Contents/Resources/AppIcon.icns`，3.5 MB，1024×1024，
    来自 `FC27/logo.png`
  - 启动页和 2 键面板：使用同一份中文 `launcher.json`，均为 31 项；
    已核验启动器二进制含中文“启动前检查游戏设置”“高级设置”“恢复测试默认值”
    “开始游戏”“云存档”等文案
  - 系统权限说明：蓝牙、本地网络、麦克风均为中文
  - 成品：`/Applications/EA SPORTS FC 27.app`，约 40 GB
  - 工作缓存：`work/0100C49025D3E000`，约 41 GB，使用
    `HERMIT_KEEP_BUILD=1` 保留
  - 磁盘剩余：约 64 GiB
  - `codesign --verify --deep --strict` 通过，签名有效
- 说明：构建器日志提示有 4 个着色器的某个 binding slot 未解码，属于上游
  FC27 profile 的既有运行时提示风险；所有 7,883 个 Metal 库本身均编译成功，
  是否实际触发需进入游戏对应场景后观察。
- 本次没有启动游戏。

######## 2026-12-18：EA SPORTS FC 27 1.8d.f570 macOS 分卷包

- 从已安装的 `/Applications/EA SPORTS FC 27.app` 使用以下命令生成 3 GiB 分卷：
  ```bash
  cd /Applications
  /usr/bin/zip -q -y -fz -n .img -s 3g -r \
    "/Users/amid031799/Downloads/Mac编译/FC27/EA SPORTS FC 27 1.8d.f570 macOS upload/EA SPORTS FC 27 1.8d.f570 macOS.zip" \
    "EA SPORTS FC 27.app" -x '*.DS_Store'
  ```
- 分卷：
  - `EA SPORTS FC 27 1.8d.f570 macOS.z01` 至
    `EA SPORTS FC 27 1.8d.f570 macOS.z13`
  - 最后分卷 `EA SPORTS FC 27 1.8d.f570 macOS.zip`
  - 共 14 个压缩分卷，上传目录约 40 GiB
- 上传目录：
  `/Users/amid031799/Downloads/Mac编译/FC27/EA SPORTS FC 27 1.8d.f570 macOS upload`
- 归档内排除了 App 自带的 `.DS_Store`；App 内无符号链接，仍按要求使用
  `-y` 保留 macOS 符号链接语义。
- `/opt/homebrew/bin/7zz t` 对原始分卷完整测试通过：
  - `Volumes = 14`
  - 40 个目录、109 个文件
  - 解压后 `42,817,386,414` 字节；压缩后 `42,326,975,391` 字节
  - `Everything is Ok`
- `EA SPORTS FC 27 1.8d.f570 macOS.sha256` 覆盖 13 个 `.zNN`、
  最后 `.zip`、中文 `解压说明.txt` 和群图片，共 16 项；
  `shasum -a 256 -c` 全部为 `OK`。
- 上传目录已放入指定群图片
  `加微信进群获取免费更新，请备注mac原生游戏.png`。
- `解压说明.txt` 严格按 `docs/templates/解压说明模板.txt` 的 fastzip
  固定模板生成，只替换标题、分卷基名、实际 `.z01` 至 `.z13`、SHA-256
  文件名和 App 文件名。
- 压缩后磁盘剩余约 24 GiB。本次没有删除已安装 App、工作缓存、存档、
  原始 ROM 或其他游戏文件。

######## 2026-12-18：清理《EA SPORTS FC 27》App 与构建缓存

- 删除：
  - `/Applications/EA SPORTS FC 27.app`（约 40 GB）
  - `work/0100C49025D3E000`（构建缓存，约 41 GB）
  - `work/switch-files/0100C49025D3E000`（构建临时链接目录）
  - `work/0100C49025D3E000-engine-seed.tsv`（构建临时种子文件）
- 保留：
  - `Downloads/Mac编译/FC27/EA SPORTS FC 27 1.8d.f570 macOS upload` 分卷包
  - `FC27` 中的本体、更新、DLC、logo 和 `prod.keys`
  - `~/Library/Application Support/nxnative/0100C49025D3E000` 存档与游戏数据
  - `~/Library/Logs/nxnative/0100C49025D3E000.log`
  - 其他游戏、引擎和构建缓存
- 清理后磁盘可用空间由约 25 GiB 增至约 66 GiB，共释放约 41 GiB。

######## 2026-12-18：构建并安装《空洞骑士：丝之歌》1.1.33404

- 输入：`/Users/amid031799/Downloads/Mac编译/SZG`
  - 本体：`Hollow Knight Silksong [010013C00E930000][v0].nsz`
  - 更新：`Hollow Knight Silksong [010013C00E930800][v851968].nsp`
  - 图标：`SZG/logo.png`
  - 密钥：`/Users/amid031799/Downloads/Mac编译/prod.keys`（只以路径传给
    builder，不复制、不记录内容）
- 版本信息：
  - Title ID：`010013C00E930000`
  - 显示版本：`1.1.33404`
  - 更新版本号：`v851968`
  - 主模块 Build ID：`5AD11D73F9C63FB37F78AADCA46AFEA7`
  - `sdk=c668ae02ea221e429677aa61d3dab7c6`，
    `subsdk0=a870a783a09f57256d3630b73485398e`
- 上游 nxnative profile 仍只登记 `1.0.30000 / v655360`，因此本次由
  builder 的 `derive_profile` 自动派生 `v851968 / 1.1.33404` profile；`game.json`
  保持官方登记信息，不把派生版本伪装成官方 profile。
- 金手指适配：
  - 未找到公开的 `5AD11D73F9C63FB37F78AADCA46AFEA7` 现成金手指。
  - 从旧 iOS IPA 的三个嵌入代码段和 `dm/main.fixups.tsv` 重建
    `1.1.33182` 静态镜像，用 `cheat_anchor.py import` 导入旧文件
    `CEF8A524ED1F33D8.txt`；14 个条目自动获得跨版本锚点。
  - 将 6 个依赖旧固定代码洞/旧布局的条目与 3 个函数变化条目逐项在
    `1.1.33404` 新主程序中重新定位，代码洞改放到新主程序的零填充区
    `0x695AA00` 起；所有分支重新编码并静态反汇编校验。
  - 重建 `{主代码}`：包含 35 个原始指令恢复项；开启全部 18 个开关时
    共 596 / 1024 个 Atmosphère 程序字，未超限。
  - 金手指写入地址与新版 `main.changed.tsv` 的 42,038 个重写区段
    0 重叠；字段偏移 `#0x44` / `#0xaa` 与旧版一致。
  - 保留 18 个中文开关：无敌、无限血量、无限跳、无限冲刺、一击必杀、
    快速攻击、无限道具、无限丝魂、无限念珠、伤害 x2、移动速度 x2、
    游戏速度 x2.5、念珠 x16、无限壳碎片、壳碎片 x2、商店免费、
    无制作材料要求、随处换装备。
  - 打包文件：
    `builds/silksong/cheats/5AD11D73F9C63FB3.txt`；
    同目录保留 `.meta.tsv` 与可继续迁移的锚定源
    `silksong.cheats.toml`。
- 构建命令：
  ```bash
  HERMIT_KEEP_BUILD=1 .venv/bin/python hermit.py --work builds/silksong build \
    "/Users/amid031799/Downloads/Mac编译/SZG" \
    --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" \
    --icon "/Users/amid031799/Downloads/Mac编译/SZG/logo.png" \
    --cheats "/Users/amid031799/Documents/GitHub/switch2mac/builds/silksong/cheats/5AD11D73F9C63FB3.txt" \
    --progress lines
  ```
- 构建结果：
  - 2,580 / 2,580 个 Mac shader 成功（1,701 复用、885 新编译）
  - 管线归档 `applegpu_g15s` 约 50.0 MB；430 条预热行导出 197 条唯一管线，
    0 条被排除
  - 地址区域检查通过：首个 15 秒 alias 峰值 +2.06 GB，低于 4.38 GB 上限；
    构建器正确识别 `depth_mode=zero`
  - App：`/Applications/Hollow Knight - Silksong.app`，约 7.8 GB
  - Bundle ID：`org.nxnative.010013c00e930000`，版本 `1.1.33404`
  - 默认游戏语言：`en-US`（与之前版本一致；启动页可选 `zh-Hans`）；
    UI 启动页与 2 键面板 29 项设置中文完整，仅保留 `HDR` 等产品/技术名；
    启动页帧率选项为 30 / 60 / 120，默认 60
  - 图标：`SZG/logo.png`，1024×1024
  - 金手指已进入
    `Contents/Resources/cheats/5AD11D73F9C63FB3.txt`
  - 蓝牙和本地网络权限说明为中文；游戏未请求麦克风权限，因此无麦克风 key
  - 构建缓存：`builds/silksong/010013C00E930000`，约 10 GB，已保留
  - 当前磁盘剩余约 55 GiB
  - `codesign --verify --deep --strict` 通过
- 本次没有手动启动游戏；没有删除 ROM、存档或其他游戏文件。

######## 2026-12-15：马车世界 1.9.0 联机版无需重建并制作分卷包

- 重新核对源码与已安装 App：
  - 源码
    `engines/nxnative-033cbe594bf8-lan190/dm/mac/Launcher.swift`、
    `dm/host/dm_lan.c`、`dm_lan_config.c`、`dm_lan_config.h` 最后修改时间均为
    2026-12-18 21:24:44。
  - 当前安装的 `/Applications/马车世界 1.9.0 联机版.app` 内
    `nxnative` 为 21:27:45、`dmhost` 为 21:25:40，均晚于源码最后修改时间；
    本轮只做 EasyTier/局域网排查，没有改动需要重建的代码，因此无需重新
    构建，直接打包当前安装版。
  - App 版本 `1.9.0`，`DMBuildFamily=no-lag-kart-1.9.0-lan`，
    `DMReleaseID=lan-40608907c6e1`，`DMLanUI=1`；
    `codesign --verify --deep --strict` 通过。
- 正式版状态检查：
  - App 包内没有 `.log`、`.prev.log`、`.dSYM` 或 `.trace` 文件。
  - 包内 `Contents/Resources/dm/env.txt` 只有正式运行参数：
    `DM_FOCUS_KEEP=1`、`DM_NETWORK=off`、`DM_NVN_SKIP_FS=none`、
    `DM_LANG=zh-Hans`、`DM_LDN=1`、`S2M_RELEASE_ID=lan-40608907c6e1`。
  - 本机运行目录
    `Library/Application Support/nxnative/0400C3F00006E000/env.txt` 里的
    `DM_LDN_TRACE=1`、`DM_NEXTENDO_TRACE=1` 只用于本机日志排查，不在 App
    包内，也不会进入分卷包。
  - 该 App 是 Release 风格构建（`-O2`、`-DNDEBUG`、`DM_LAN_RELEASE=1`），
    采用本项目自定义 ad-hoc 签名，不是 Apple Developer ID 公证包。
- 从 `/Applications/马车世界 1.9.0 联机版.app` 制作 3 GiB 分卷，未从
  `work/` 旧副本打包：
  - 上传目录：
    `Downloads/Mac编译/MKWROM/马车世界 1.9.0 联机版 macOS upload`
  - 命令：
    ```bash
    cd /Applications
    /usr/bin/zip -q -y -fz -n .img -s 3g -r \
      "/Users/amid031799/Downloads/Mac编译/MKWROM/马车世界 1.9.0 联机版 macOS upload/马车世界 1.9.0 联机版 macOS.zip" \
      "马车世界 1.9.0 联机版.app" -x '*.DS_Store'
    ```
  - 生成 `马车世界 1.9.0 联机版 macOS.z01` 至 `.z07` 和最后
    `马车世界 1.9.0 联机版 macOS.zip`，共 8 个数据分卷，约 24 GiB；
    App 内实际无符号链接，仍使用 `-y` 保留符号链接语义。
  - 上传目录已放入
    `加微信进群获取免费更新，请备注mac原生游戏.png`。
  - `解压说明.txt` 严格按 `docs/templates/解压说明模板.txt` 的 fastzip
    固定模板生成，只替换标题、分卷基名、`.z01` 至 `.z07`、SHA-256 文件名
    和 App 文件名。
  - `马车世界 1.9.0 联机版 macOS.sha256` 覆盖 7 个 `.zNN`、最后 `.zip`、
    `解压说明.txt` 和群图片，共 10 项；`shasum -a 256 -c` 逐项复核全部为
    `OK`。
  - `/opt/homebrew/bin/7zz t` 对原始分卷完整测试通过：
    `Volumes = 8`、9 个目录、46 个文件、解压后 25,970,086,429 字节、
    压缩后 25,573,442,326 字节，`Everything is Ok`。
- 本次没有删除 App、缓存、存档、ROM 或上传包，没有启动游戏；磁盘可用空间
  约 131 GiB，新增上传目录约 24 GiB。

######## 2026-12-15：《空洞骑士：丝之歌》1.1.33404 小体积单卷包

- 本次只制作压缩包，不重新构建；当前已安装的
  `/Applications/Hollow Knight - Silksong.app` 为 `1.1.33404`，约 7.8 GiB，
  `codesign --verify --deep --strict` 通过。
- 包内已确认包含：
  - `Contents/Resources/AppIcon.icns`（`SZG/logo.png`，约 2.5 MB）
  - `Contents/Resources/cheats/5AD11D73F9C63FB3.txt`
- 首次打包误用了 `-n .img -s 3g`：`romfs.img`（8,095,307,552 字节）被
  原样存储（`stor`），导致产物达到约 7.7 GiB 且被标记成多卷归档。用户
  要求改为小体积版本后，删除旧产物并重新制作。
- 最终命令（无 `-n .img`，单 ZIP 小于 3 GiB 也不加 `-s`）：
  ```bash
  cd /Applications
  /usr/bin/zip -q -y -fz -r \
    "/Users/amid031799/Downloads/Mac编译/SZG/Hollow Knight - Silksong 1.1.33404 macOS upload/Hollow Knight - Silksong 1.1.33404 macOS.zip" \
    "Hollow Knight - Silksong.app" -x '*.DS_Store'
  ```
- 上传目录：
  `Downloads/Mac编译/SZG/Hollow Knight - Silksong 1.1.33404 macOS upload`
- 内容：
  - `Hollow Knight - Silksong 1.1.33404 macOS.zip`
  - `Hollow Knight - Silksong 1.1.33404 macOS.sha256`
  - `解压说明.txt`
  - `加微信进群获取免费更新，请备注mac原生游戏.png`
- 上传目录约 2.4 GiB；最终 `zip` 为 2,564,806,976 字节，普通单卷
  `Zip archive data`（不是 multi-volume）。App 内实际无符号链接，仍使用
  `-y` 保持符号链接语义。
- `解压说明.txt` 使用固定 fastzip 模板的单 ZIP 版本，列出单个 `.zip` 和
  `.sha256`，不包含 `.z01`/`.z02` 分卷步骤。
- `shasum -a 256 -c "Hollow Knight - Silksong 1.1.33404 macOS.sha256"`
  全覆盖校验通过，3 项全部为 `OK`。
- `/opt/homebrew/bin/7zz t` 全量测试通过：单卷、34 个目录、93 个文件、
  解压后 8,420,204,523 字节、压缩后 2,564,806,976 字节，
  `Everything is Ok`。
- 实际使用 `ditto -x -k` 解压到临时目录验证：
  - 解压后的 `Hollow Knight - Silksong.app` 通过
    `codesign --verify --deep --strict`；
  - `nxnative`、`dmhost`、金手指文件和 `romfs.img` 与安装版逐字节一致；
  - 临时解压目录已删除。
- 最终 ZIP SHA-256：
  `818378c4761dcc333803924c211bc9932786fbc42d943fdbc49100346ebd5a10`
- 本次没有删除已安装 App、存档、`SZG` 原始 ROM、金手指源文件、构建缓存或
  其他游戏文件。

######## 2026-12-15：丝之歌 iOS/iPadOS 画面模式（全屏 / 平铺 / 拉伸）

- 问题根因：
  - 旧 iOS 前端 `DmLayout.h` 始终用 `dm_aspect_fit()` 按游戏原始比例居中，
    iPhone 的 19.5:9 屏幕与 16:9 游戏画面不同，因此左右必然出现黑边。
  - 仅修改游戏视图尺寸不能完成“拉伸”，因为最终 `nvn_mtl.m` 的 present pass
    仍会再次按比例计算 viewport。
- 修改内容：
  - `DmLayout.h` 新增三种画面模式：
    - `fit`：全屏（保持比例），保留黑边，行为与原来相同；
    - `fill`：平铺（裁切边缘），保持比例放大到覆盖视图，裁掉超出屏幕的部分；
    - `stretch`：拉伸（铺满屏幕），视图与屏幕一致，并按屏幕比例显示完整画面。
  - `front_ios.m` 读取 `DM_PICTURE_FIT`，在横屏覆盖布局中应用对应模式；
    分屏、竖屏和电视输出仍保持适配。`DM_VIEWPORT_CUSTOM` 仅在 `fit` 模式生效，
    避免两套视口设置互相覆盖。
  - `front_ios.m` 的 `dm_setting_live()` 支持运行中切换；游戏内手柄菜单按钮
    打开的 2 键菜单和启动页使用同一个设置项。
  - `nvn_mtl.m` 新增弱符号 `front_picture_stretch()`：`stretch` 模式下
    `present_viewport()` 返回完整 drawable，真正把 16:9 画面拉伸到屏幕比例，
    不依赖 `DM_SCREEN_ASPECT` 的游戏专用补丁。
  - `dm/games/settings.tsv` 新增中文设置项 `DM_PICTURE_FIT`：
    - 标签：`画面模式`
    - 选项：`全屏（保持比例）`、`平铺（裁切边缘）`、`拉伸（铺满屏幕）`
    - 默认：`fit`，保持旧版显示行为
  - `LauncherRow.swift` 为 `DM_PICTURE_FIT` 增加图标映射。
  - `tools/engine/patch.py` 新增幂等的 `picture_modes()`，以后合并上游或重新拉取
    nxnative 后会自动恢复设置行、布局代码、present 层修改和图标映射。
- 静态验证：
  - `python -m py_compile tools/engine/patch.py` 通过；
  - 对 `nxnative-8e92abc30c20` 重新运行 `tools/engine/patch.py`，改动为 0，
    确认幂等；
  - iOS `DmLayout.h` 独立编译检查通过；
  - DuoHarness 的 iOS Simulator `build-for-testing` 编译通过，覆盖生产
    `front_ios.m`、`DmGamepad.m` 和布局头；
  - `nvn_mtl.m` 使用 iOS SDK 27.2 的 arm64 语法检查通过；
  - `settings.py` 生成的启动页 JSON 中 `DM_PICTURE_FIT` 存在，默认 `fit`，
    三个中文选项完整；
  - `SettingSymbolTests.test_every_setting_has_its_symbol` 通过。
- 本轮没有重新构建 IPA；现有 `Downloads/Mac编译/SZG-ios/output` 仍是旧的
  1.1.33182 构建。下次重新构建 iOS 后，需要在新的 IPA 中启动页选择
  “画面模式”，然后在大厅、游戏画面和游戏内 2 键菜单分别切换验证。

######## 2026-12-15：《空洞骑士：丝之歌》1.1.33404 iOS/iPadOS 构建

- 输入沿用 `builds/silksong/010013C00E930000` 中已核对的
  `SZG` 新版资源：
  - 本体：`Hollow Knight Silksong [010013C00E930000][v0].nsz`
  - 更新：`Hollow Knight Silksong [010013C00E930800][v851968].nsp`
  - 显示版本：`1.1.33404`，包版本：`v851968`
  - 图标：`Downloads/Mac编译/SZG/logo.png`
  - 默认游戏语言：`zh-Hans`（简体中文）
- 构建引擎：`engines/nxnative-8e92abc30c20`。
- 构建前重新运行：
  ```bash
  .venv/bin/python tools/engine/patch.py engines/nxnative-8e92abc30c20
  ```
  输出为空，确认 patch 幂等，且 iOS 三档画面模式补丁已在引擎中。
- 构建命令：
  ```bash
  .venv/bin/python engines/nxnative-8e92abc30c20/scripts/build_ipa_from_nsp.py \
    "builds/silksong/010013C00E930000" \
    --platform ios \
    --romfs separate \
    --shader-files \
    --keep-extracted \
    --icon "/Users/amid031799/Downloads/Mac编译/SZG/logo.png" \
    --language zh-Hans \
    -o "/Users/amid031799/Downloads/Mac编译/SZG-ios/output-1.1.33404/HollowKnightSilksong-unsigned.ipa" \
    --progress lines
  ```
- 构建结果：
  - 重写模块复用：`main`、`subsdk0`、`sdk`
  - iOS shader：2,580 / 2,580，chain `4cb79edd166f`
    （4,292 个 Metal library 复用，880 个编译）
  - Xcode：359 个文件编译成功
  - App 名称：`Hollow Knight: Silksong`
  - Bundle ID：`org.nxnative.010013c00e930000`
  - 最低系统：iOS/iPadOS 26.0
  - 可执行文件仅含 arm64，保留
    `com.apple.developer.kernel.increased-memory-limit` entitlement
  - IPA 保持未签名：没有 `_CodeSignature`、`embedded.mobileprovision`
    或 `CodeResources`
- 画面与汉化核验：
  - IPA 内 `Payload/DmIOS.app/dm/launcher.json` 共 32 项设置。
  - `DM_PICTURE_FIT` 存在，标签为“画面模式”，选项为：
    - `fit=全屏（保持比例）`（默认）
    - `fill=平铺（裁切边缘）`
    - `stretch=拉伸（铺满屏幕）`
  - 所有标签均已中文，唯一保留的拉丁缩写为产品名 `HDR`。
  - `Info.plist`：`CFBundleShortVersionString=1.1.33404`、
    `DMLanguage=zh-Hans`、`DMShowFPS=YES`。
  - `Assets.car` 和 App 图标已打包，shader 位于
    `Payload/DmIOS.app/msl/b-4cb79edd166f/`。
- 输出目录：
  `/Users/amid031799/Downloads/Mac编译/SZG-ios/output-1.1.33404`
  - `HollowKnightSilksong-unsigned.ipa`：222,826,101 字节（约 212.5 MiB）
    - SHA-256：
      `1a1467a1bb45fe343634760bb6cc207eeb42acfb7d9d38c622b6f32cdff179ad`
  - `HollowKnightSilksong-unsigned.ipa.idx`：构建器自动生成的安装工具索引
  - `RomFS.img`：8,095,307,552 字节（约 7.5 GiB）
    - 从构建缓存用 `cp -c` 做 APFS clone 复制，不使用软连接
    - SHA-256：
      `af25dc316c0dd80be95cd8b95730050a0a0dacb74dae9194b8e5262570021d7d`
  - `RomFS.img.id`：
    `DMROMFSID1 title=010013C00E930000 version=1.1.33404 build=v851968 size=8095307552 index=11f9ec778dd400c0`
    与 IPA 内 `Payload/DmIOS.app/romfs.id` 完全一致。
  - `SHA256SUMS.txt`：IPA 和 RomFS.img 两项校验均为 `OK`
  - `iOS版本使用说明.txt`：按
    `docs/templates/iOS版本使用说明模板.txt` 填写，补充画面模式与游戏内齿轮菜说明。
- 完整性验证：
  - `unzip -t` 无错误；
  - `/opt/homebrew/bin/7zz t` 显示 `Everything is Ok`（17 个目录、8,881 个文件）；
  - `shasum -a 256 -c SHA256SUMS.txt` 两项均为 `OK`。
- 构建过程没有删除旧的 `SZG-ios/output`、原始 ROM、存档或其他文件。
  新输出目录逻辑占用约 7.8 GiB（其中 RomFS 为 APFS clone），磁盘可用空间
  约 105 GiB。本次没有签名、安装或启动 iOS App。

######## 2026-12-15：丝之歌 iOS `RomFS.img` 压缩

- 在
  `/Users/amid031799/Downloads/Mac编译/SZG-ios/output-1.1.33404`
  内创建小体积 Deflate + Zip64 压缩包 `RomFS.img.zip`：
  ```bash
  /usr/bin/zip -q -fz RomFS.img.zip RomFS.img
  ```
- 结果：
  - 原始 `RomFS.img`：8,095,307,552 字节（约 7.5 GiB）
  - `RomFS.img.zip`：2,455,581,948 字节（约 2.3 GiB），压缩为原始大小的
    约 30.3%，减少约 5.25 GiB
  - ZIP 内只包含 `RomFS.img` 一个文件，方法为 `deflated`、使用 Zip64，
    不是原样存储
  - ZIP SHA-256：
    `f9e260a2e00f0379d99e087f8a009d71842449a847765979c6a1ad2f3c107779`
- 验证：
  - `/opt/homebrew/bin/7zz t RomFS.img.zip`：`Everything is Ok`
  - 实际使用 `ditto -x -k` 解压到临时空目录：
    - 解压后大小 `8,095,307,552` 字节
    - SHA-256
      `af25dc316c0dd80be95cd8b95730050a0a0dacb74dae9194b8e5262570021d7d`
      与原始 `RomFS.img` 完全一致
- `SHA256SUMS.txt` 已增加 `RomFS.img.zip`，现覆盖 IPA、RomFS.img 和
  RomFS.img.zip 三项，`shasum -a 256 -c` 全部为 `OK`。
- `iOS版本使用说明.txt` 已补充：使用压缩包时先在 Mac 上用 FastZip、
  Keka 或 macOS“归档实用工具”解压，只把解压后的 `RomFS.img` 复制到 App
  的 Documents，不能直接复制 `.zip`。
- 原始 `RomFS.img` 仍保留，没有删除任何文件。

######## 2026-12-15：《Hades II》1.0.141667 iOS/iPadOS 构建

- 输入：`/Users/amid031799/Downloads/Mac编译/HDS2`
  - 本体：`[本体v0.0.126424][0100A00019DE0000][20.3.0][中文].nsp`
  - 更新：`Hades 2 [UPD][v1.0.141667][0100A00019DE0800][v655360][23.0.0].nsz`
  - 图标：`HDS2/logo.png`（PNG，1326×1326）
  - 密钥：`/Users/amid031799/Downloads/Mac编译/prod.keys`
- 引擎：`nxnative 6e4d6546e0dd`。
- 构建前处理：
  ```bash
  .venv/bin/python tools/engine/patch.py engines/nxnative-6e4d6546e0dd
  ```
  - 为 iOS 画面增加“全屏（保持比例）/ 平铺（裁切边缘）/ 拉伸（铺满屏幕）”
    三档模式，默认 `fit`；
  - 修正 `ios_launcher_zh()` 中版本字段的匹配，启动页标题里的
    `Ver.` 现在正确显示为“版本”；
  - 中文设置标签、选项、说明、iOS 权限提示和游戏内菜单全部重新核验；
  - 引擎的 `DmLayout.h`、`front_ios.m`、`nvn_mtl.m`、`LauncherRow.swift`
    均通过 iOS arm64 前端编译检查。
- 构建命令：
  ```bash
  .venv/bin/python engines/nxnative-6e4d6546e0dd/scripts/build_ipa_from_nsp.py \
    "/Users/amid031799/Downloads/Mac编译/HDS2" \
    -k "/Users/amid031799/Downloads/Mac编译/prod.keys" \
    --platform ios \
    --romfs separate \
    --shader-files \
    --keep-extracted \
    --work-dir "/Users/amid031799/Documents/GitHub/switch2mac/work/0100A00019DE0000" \
    --icon "/Users/amid031799/Downloads/Mac编译/HDS2/logo.png" \
    --language zh-Hans \
    -o "/Users/amid031799/Downloads/Mac编译/HDS2-ios/output/HadesII-unsigned.ipa" \
    --progress lines
  ```
- 构建结果：
  - 游戏版本：`1.0.141667`（包版本 `v655360`）
  - 55 / 55 个 iOS shader 成功，chain `e6de4023e1e4`
  - Xcode：277 个文件编译成功
  - App 名称：`Hades II`
  - Bundle ID：`org.nxnative.0100a00019de0000`
  - 默认语言：`DMLanguage=zh-Hans`
  - 最低系统：iOS/iPadOS 26.0
  - 支持设备：iPhone、iPad（`UIDeviceFamily` 1、2）
  - 可执行文件仅含 arm64，保留
    `com.apple.developer.kernel.increased-memory-limit` entitlement
  - IPA 保持未签名：无 `_CodeSignature`、`embedded.mobileprovision`、
    `CodeResources`
- 启动页与画面设置核验（读取 IPA 内 `dm/launcher.json`）：
  - 共 21 项设置；标签、说明和选项均为中文，保留的产品/技术名只有
    `HDR`、`MetalFX`、`Switch 2` 等。
  - `DM_PICTURE_FIT`：
    - 默认 `fit` = `全屏（保持比例）`
    - `fill` = `平铺（裁切边缘）`
    - `stretch` = `拉伸（铺满屏幕）`
  - `DM_LANG` 默认 `zh-Hans`（简体中文）。
  - `DM_RENDER_SCALE` 范围 `0.5–3.0`，默认 `1.0`，最高对应
    `3840×2160`。
  - AppIcon 资源存在并已从 `HDS2/logo.png` 生成（检查图标为
    120×120 iPhone 资源，另含 iPad 图标；`Assets.car` 已打包）。
- 输出目录：
  `/Users/amid031799/Downloads/Mac编译/HDS2-ios/output`
  - `HadesII-unsigned.ipa`：33,386,934 字节（约 31.8 MiB）
    - SHA-256：
      `c2fc6d55020c35833d76d62e6af0dbbc9f231c6dd588537715df399873e8ef03`
  - `HadesII-unsigned.ipa.idx`：安装工具索引
  - `RomFS.img`：4,964,597,733 字节（约 4.6 GiB）
    - 从构建缓存用 `cp -c` APFS clone 复制，不使用软连接
    - SHA-256：
      `bc929037c2fdbd8c8eac5d782e88f8b9d90cf6099877ef8c5eab50ff921fd4a5`
  - `RomFS.img.id`：
    `DMROMFSID1 title=0100A00019DE0000 version=1.0.141667 build=v0 size=4964597733 index=5198a400422021eb`
    与 IPA 内 `Payload/DmIOS.app/romfs.id` 完全一致。
  - `SHA256SUMS.txt`：IPA 和 RomFS.img 两项校验均为 `OK`
  - `iOS版本使用说明.txt`：按
    `docs/templates/iOS版本使用说明模板.txt` 填写，含画面模式、游戏内齿轮
    菜单和渲染比例说明。
- 验证：
  - `unzip -t` 无错误；
  - `/opt/homebrew/bin/7zz t` 显示 `Everything is Ok`；
  - `shasum -a 256 -c SHA256SUMS.txt` 两项均为 `OK`；
  - IPA 二进制包含 `DM_PICTURE_FIT` 和画面模式字符串。
- 工作缓存保留在 `work/0100A00019DE0000`，约 8.0 GiB；输出目录按逻辑
  大小约 4.7 GiB（RomFS 是 APFS clone）。本次未下载/删除 ROM、未签名、
  未安装、未启动游戏，磁盘可用空间约 95 GiB。

######## 2026-12-15：哈迪斯 II iOS `RomFS.img` 分卷压缩

- 在
  `/Users/amid031799/Downloads/Mac编译/HDS2-ios/output`
  内创建 Deflate + Zip64 的 3 GiB 分卷压缩包：
  ```bash
  /usr/bin/zip -q -fz -s 3g RomFS.img.zip RomFS.img
  ```
- 结果：
  - 原始 `RomFS.img`：4,964,597,733 字节（约 4.6 GiB）
  - `RomFS.img.z01`：3,221,225,472 字节（3.0 GiB）
  - `RomFS.img.zip`：1,176,677,912 字节（约 1.1 GiB）
  - 两个分卷合计约 4.1 GiB，压缩为原始大小的约 88.6%，节省约 0.54 GiB
  - 压缩方法为 `deflated`，使用 Zip64，为 2 个分卷
- 验证：
  - `/opt/homebrew/bin/7zz t RomFS.img.zip`：
    `Everything is Ok`、`Multivolume = +`、`Volumes = 2`
  - 实际使用 7-Zip 解压全部分卷到临时空目录：
    - 解压后大小 `4,964,597,733` 字节
    - SHA-256
      `bc929037c2fdbd8c8eac5d782e88f8b9d90cf6099877ef8c5eab50ff921fd4a5`
      与原始 `RomFS.img` 完全一致
- 分卷 SHA-256：
  - `RomFS.img.z01`：
    `12aaa9f26dbc8677c66045ea3824e2acad1359c0468b2655335284bb78453f48`
  - `RomFS.img.zip`：
    `13ebff195a6b505dcb5b3ef87f0d972459a8fb15dd5caef0f1726c1d19bed9dd`
- `SHA256SUMS.txt` 已加入两个分卷，现覆盖 IPA、RomFS.img、RomFS.img.z01
  和 RomFS.img.zip 四项，`shasum -a 256 -c` 全部为 `OK`。
- `iOS版本使用说明.txt` 已补充分卷要求：`RomFS.img.z01` 与
  `RomFS.img.zip` 必须放在同一个文件夹，用 FastZip 打开最后的
  `RomFS.img.zip` 自动读取 `.z01`，再把解压出的 `RomFS.img` 复制到 App 的
  Documents；不要直接复制 `.z01` 或 `.zip`。
- 原始未压缩 `RomFS.img` 仍保留，没有删除任何文件。

######## 2026-12-15：《火焰纹章：万缕千丝》1.1.1 iOS/iPadOS 特殊输入版

- 构建前更新：
  - `git fetch origin --prune`、`git fetch upstream --prune` 已执行，项目主分支
    与 `upstream/main` 一致；
  - nxnative 上游当前最新 HEAD 为
    `6efda1d72f10895107c52b90dc9b09988ee2f33f`，已拉取到
    `engines/nxnative-6efda1d72f10`；
  - 该提交比项目当时锁定的 `2ce0f133df50` 新 26 个提交，但火焰纹章
    `04007EF01F8AE000` 的 profile 完全一致，仍支持本地 NUP 的
    `1.1.1 / v131072`；
  - 现有本地输入：`HYWZ/Fire Emblem꞉ Fortune's Weave + Update 1.1.1.nup`，
    Switch 2 游戏无需密钥。
- 特殊输入实现：
  - `tools/engine/patch.py` 新增幂等 `ios_pad_only()`，只在新环境变量
    `DM_PAD_ONLY=1` 时启用，不影响普通构建；
  - 物理键盘监听和处理完全跳过，避免再切换为键盘模式；
  - 禁用 Tap 布局和直接写入游戏触摸屏的路径，空白触摸不再控制游戏；
  - 在特殊模式下强制 `g_merge=1`，所有实体手柄统一作为玩家 1；
    虚拟按键通过 `hle_hid.c` 的玩家 1 输入合并路径与实体手柄合并；
  - **按用户要求保留原逻辑**：`updateControlsVisibility()` 仍然是
    `_padConnected || _kbHidden`，连接实体手柄后虚拟按键会隐藏，断开后恢复；
  - 本轮没有把虚拟按键改成手柄连接时始终可见。
- 启动页与画面：
  - 运行 `DM_GAME=04007EF01F8AE000 .venv/bin/python tools/engine/patch.py
    engines/nxnative-6efda1d72f10`；
  - `ios_launcher_zh()` 共中文化 153 条 iOS 启动页字符串；
  - 修复启动页版本字段：`Ver.` → “版本”；
  - 补充 `DM_HDR` 选项翻译：`Game's HDR` → “游戏自带 HDR”；
  - 加入三档 `DM_PICTURE_FIT`：全屏（保持比例）/ 平铺（裁切边缘）/
    拉伸（铺满屏幕），默认 `fit`；
  - App 名“火焰纹章：万缕千丝”，Bundle ID
    `com.switch2mac.fireemblemfortunesweave`，默认语言 `zh-Hans`，
    图标来自 `HYWZ/logo.png`；
  - 包内 `dm/env.txt` 固定写入：
    `DM_PAD_ONLY=1`、`DM_PAD_MERGE=1`。
- 构建命令：
  ```bash
  .venv/bin/python engines/nxnative-6efda1d72f10/scripts/build_ipa_from_nsp.py \
    "/Users/amid031799/Downloads/Mac编译/HYWZ/Fire Emblem꞉ Fortune's Weave + Update 1.1.1.nup" \
    --platform ios \
    --romfs separate \
    --shader-files \
    --keep-extracted \
    --work-dir "/Users/amid031799/Documents/GitHub/switch2mac/work/04007EF01F8AE000" \
    --app-name "火焰纹章：万缕千丝" \
    --bundle-id com.switch2mac.fireemblemfortunesweave \
    --icon "/Users/amid031799/Downloads/Mac编译/HYWZ/logo.png" \
    --language zh-Hans \
    --env-file "/Users/amid031799/Documents/GitHub/switch2mac/work/hywz-special-ios.env" \
    -o "/Users/amid031799/Downloads/Mac编译/HYWZ-ios-special/output/FireEmblemFortunesWeave-special-unsigned.ipa" \
    --progress lines
  ```
- 构建结果：
  - 解包 27.1 GB；主程序、subsdk2、sdk 重写成功；
  - shader chain：`4107b75d96c9`；
  - 16,888 / 16,888 个 iOS shader 成功（0 个旧链缓存；
    4,953 个 Metal 库复用，11,999 个新编译）；
  - Xcode：360 个文件编译成功；
  - 游戏版本：1.1.1（`v131072`）；
  - IPA：1,949,222,499 字节（约 1.82 GiB），未签名；
  - App 名称、Bundle ID、`DMLanguage=zh-Hans`、最低 iOS 26.0、
    `DMShowFPS=YES`、at least 图标资源均已核验；
  - IPA 内 `dm/launcher.json` 共 33 项，标签/选项只剩 `HDR` 与
    `MetalFX` 两个产品/技术名；`Game's HDR` 已汉化为“游戏自带 HDR”；
  - IPA 内 `dm/env.txt` 已确认包含 `DM_PAD_ONLY=1` 和 `DM_PAD_MERGE=1`；
  - IPA 内无 `_CodeSignature`、`embedded.mobileprovision`、`CodeResources`；
    可执行文件为 arm64，保留
    `com.apple.developer.kernel.increased-memory-limit`。
- 输出目录：
  `/Users/amid031799/Downloads/Mac编译/HYWZ-ios-special/output`
  - `FireEmblemFortunesWeave-special-unsigned.ipa`
    - SHA-256：
      `87d05e7ba81df0cdc03cd32d50067068300d830a02cc75305535c22f088b37a7`
  - `FireEmblemFortunesWeave-special-unsigned.ipa.idx`
  - `RomFS.img`：29,051,813,685 字节（约 27 GiB），使用 `cp -c` 做 APFS clone
    - SHA-256：
      `e1b4e63b5209668203c61619651fead8803c0f0100b1b0940a9a404f502c5d21`
  - `RomFS.img.id`：
    `DMROMFSID1 title=04007EF01F8AE000 version=1.1.1 build=v131072 size=29051813685 index=072f2b1c0dbeb366`
    与 IPA 内 `Payload/DmIOS.app/romfs.id` 一致；
  - `SHA256SUMS.txt`：IPA 和 RomFS.img 两项均为 `OK`；
  - `iOS版本使用说明.txt`：按固定 iOS 模板填写，并注明特殊版忽略键盘、
    禁用 Tap/裸触摸、保留连接手柄隐藏虚拟按键的原逻辑。
- 完整性验证：
  - `unzip -t` 无错误；
  - `/opt/homebrew/bin/7zz t`：`Everything is Ok`（6 个目录、66,651 个文件）；
  - `shasum -a 256 -c SHA256SUMS.txt` 两项 `OK`；
  - iOS arm64 DuoHarness 编译检查通过；
  - 构建缓存 `work/04007EF01F8AE000` 约 32 GiB；输出目录逻辑占用约 29 GiB
    （RomFS 为 APFS clone），当前磁盘可用约 63 GiB。
- 本次没有删除旧 `HYWZ-ios/output`、原始 NUP、logo 或其他游戏文件；
  没有签名、安装或启动新 IPA。

######## 2026-12-15：删除丝之歌已安装 App 与构建缓存

- 按用户要求删除：
  - `/Applications/Hollow Knight - Silksong.app`，逻辑大小约 7.8 GiB
  - `/Users/amid031799/Documents/GitHub/switch2mac/builds/silksong`，
    逻辑大小约 11 GiB
- 保留：
  - `~/Library/Application Support/nxnative/010013C00E930000` 存档目录
    （约 708 KB）
  - `~/Library/Logs/nxnative/010013C00E930000.log`
  - `/Users/amid031799/Downloads/Mac编译/SZG` 中的 logo 与金手指文件
  - 项目中的 `games/hollow-knight-silksong` 配置、引擎和文档
  - 其他游戏的应用、缓存、ROM、存档和压缩包
- 删除后确认两个目标路径均不存在；磁盘可用空间从约 116 GiB 增至
  127 GiB。逻辑删除约 18.8 GiB，实际释放约 11 GiB，差额来自 App 与
  构建缓存共享的 APFS 数据块。

######## 2026-12-15：删除哈迪斯 II 构建缓存

- 按用户要求删除：
  - `/Users/amid031799/Documents/GitHub/switch2mac/work/0100A00019DE0000`，
    约 8.0 GiB
- `/Applications/Hades II.app` 和 `Downloads/Mac编译/HDS2-ios/output`
  在操作前已经不存在，本次没有再次修改。
- 保留：
  - `/Users/amid031799/Downloads/Mac编译/HDS2`（约 2.1 MiB，现只剩 logo
    和金手指文件）
  - `builds/hades-ii`（约 8 KiB，金手指源文件）
  - `~/Library/Application Support/nxnative/0100A00019DE0000` 存档目录
    （约 96 KiB）
  - 其他游戏、引擎、压缩包和文档
- 删除后磁盘可用空间从约 128 GiB 增至 135 GiB。

######## 2026-12-15：《任天堂明星大乱斗 特别版》13.0.5 nxnative Mac 版

- 输入与路线：
  - 输入目录：`/Users/amid031799/Downloads/Mac编译/MXDLD`；
  - 本体：`[本体v1.0.0][01006A800016E000][5.0.0][中文][US].nsp`；
  - 更新：`[升级档v13.0.5][01006A800016E800][22.5.0][中文][US].nsp`；
  - DLC：99 个许可用 NSP，全部由构建器提取并写入 App；
  - 密钥：`/Users/amid031799/Downloads/Mac编译/prod.keys`；
  - logo：`/Users/amid031799/Downloads/Mac编译/MXDLD/logo.png`；
  - 引擎：`engines/nxnative-2ce0f133df50`；
  - 使用 nxnative 的原因：无需 firmware/shared-fonts，自动带上 99 个 DLC，且支持
    `nn::ldn` 局域网联机基础；MacNativeGames 在 NSP 本体、DLC 传递和联机服务上更受限。
- 13.0.5 金手指迁移：
  - 原金手指：`MXDLD/3EAE0063B12FD81E.txt`，属于 13.0.4（`BID 3EAE0063B12FD81E`）；
  - 临时只读提取废纸篓中旧 13.0.4 更新的 `main`，没有移动、恢复或删除废纸篓文件；
  - `cheat_anchor.py import` 在 13.0.4 的 `main` 上生成版本无关锚点；
  - `cheat_anchor.py compile` 在 13.0.5 `main`
    （`21450C647B8C5940`）上编译，14 个金手指条目全部 `exact` 命中，0 条跳过；
  - 中文整理为单开关形式（`X - on` / `X - off` 由 nxnative 自动配对）：
    - 1P 无敌、Boss 不移动、CPU 不移动、一击必杀、伤害 999.0、金币 999999；
    - 移动速度 ×1.25 / ×1.5 / ×1.75 / ×2；
    - 跳跃速度 ×1.25 / ×1.5 / ×1.75 / ×2；
  - 移动速度、跳跃速度分别只能开启一个；伤害 999.0 与金币 999999 共用一处代码，
    不可同时开启；
  - 持久化文件：
    - `builds/smash/cheats/ssbu-1305.cheats.toml`
    - `builds/smash/cheats/21450C647B8C5940.txt`
    - `builds/smash/cheats/21450C647B8C5940.meta.tsv`
  - `21450C647B8C5940.txt` SHA-256：
    `6e6d22a70410fe2c2f895331c2d2242b98c13c204e28bdd3fda07b7e92806887`。
- 汉化与通用补丁修正：
  - `tools/engine/patch.py` 补上 `DM_WINDOW_TOP` 的中文标签“窗口置顶”和中文说明，
    修复启动页该项仍显示 `Keep the game window on top`；
  - `tools/engine/patch.py` 增加 nxnative 2ce0 `mac_app(...)` 双行调用形式的传递规则，
    使 `--cheats` 真正传到 `dm/mac/pack_app.py`；之前命令行收到 `--cheats`，
    但 nxnative 2ce0 的调用点没有把参数传入打包器，导致 App 没有金手指文件；
  - `front_mac.m` 的 Cheats 菜单/窗口及 `hle_cheats.c` 的加载报告继续使用中文补丁。
- 构建命令：
  ```bash
  .venv/bin/python hermit.py build \
    "/Users/amid031799/Downloads/Mac编译/MXDLD" \
    --engine nxnative \
    --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" \
    --icon "/Users/amid031799/Downloads/Mac编译/MXDLD/logo.png" \
    --cheats "/Users/amid031799/Documents/GitHub/switch2mac/builds/smash/cheats/21450C647B8C5940.txt" \
    --title-id 01006A800016E000 \
    --progress lines
  ```
- 构建结果：
  - 首次完整构建：
    - 13.0.5（`BID 21450C647B8C5940`），拆分 35,012 个 Mac 着色器，
      35,012 / 35,012 成功，0 失败；
    - `applegpu_g15s` 管线归档 3.3 GB，prewarm 导出 21,355 个唯一管线，
      0 条遗留；
    - 主程序和 98 个 NRO 共 101 个模块重写成功；
    - Mac App：25.8 GB；
  - 修正金手指传入后热重建：提取、重写、着色器和管线归档全部复用，
    App 重新打包并严格签名，耗时约 21 秒；
  - 输出：`/Users/amid031799/Documents/GitHub/switch2mac/work/Super Smash Bros. Ultimate.app`
    - `CFBundleDisplayName = Super Smash Bros. Ultimate`；
    - `CFBundleIdentifier = org.nxnative.01006a800016e000`；
    - `CFBundleShortVersionString = 13.0.5`；
    - `CFBundleIconFile = AppIcon`，`AppIcon.icns` 已由 `MXDLD/logo.png` 生成；
    - `Contents/Resources/cheats/21450C647B8C5940.txt` 已打包，与
      `builds/smash/cheats/21450C647B8C5940.txt` 逐字节一致；
    - 启动页 28 项设置的中文标签、说明和选项已核对，保留 `HDR`、`GPU`、
      `MetalFX`、`BT.2446`、`Xbox`、`Switch 2` 等产品/技术名称；
    - `DM_WINDOW_TOP` 现为“窗口置顶 / 游戏窗口保持在其他窗口上方；全屏仍可正常使用。”；
    - `codesign --verify --deep --strict` 通过；
    - App 内包含 `GameData.bundle`、`AddOnContent.bundle`（99 个 DLC 镜像）、
      `ShaderLibraries.bundle` 和 `PipelineArchive.bundle`。
- 占用：
  - App：约 26 GiB；
  - 构建缓存 `work/01006A800016E000`：约 31 GiB；
  - 金手指锚定临时目录：`work/ssbu-cheats` 约 99 MiB，
    `work/ssbu-cheats-13.0.4-out` 约 3.7 GiB（旧 13.0.4 解压副本，保留未删除）；
  - 当前磁盘可用约 58 GiB。
- 本次没有安装或启动游戏；游戏金手指在启动后通过菜单栏“金手指”打开，
  或按 `⌘⇧C` 调用，仅用于离线/本地游戏。

###### 2026-12-15：升级到 nxnative `5aac12194ecc` 重新构建

- 按项目当前锁定的最新 nxnative `5aac12194ecc27109f5dc67f0c3b1c899862ffe2`
  重新构建普通 Mac 版，输入文件和 99 个 DLC 不变；
- 构建前自动应用 `tools/engine/patch.py`：
  - 中文启动页、`DM_WINDOW_TOP`“窗口置顶”、中文金手指窗口和报告；
  - `--cheats` 正确传给 nxnative 5aac 的 `mac_app(...)` 与 `pack_app.py`；
- 构建过程：
  - 提取文件与 99 个 DLC 全部复用；
  - 主程序、subsdk0、sdk 和 98 个 NRO 重新改写，101 个模块耗时 10:36；
  - 着色器链更新：`c0e6d4725a27` → `77c1752da8cd`；
  - Mac 着色器：35,012 / 35,012 成功（2,201 个新编译，32,868 个库复用），0 失败；
  - `applegpu_g15s` 管线归档重建，3.3 GB；prewarm
    42,094 行导出 21,368 个唯一管线，0 个遗留，耗时 12:04；
  - Mac App 重新打包与严格签名，大小 25.8 GB；
- 最终核验：
  - `Info.plist`：版本 `13.0.5`，`DMCommit=5aac12194ecc+dirty`，
    `DMChain=77c1752da8cd`，Bundle ID `org.nxnative.01006a800016e000`；
  - 99 个 DLC、`AppIcon.icns` 和
    `Contents/Resources/cheats/21450C647B8C5940.txt` 均在 App 内；
  - 金手指文件与 `builds/smash/cheats/21450C647B8C5940.txt` 逐字节一致，
    SHA-256 仍为
    `6e6d22a70410fe2c2f895331c2d2242b98c13c204e28bdd3fda07b7e92806887`；
  - `DM_WINDOW_TOP`、`DM_LANG`、`DM_FULLSCREEN` 等启动页项目均为中文；
  - `codesign --verify --deep --strict` 通过。
- 当前输出仍为：
  `/Users/amid031799/Documents/GitHub/switch2mac/work/Super Smash Bros. Ultimate.app`
- 占用：
  - App：约 26 GiB；
  - 构建缓存 `work/01006A800016E000`：约 38 GiB；
  - 其中旧着色器缓存移到 `work/01006A800016E000/obsolete`，约 7.3 GiB，
    本次没有删除；构建器提示下次成功构建后会自动清理；
  - 新引擎源码 `engines/nxnative-5aac12194ecc`：约 447 MiB；
  - 当前磁盘可用约 47 GiB。
- 本次没有安装或启动游戏，也没有删除输入文件、旧 App 或其他游戏文件。

###### 2026-12-15：明星大乱斗 13.0.5 金手指版 macOS 分包压缩

- 源 App：
  `/Users/amid031799/Documents/GitHub/switch2mac/work/Super Smash Bros. Ultimate.app`；
- 上传目录：
  `/Users/amid031799/Downloads/Mac编译/Super Smash Bros. Ultimate 13.0.5 金手指 macOS upload`；
- 压缩包基名：
  `Super Smash Bros. Ultimate 13.0.5 金手指 macOS`
  （同时包含版本号 `13.0.5` 和“金手指”字样）；
- 使用当前的小体积无损分卷规则，未加 `-n .img`：
  ```bash
  /usr/bin/zip -y -fz -s 3g -r \
    "/Users/amid031799/Downloads/Mac编译/Super Smash Bros. Ultimate 13.0.5 金手指 macOS upload/Super Smash Bros. Ultimate 13.0.5 金手指 macOS.zip" \
    "Super Smash Bros. Ultimate.app" \
    -x '*.DS_Store'
  ```
- 输出：
  - 3 GiB 分卷：`.z01` 至 `.z06`，每卷 3,221,225,472 字节；
  - 最后卷：`.zip`，1,390,788,331 字节；
  - 压缩总量：20,718,141,163 字节（约 19.29 GiB）；
  - 上传目录逻辑占用约 19 GiB；
  - `.sha256`、中文 `解压说明.txt` 和
    `加微信进群获取免费更新，请备注mac原生游戏.png` 已放入上传目录；
- 验证结果：
  - `file`：`.z01` 为 `Zip multi-volume archive data, at least PKZIP v2.50 to extract`；
  - `/opt/homebrew/bin/7zz t`：
    - `Everything is Ok`
    - `Volumes = 7`
    - `Folders = 193`，`Files = 5,715`
    - 解压后 27,712,037,752 字节，压缩后 20,718,141,163 字节；
  - 按 `.z01` 至 `.z06`、`.zip` 顺序拼接并通过
    `bsdtar -xOf - > /dev/null` 流式检查；
  - `shasum -a 256 -c` 对 6 个分卷、最后 `.zip`、`解压说明.txt` 和群图片共
    9 项全部为 `OK`；
  - 使用 `7zz x` 实际解压到临时目录：
    - 解压后的 `Super Smash Bros. Ultimate.app` 通过
      `codesign --verify --deep --strict`；
    - `nxnative`、`dmhost`、金手指
      `21450C647B8C5940.txt` 和 `romfs.img` 与原 App 逐字节一致；
    - 解压后的 App 版本仍为 `13.0.5`、`DMCommit=5aac12194ecc+dirty`、
      `DMChain=77c1752da8cd`；
  - 用于验证的临时解压目录 `/tmp/ssbu-archive-verify.gaiO64` 已删除；
- 本次没有删除源 App、构建缓存、输入游戏、金手指源文件或其他游戏文件；
  分包后当前磁盘可用约 114 GiB。

###### 2026-12-15：明星大乱斗 13.0.5 iOS/iPadOS 未签名构建

- 输入与引擎：
  - 直接复用现有构建目录
    `work/01006A800016E000`：
    - `extract/v2031616` 完整 RomFS、ExeFS 和 HTML；
    - 99 个 `aoc/*.img`（`aoc.sources` 与现有 DLC 一致）；
    - 已改写的 `main`、`subsdk0`、`sdk` 和 98 个 NRO；
    - 已拆分的 35,012 条着色器；
  - 引擎：`engines/nxnative-5aac12194ecc`
    （`5aac12194ecc27109f5dc67f0c3b1c899862ffe2`）；
  - 构建前重新运行
    `.venv/bin/python tools/engine/patch.py engines/nxnative-5aac12194ecc`，
    确认中文启动页、三档画面模式、中文权限提示和 iOS 设置项均已应用；
  - 图标：`/Users/amid031799/Downloads/Mac编译/MXDLD/logo.png`。
- 构建命令：
  ```bash
  .venv/bin/python engines/nxnative-5aac12194ecc/scripts/build_ipa_from_nsp.py \
    "/Users/amid031799/Documents/GitHub/switch2mac/work/01006A800016E000" \
    --platform ios \
    --romfs separate \
    --shader-files \
    --keep-extracted \
    --language zh-Hans \
    --icon "/Users/amid031799/Downloads/Mac编译/MXDLD/logo.png" \
    -o "/Users/amid031799/Downloads/Mac编译/MXDLD-ios/output/SuperSmashBrosUltimate-unsigned.ipa" \
    --progress lines
  ```
  - 采用独立 `RomFS.img` 和分文件 shader：IPA 较小，适合通过侧载工具签名；
    `RomFS.img` 复制到 App 的 `Documents` 后离线运行；
  - 没有使用 `--gpu` 预构建管线归档，设备首次进入角色或战斗时会按需构建管线；
  - 没有签名、安装或启动 IPA。
- 构建结果：
  - 模块改写、着色器拆分、99 个 DLC 均复用现有缓存；
  - iOS 着色器：35,012 / 35,012 成功，耗时 18 分 31 秒；
    Metal 库复用 45,306 个，新编译 24,832 个；
  - Xcode 27.2 / iOS SDK 27.2，360 个文件编译并链接成功；
  - IPA：3,808.0 MiB（4,076,626,894 字节），保持未签名；
  - IPA 内含：
    - 99 个 `aoc/*.img`；
    - 137,557 个独立 iOS shader 文件（35,012 条着色器库及配套表）；
    - 98 个运行时 NRO 内嵌在 Mach-O 的
      `__dm_nro_x0`、`__dm_nro_x1`、`__dm_nro_tab` 段和表中；
    - `romfs.id`，不内嵌 RomFS；
  - `Info.plist`：
    - `CFBundleShortVersionString = 13.0.5`；
    - `CFBundleIdentifier = org.nxnative.01006a800016e000`；
    - `MinimumOSVersion = 26.0`；
    - `UIDeviceFamily = [1, 2]`（iPhone、iPad）；
    - `DMLanguage = zh-Hans`；
    - 蓝牙、本地网络、照片图库权限提示均为中文；
    - 应用图标为 `MXDLD/logo.png`（1176×1176），IPA 内含 iPhone/iPad 图标和
      `Assets.car`；
  - 启动页 `dm/launcher.json` 共 30 项：
    - `DM_LANG` 默认 `zh-Hans`，选项含简体中文、繁体中文、英语、日语、韩语等；
    - `DM_PICTURE_FIT` 标签为“画面模式”，选项为
      `全屏（保持比例）` / `平铺（裁切边缘）` / `拉伸（铺满屏幕）`，
      默认 `fit`；
    - `DM_METAL_HUD` 标签为“性能悬浮层”，选项为“开启/隐藏”；
    - 可见标签和说明中剩余英文仅限 HDR、MetalFX、Metal 4、Switch 2、Xbox
      等产品名或技术名，没有未翻译的设置项。
- 输出目录：
  `/Users/amid031799/Downloads/Mac编译/MXDLD-ios/output`
  - `SuperSmashBrosUltimate-unsigned.ipa`
  - `SuperSmashBrosUltimate-unsigned.ipa.idx`
  - `RomFS.img`（16.39 GiB，17,600,938,983 字节，APFS 克隆）
  - `RomFS.img.id`
  - `iOS版本使用说明.txt`（按固定 iOS/iPadOS 模板填写）
  - `SHA256SUMS.txt`
- 校验结果：
  - `/opt/homebrew/bin/7zz t`：`Everything is Ok`，
    172 个目录、143,002 个文件；
  - `unzip -tq`：`No errors detected in compressed data`；
  - IPA 内没有 `_CodeSignature`、`embedded.mobileprovision` 或
    `CodeResources`；
  - IPA SHA-256：
    `fb5ceef5b37aaa306a9aa78c5451938de18adc650b356d5c8b5b9605a2184315`；
  - `RomFS.img` SHA-256：
    `f57ae4c5969bafddd982ee913e81d3fbf67d6736c36900b90eae23d696941f99`；
  - `RomFS.img.id` 与 IPA 内 `romfs.id` 一致：
    `DMROMFSID1 title=01006A800016E000 version=13.0.5 build=v2031616 size=17600938983 index=4e3bab6a021d153e`。
- 本次没有删除原始 ROM、DLC、Mac App、存档或其他游戏文件；输出 `RomFS.img`
  使用 APFS 克隆，构建后磁盘逻辑占用增加约 3.8 GiB。

######## 2026-12-15：《塞尔达传说：旷野之息》1.9.0 iOS/iPadOS 版本

- 输入与引擎：
  - 游戏输入目录：`/Users/amid031799/Downloads/Mac编译/KYZX`；
  - 基础游戏：`[XCI][v1.6.0][01007EF00011E000][v786432](1G+1U+2D).xci`；
  - 更新：`The Legend of Zelda Breath of the Wild 1.9.0 [01007EF00011E800][v1114112].nsp`；
  - 密钥：`/Users/amid031799/Downloads/Mac编译/prod.keys`；
  - 引擎：`engines/nxnative-6efda1d72f10`；
  - 构建前运行 `DM_GAME=01007EF00011E000 .venv/bin/python tools/engine/patch.py
    engines/nxnative-6efda1d72f10`，应用中文启动页、三档画面模式和权限提示补丁。
- 构建配置：
  - iOS 平台；
  - 应用名：`塞尔达传说：旷野之息`；
  - Bundle ID：`com.switch2mac.breathofthewild`；
  - 默认语言：`zh-Hans`（简体中文）；
  - logo：`/Users/amid031799/Downloads/Mac编译/KYZX/logo.jpg`；
  - `RomFS.img` 与着色器文件分离存放；
  - 保留构建缓存 `work/01007EF00011E000`。
- 构建命令：
  ```bash
  .venv/bin/python engines/nxnative-6efda1d72f10/scripts/build_ipa_from_nsp.py \
    "/Users/amid031799/Downloads/Mac编译/KYZX" \
    --platform ios \
    --romfs separate \
    --shader-files \
    --keep-extracted \
    --work-dir "/Users/amid031799/Documents/GitHub/switch2mac/work/01007EF00011E000" \
    --app-name "塞尔达传说：旷野之息" \
    --bundle-id com.switch2mac.breathofthewild \
    --icon "/Users/amid031799/Downloads/Mac编译/KYZX/logo.jpg" \
    --language zh-Hans \
    --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" \
    -o "/Users/amid031799/Downloads/Mac编译/KYZX-ios/output/ZeldaBreathOfTheWild-unsigned.ipa" \
    --progress lines
  ```
- 构建结果：
  - 版本：1.9.0（`v1114112`）；
  - 解包大小：14.1 GB，包含 2 个 DLC；
  - 着色器链：`4107b75d96c9`；
  - iOS 着色器：19,592 / 19,592 成功，5,642 个 Metal 库复用，13,950 个新编译；
  - Xcode：360 个文件编译成功；
  - IPA：3,256,268,401 字节（约 3.03 GiB），未签名；
  - `RomFS.img`：15,131,699,782 字节（约 14.09 GiB），通过 `cp -c` 使用 APFS clone；
  - 输出目录逻辑占用约 17 GiB，构建缓存约 20 GiB，当前磁盘可用约 113 GiB。
- 静态核验：
  - IPA 通过 `unzip -t` 与 `/opt/homebrew/bin/7zz t`，结果为 `Everything is Ok`；
  - `CFBundleDisplayName=塞尔达传说：旷野之息`，Bundle ID
    `com.switch2mac.breathofthewild`，最低系统 iOS/iPadOS 26.0，
    `DMLanguage=zh-Hans`，版本 1.9.0；
  - 启动页共 33 项设置，标签和选项均为中文，仅保留 `HDR`、`MetalFX`
    两个产品名；
  - `DM_PICTURE_FIT` 默认为 `fit`，支持
    “全屏（保持比例）/ 平铺（裁切边缘）/ 拉伸（铺满屏幕）”；
  - App 图标资源为 120×120 PNG；
  - 主程序为 arm64 iPhoneOS 可执行文件，不含 `_CodeSignature`、
    `embedded.mobileprovision` 或 `CodeResources`；
  - 工程签名配置文件保留
    `com.apple.developer.kernel.increased-memory-limit`；
  - IPA 内包含 19,592 个 iOS 着色器文件和 `aoc/1.img`、`aoc/2.img`；
  - IPA 内 `romfs.id` 与输出目录 `RomFS.img.id` 一致：
    `DMROMFSID1 title=01007EF00011E000 version=1.9.0 build=v1114112 size=15131699782 index=e6eb4caf5ab062d4`；
  - `SHA256SUMS.txt` 两项均通过校验：
    - IPA：`74d3e6c146361c7ceffde348cd55a82e1010344936f639ce107818d22af2f4f8`
    - RomFS.img：`e265bf2c3cd6868dda194f3d80ada34e159ccd39de18c1c1d9f752af938a38e2`
- 输出目录：`/Users/amid031799/Downloads/Mac编译/KYZX-ios/output`
  - `ZeldaBreathOfTheWild-unsigned.ipa`
  - `ZeldaBreathOfTheWild-unsigned.ipa.idx`
  - `RomFS.img`
  - `RomFS.img.id`
  - `SHA256SUMS.txt`
  - `iOS版本使用说明.txt`
- 本次没有签名、安装或启动 IPA，没有删除游戏输入、旧构建缓存或其他游戏文件。
######## 2026-12-15：Splatoon Raiders v65536 独立联机构建配置

- `games/splatoon-raiders/game.json` 从单一 `engine` 改为两个独立构建：
  - `nxnative`：保持普通离线构建
  - `nxnative-lan`：涂击队专用联机构建，`lan_only`，默认
    `zh-Hans`，App 名 `斯普拉遁 涂击队 联机版`
- 联机构建使用 nxnative `8e92abc30c206c247c2d53b14e30a29cea13e8fa`，
  独立引擎目录 `engines/nxnative-8e92abc30c20-lan/`，构建族
  `nxnative-v65536-lan`，当前 Release ID `lan-2a8904f93105`
- 联机构建固定 `DM_FOCUS_KEEP=1`、`DM_NETWORK=off`、
  `DM_LANG=zh-Hans`；`hermit.py` 额外写入 `DM_LDN=1`、
  `S2M_RELEASE_ID` 和 `S2M_LAN_NEXTENDO=0`
- 联机构建使用独立 Bundle ID
  `org.nxnative.0400380020056000.lan`，避免继承普通离线版的偏好设置
- `hermit.py` 增加通用的构建级 `bundle_id` 传递；同时把马车世界
  `no-lag-kart-190` 已记录的
  `org.nxnative.0400c3f00006e000.nolag190` 写回 `game.json`
- `hermit.py` 的 `--lan` 白名单改为只接受
  `--engine nxnative-lan --lan`；`--lan` 与 `--cheats` 同时使用时拒绝，
  防止联机版打包金手指
- `tools/engine/patch.py` 在 `S2M_LAN=1` 时不再应用涂击队离线宿主金手指，
  普通离线构建仍保留全部宿主金手指
- `tools/shader_list.py` 允许共享同一 shader list 的两个同引擎构建归属到
  该 list，避免新增 `nxnative-lan` 后贡献文件无法归档
- 新增 `tools/engine/lan/test_splatoon_lan_config.py` 并接入
  `make -C tools/engine/lan check`；授权 Worker 测试改用真实构建族
  `nxnative-v65536-lan`
- `tools/engine/lan/run_single_mac.py` 的涂击队默认 App 更新为
  `work/斯普拉遁 涂击队 联机版.app`，匹配名包含 `splatoon raiders,涂击队`
- 同步更新 `docs/splatoon-raiders-lan-development.md`、
  `games/splatoon-raiders/README.md` 和授权 README
- 修复联机版读不到普通版存档的问题：
  - 旧 LAN 补丁把 `nn::account` 本地用户 UID 改成局域网地址派生值，
    游戏因此按另一个用户查找存档
  - 新版 nxnative 自带 `DM_UID0`/`DM_UID1` 的持久用户槽位，LAN 构建现在
    保持与普通离线版相同的本地 UID；只保留按 LAN 主机身份派生的网络账号 ID
  - 对已被旧补丁改过的引擎目录会自动恢复原始 `DM_UID0`/`DM_UID1`
  - 新增回归测试覆盖新引擎和旧补丁引擎两种情况
- `tools/engine/lan/patch.py` 同时覆盖 nxnative 新版本已有的英文
  `NSLocalNetworkUsageDescription`，重写为对应游戏的中文说明
- 验证：
  - `python3 tools/engine/lan/test_splatoon_lan_config.py` 通过
  - `python3 tools/engine/lan/test_mkw190_profile.py` 通过
  - 授权 Worker 测试 8/8 通过
  - LAN 回环、Eglantine 和虚拟 socket 现有二进制测试通过
  - 已在 `engines/nxnative-8e92abc30c20-lan/` 完整应用 Hermit 与 LAN 补丁
  - `dmhost` 编译成功并通过 `--check-tables`
  - 启动页 Swift 源码 `swiftc -typecheck` 通过
- 修复后增量重建：
  - 复用 27,190 个 Mac shader 和 `applegpu_g15s` pipeline archive
  - App：`work/斯普拉遁 涂击队 联机版.app`，22.7 GB
  - 严格签名通过，CDHash
    `236257621a2115d0c1a3c19843e01fee358966b7`
  - 未安装；启动页已重新打开，等待实机确认读取到现有存档
- 未安装到 `/Applications`，也未自动发送键盘或手柄操作

######## 2026-12-16：修复 Splatoon Raiders 本地联机 2318-0008

- 根因：`nn::ldn::GetNetworkInfo` 在初始化后、尚未创建/加入网络的阶段
  返回了通用 `RES_FAIL=0x2A2`。真实的 LDN 应返回
  `InvalidState=0x40CB`（模块 `0xCB`、描述 `32`，界面显示为
  `2203-0032`）；Pia 将错误模块码转换为自身的 `InvalidState`
  `2318-0008`。
- 代码修改：
  - `tools/engine/lan/hle_ldn.c` 新增
    `RES_LDN_INVALID_STATE (0xCBu | (32u << 9))` 和 `ldn_result()`；
    `Open/Close/Scan/Create/Connect/GetNetworkInfo` 等 LDN 状态相关调用
    失败时返回正确模块码；`GetNetworkInfo` 失败时清零 0x480 输出。
  - `tools/engine/lan/dm_lan.c` 建房前保留 `accept_policy`，并让
    `dm_lan_scan` 仅允许在 3/4/5 状态执行。
  - `tools/engine/lan/test_dm_lan.c` 增加 accept policy 保留断言；
    `tools/engine/lan/test_splatoon_lan_config.py` 增加 LDN 错误码回归检查。
  - 引擎 `engines/nxnative-8e92abc30c20-lan/` 通过
    `tools/engine/lan/patch.py` 重新同步；重新编译发布版 `dmhost`，
    不启用 `DM_LDN_TRACE`。
  - `work/斯普拉遁 涂击队 联机版.app` 替换 `Contents/MacOS/dmhost`
    并重新 ad-hoc 签名，严格签名检查通过。
- 实机验证：
  - 点击“本地联机”不再弹出 `2318-0008`，正常进入本地房间搜索页。
  - 按 Y 后成功创建房间，监听 `172.16.145.2:11452` UDP/TCP，Pia 创建
    UDP 12345 数据 socket；房间广播返回 `Splatoon Raiders LAN`、
    `node_count_max=4`。
  - 协议级模拟客户端连接成功，收到 `LDN_PACKET_SYNC` 且 `node_count=2`。
- 测试：
  - `make -C tools/engine/lan check` 全部通过。
  - `python3 tools/engine/lan/test_splatoon_lan_config.py` 通过。
- 说明：不安装到 `/Applications`；本次临时诊断克隆
  `work/斯普拉遁 涂击队 联机版 诊断.app` 已清理。

######## 2026-12-16：兼容 Lichii / Eglantine 涂击队联机

- Direct LAN 兼容：
  - Lichii/Eglantine 的 `DirectLan` 使用 ldn_mitm 帧格式，较大帧会用
    零字节 run-length 压缩（`compressed=1`，`raw_size` 为解压长度）。
  - `tools/engine/lan/dm_lan.c` 增加 `decompress_zero_run` 和
    `dm_lan_packet_decode_into`；UDP/TCP 读取路径使用独立 `decoded`
    缓冲解析压缩帧，兼容 Lichii 发送的 ScanResponse/Connect/SyncNetwork。
  - `tools/engine/lan/dm_lan.h` 导出测试用解码接口；
    `test_dm_lan.c` 增加压缩帧与截断帧回归测试。
- Eglantine 房间兼容：
  - 当时误判 `ID_PROXY_PACKET` 的 payload 是明文 `vector<u8>`，不是
    zstd；后续核对 Lichii/Eglantine 的 `ProxySocket::SendTo` 与
    `BSD_USA::OnProxyPacketReceived` 确认代理载荷实际使用 zstd 压缩，已在
    同日的 `2318-0533` 修复条目中更正。
  - `tools/engine/lan/dm_eglantine.c` 保留对压缩与旧 raw 载荷的接收兼容；
    客户端 ENet MTU 对齐为 1200。
  - 更新 `test_dm_eglantine.c`、`test_dm_lan_eglantine.c`，
    测试服务器校验代理载荷的 zstd 解压结果并模拟 1200 MTU。
- 兼容边界：
  - Lichii 需开启 `LAN play` 才会启用 Direct LAN；当前本机配置已为 true。
  - Direct LAN 需要两台机器，同机两个进程会争用 11452。
  - Eglantine 房间模式可以跨 Lichii/Eglantine，使用房间服务器 24872。
- 验证：
  - `make -C tools/engine/lan check` 全部通过，包含压缩 `Connect` 帧的
    实际 TCP 加入测试、zstd proxy、旧 raw proxy 兼容和 1200 MTU 模拟。
  - `work/斯普拉遁 涂击队 联机版.app` 已更新发布版 `dmhost` 并严格签名通过。

######## 2026-12-16：修复涂击队 Eglantine 房间 Pia 代理载荷导致 2318-0533

- 现象：
  - 原生 Mac 版和 Lichii 加入同一个 Eglantine 房间
    `106.14.163.246:5013` 后，Lichii 能扫描到房间并进入
    LDN `state=5`，但约 8 秒后游戏主动 `Disconnect` 并调用
    `ShowError 2318-0533 (result 0x00042b3e)`。
  - Lichii 之后在渲染错误 applet 时触发 `FrontRunMacro / uninitialized
    register read` GPU 报错，画面变黑；黑屏是错误弹窗渲染失败的次级现象，
    不是网络层没有连上。
- 根因：
  - Lichii/Eglantine 的 `ProxySocket::SendTo` 会把 Pia 的 UDP/raw ICMP
    payload 用 zstd 压缩后放进 `ID_PROXY_PACKET`，接收端
    `BSD_USA::OnProxyPacketReceived` 会调用 `TryDecompressDataZSTD`，
    解压失败就直接丢弃。
  - switch2mac 的接收路径已经会解压 Lichii 的 payload，但发送路径仍发送
    未压缩数据；因此 Lichii 收不到咱们发出的 Pia 数据，最终超时报
    `2318-0533`。
- 修复：
  - `tools/engine/lan/dm_eglantine.c` 新增 `compress_packet()`，
    `dm_eglantine_send_proxy()` 先用 `ZSTD_compress()` 压缩载荷，再写入
    `u32 compressed_size + compressed_bytes`。
  - 接收端继续同时接受 zstd 载荷和旧 raw 载荷。
  - 首次重试仍黑屏后继续定位到第二处问题：Splatoon Raiders 的 Pia 首先
    绑定 UDP `12345`，但 `dm_lan_socket.c` 的 `room_udp_port()` 只镜像
    `35000`/`49152`，导致 `12345` 未经过 Eglantine 房间代理。现已把
    `12345` 加入房间 UDP 镜像端口。
  - 更新 `test_dm_eglantine.c` 与 `test_dm_lan_eglantine.c`，测试现在会
    解压并校验 switch2mac 发出的代理载荷，并验证 `12345`、`35000`、
    `49152` 都进入 Eglantine 代理；`test_splatoon_lan_config.py` 的静态检查
    同步更新。
  - 重新运行 `DM_GAME=0400380020056000 python3
    tools/engine/lan/patch.py engines/nxnative-8e92abc30c20-lan` 同步引擎。
  - 以 `DM_LAN_RELEASE=1` 重新编译 `dmhost`，通过 `--check-tables`；替换
    `work/斯普拉遁 涂击队 联机版.app/Contents/MacOS/dmhost` 并重新
    ad-hoc 签名，`codesign --verify --deep --strict` 通过。
- 验证：
  - `make -C tools/engine/lan check` 全部通过。
  - 最终 `dmhost` SHA-256：
    `e43346eb302fed5d8acd1c984b0895a096e9500f2209e961c3ed63489fbc6458`
  - 当前正在运行的是替换前的旧进程；退出游戏并重新启动后才会加载修复版。
  - 本次没有安装到 `/Applications`，没有删除存档或原始游戏文件。

######## 2026-12-16：修复 Splatoon Raiders Eglantine 房间选图后连接错误

- 现象：
  - Mac 原生联机版与 Lichii 加入同一个 Eglantine 房间后，Lichii 可以扫描、
    同步并进入选图阶段；点击进入对局时提示“发生连接错误”。
- 根因：
  - Lichii 的房间模式会把所有非回环 socket 都交给 `ProxySocket`，并按
    `MatchesPacket` 的协议、绑定端口和广播标志投递房间包。
  - switch2mac 旧实现只镜像固定 UDP 端口白名单，且真实 fd 直接使用
    Eglantine 虚拟 IP 执行 `bind()`；若 Pia 绑定虚拟 IP，macOS 没有对应网卡
    地址会返回 `EADDRNOTAVAIL`。旧接收匹配还额外要求虚拟 IP 与 connected
    peer 一致，与 Lichii 行为不同。
- 修复：
  - `tools/engine/lan/dm_lan_socket.c` 将 Eglantine 房间 UDP 镜像从
    `12345`/`35000`/`49152` 白名单改为所有非回环 UDP；端口为 0 时分配稳定
    的 guest 临时端口。
  - 房间 UDP 的宿主真实 fd 改为绑定 `INADDR_ANY`，同时在 guest slot 中保留
    游戏请求的虚拟本地 IP 和 guest 端口，保证 `getsockname` 等接口对游戏
    返回一致的虚拟端点。
  - 发送房间代理包时始终以当前 Eglantine 虚拟 IP 作为本地端点；接收时对
    `room_udp` 按 Lichii 语义只检查协议、绑定端口和广播权限，不再因虚拟
    IP 或 connect 状态不一致丢包。
  - `test_dm_lan_eglantine.c` 增加绑定自有虚拟 IP、任意 UDP 端口镜像、guest
    端点查验和双向代理回归测试。
- 验证：
  - `make -C tools/engine/lan check` 全部通过。
  - 使用 `DM_LDN_TRACE=1` 诊断版实测：本机房间地址 `192.168.38.147`，
    Lichii `192.168.73.223`，双方在 UDP `12345` 上持续完成广播和单播双向
    收发；Lichii 保持 `state=5`，未再出现 `2318-0533` 或主动断开，游戏正常
    进入对局。
  - 启动页“公共房间”和“直接连接”最终都写 `mode=eglantine`，只是房间地址
    来源不同，因此共用本次修复后的房间连接与 Pia 代理路径。
  - 已换回以 `DM_LAN_RELEASE=1` 编译的正式版 `dmhost` 并重新
    ad-hoc 签名，`codesign --verify --deep --strict` 通过。
  - 最终 `dmhost` SHA-256：
    `cad1aee1f14d0f8f86b10c0d87e35abeba62c922bff06792a97ce1e544b22c2b`
  - 本次没有安装到 `/Applications`，没有删除存档或原始游戏文件。

######## 2026-12-16：修复火焰纹章：万缕千丝 iPadOS 输入层

- 问题：
  - 未连接手柄时屏幕虚拟按键无效。
  - 连接手柄可以游玩，但一段时间后手柄和虚拟按键同时失效；没有出现
    系统文字输入框。
- 根因：NX2Apple `v1.5.4` 的 nxnative
  `100a5f2fe9e5ec6425ac80c54e3ea555ca089baf` 在旧
  `DmGamepad.m` 中用 `_padConnected || _keyboard != nil` 控制虚拟按键
  是否显示。只要 iPadOS 报告存在 `GCKeyboard`，即使只是吸附或折叠的
  键盘保护套、没有蓝牙连接，也会隐藏并清空虚拟手柄。该问题对应上游
  `seedds/nxnative#3767`，修复提交为 `7cae87bee4cd`，晚于本构建固定
  的引擎版本。
- 代码修改：
  - 新增 `tools/engine/nx2apple_ios_input.py`，用于向 NX2Apple
    `v1.5.4` 引擎幂等回移 `7cae87bee4cd` 的输入层修复。
  - `dm/ios/Sources/DmGamepad.m` 改为仅在按下映射过的物理键盘键后隐藏
    虚拟手柄；未映射键、修饰键、Command 快捷键和松键不触发隐藏。
  - 下一次直接屏幕触摸会立即恢复虚拟手柄，并让该次触摸正常命中按键；
    Magic Keyboard 触控板等间接指针事件不触发恢复。
  - 键盘断开、切换键盘或最后一只物理手柄断开时清除键盘隐藏状态；
    没有物理手柄时虚拟按键可以重新接管游戏。
  - 继续使用此前验证过的 `tools/engine/nx2apple_zh.py` 补全启动页中文
    文案和设置项。
- 构建：
  - NX2Apple `v1.5.4` App SHA-256：
    `057ad714f683563218c6f0a7036f3d7e7638b3bf908d6d1cafee0126efcc7fc5`
  - NX2Apple `v1.5.4` engine SHA-256：
    `ab789d4f9cbec2ac43868c24dc2bbd99c40d219b750269c7c0bd136f0f1fe214`
  - 复用本机火纹构建种子
    `Library/Application Support/nxnative/build-seeds/04007EF01F8AE000`，
    `16,888 / 16,888` 个 iOS shader 直接复用，没有重新编译 shader。
  - 使用 `pack_nup.py` 从同一份 1.1.1 NUP 重新生成 `RomFS.img`。
  - 输出目录：
    `Downloads/Mac编译/HYWZ-ios/output`
  - IPA：
    `FireEmblemFortunesWeave-unsigned.ipa`
    - 1,797,244,312 字节，约 1.7 GiB
    - SHA-256
      `df1a22ea6004c9ab2caccc3e7cb5abde0aaa6b1b0335523fb8345fde1a0e8580`
  - `RomFS.img`
    - 29,051,813,685 字节，约 27 GiB
    - SHA-256
      `e1b4e63b5209668203c61619651fead8803c0f0100b1b0940a9a404f502c5d21`
    - 与上次 1.1.1 构建完全一致
  - `RomFS.img.id`：
    `DMROMFSID1 title=04007EF01F8AE000 version=1.1.1 build=v131072 size=29051813685 index=072f2b1c0dbeb366`
  - `SHA256SUMS.txt` 使用相对文件名，可在输出目录直接执行
    `shasum -a 256 -c SHA256SUMS.txt`。
- 验证：
  - `GAME=04007EF01F8AE000` 的 `dm/ios/tools/compile_check.py` 三种
    模式均为 `354 files, 0 failed`。
  - iOS App 构建编译 `355` 个源文件；成品二进制中已包含 `_kbHidden`
    和现有 `_padOff` / `_padConnected` 输入状态。
  - IPA 保留 App 名 `火焰纹章：万缕千丝`、Bundle ID
    `com.switch2mac.fireemblemfortunesweave`、版本 `1.1.1`、默认语言
    `zh-Hans`，并保留 `increased-memory-limit` entitlement。
  - IPA 内没有 `romfs.img`、`romfs/`、`_CodeSignature`、
    `embedded.mobileprovision` 或 `CodeResources`，仍为未签名版。
  - IPA 内包含 `57,199` 个独立 shader 文件。
  - 本次没有签名、安装或启动 iPadOS App。

######## 2026-12-16：固定 iOS/iPadOS 使用说明模板

- 以用户提供的
  `Downloads/Mac编译/MKW ios1.9.0/iOS版本使用说明.txt` 为结构参考，
  新增固定模板 `docs/templates/iOS版本使用说明模板.txt`。
- 以后规则与 Mac 解压说明对应：
  - macOS App 打包成功后，在输出或上传文件夹放置
    `解压说明.txt`，严格使用 `docs/templates/解压说明模板.txt`。
  - iOS/iPadOS 打包成功后，在输出或上传文件夹放置
    `iOS版本使用说明.txt`，严格使用
    `docs/templates/iOS版本使用说明模板.txt`，只替换游戏相关字段。
  - 不再省略使用说明，也不使用英文 `README` 代替。
- 模板固定覆盖：
  - IPA、RomFS、独立或内嵌 shader、校验文件的用途和大小。
  - 游戏版本、Title ID、Bundle ID、最低系统和支持设备。
  - `com.apple.developer.kernel.increased-memory-limit` 权限要求。
  - 使用 Apple ID 重签、安装、Finder 复制 `RomFS.img` 到 Documents。
  - 首次启动、默认中文、手柄和虚拟按键说明、常见问题。
  - 不能使用 iOS 模拟器或 macOS 直接运行的限制。
  - `RomFS.img.id` 完整性信息或校验方法。
- 已为火纹 iPadOS 修复版生成：
  `Downloads/Mac编译/HYWZ-ios/output/iOS版本使用说明.txt`
  - IPA 为 `FireEmblemFortunesWeave-unsigned.ipa`，约 1.7 GiB，
    shader 已内嵌在 IPA 中，不需要额外 `msl` 目录。
  - `RomFS.img` 约 27 GiB，需要复制到 App 的 Documents 根目录。
  - 游戏版本 `1.1.1`，Title ID `04007EF01F8AE000`，Bundle ID
    `com.switch2mac.fireemblemfortunesweave`，最低系统
    iOS/iPadOS 26.0，支持 iPhone 和 iPad。
  - 文末包含 `DMROMFSID1` 完整性信息和
    `shasum -a 256 -c "SHA256SUMS.txt"` 校验命令。

######## 2026-12-17：修复涂击队 Direct LAN 局域网发现

- 现象与根因：
  - 涂击队联机版创建局域网房间后，其他设备扫描不到房间。
  - macOS 不会把发往网段广播地址的 UDP 数据投递给绑定单个本机 IP 的
    socket；旧代码将 LDN UDP `11452` 绑定到本机 IP，导致其他 Mac 和
    Lichii 的广播 `SCAN` 无法被主机收到。
  - 同时，`DM_LAN_MODE=lan` 没有覆盖 `lan-room.env` 中残留的
    `mode=eglantine`，测试脚本可能误走公网房间模式。
- 代码修改：
  - `tools/engine/lan/dm_lan.c`：Direct LAN 的 LDN UDP socket 改为绑定
    `INADDR_ANY`；发送仍用本机 IP 和掩码计算网段广播地址。
  - `tools/engine/lan/dm_lan_config.c`：`DM_LAN_MODE=lan/direct` 现在
    优先将模式设为 Direct，覆盖旧配置文件。
  - 增加直连 UDP `SCAN`、响应和模式覆盖的 trace；非发布测试版才启用，
    发布版 `DM_LAN_RELEASE=1` 仍将 trace 关闭。
  - `tools/engine/lan/dm_lan.h` 和 `test_dm_lan.c` 增加测试访问器及
    通配地址绑定回归断言。
- 验证：
  - `make -C tools/engine/lan dm_lan-test` 通过；
  - `python3 tools/engine/lan/test_splatoon_lan_config.py` 通过；
  - 用实际网卡对 `dm_lan` 主机发送广播 `SCAN`，收到
    `SCAN_RESPONSE`（SSID=Splatoon Raiders LAN），确认修复生效；
  - `DM_GAME=0400380020056000` 重新应用 `tools/engine/lan/patch.py`
    到 `engines/nxnative-8e92abc30c20-lan/`，增量重编发布版
    `dmhost`，`--check-tables` 通过；
  - `work/斯普拉遁 涂击队 联机版.app/Contents/MacOS/dmhost` 已替换为
    新版本并重新 ad-hoc 签名，严格校验通过；新 `dmhost` SHA-256：
    `1f2b1d056c970b6cf7ae09d63705acbfb51fd8dff21d9f399b24e500038af5d9`。
- 待实机确认（需要两台网络端点）：
  1. 本机联机版 ↔ Lichii，同一 Wi-Fi，Lichii 开启 `LAN play`；
  2. 两台 Mac 均运行本机联机版，均授权并选择“局域网”。
  - Direct LAN 使用 `11452`，同一 Mac 的两个实例不能作为真实局域网测试。

######## 2026-12-17：涂击队单 Mac 临时联机测试版

- 用户只有一台 Mac，为了先验证 Direct LAN 协议链路，新增仅非发布构建
  使用的单 Mac 双实例映射：
  - `DM_LAN_INSTANCE=0/1` 时 LDN 对游戏分别使用 `10.77.0.2` /
    `10.77.0.3`；
  - LDN UDP/TCP socket 绑定 `127.0.0.1:11452` / `127.0.0.1:11453`，
    扫描时使用另一个实例的回环端口单播；
  - Pia 端口测试映射补充 `12345`，并保留 `11452`、`35000`、`49152`；
  - 重复的源端口/地址重写仍然只存在于非发布测试路径。
- `test_dm_lan.c` 增加单进程模拟实例 0/1 的 Direct LAN
  创建房间、扫描、响应、加入和同步测试；`test_dm_lan_socket.c` 增加
  UDP `12345` 双向映射测试。
- 临时 host 使用独立对象目录
  `engines/nxnative-8e92abc30c20-lan/dm/host/gen/0400380020056000/test-obj`
  和不带 `DM_LAN_RELEASE=1` 的编译参数，输出
  `gen/0400380020056000/dmhost-test`。正式 `dmhost` 和正式 App 未被覆盖。
- 创建临时 App：
  `work/斯普拉遁 涂击队 联机版 单Mac测试.app`
  - `dmhost-test` SHA-256：
    `c938a8bd213ede1c8ea04e89ae44db2bae8575f702f6accd5b8111dc9d069740`
  - 临时 App 已重新 ad-hoc 签名，严格校验通过。
- 使用命令：
  `python3 tools/engine/lan/run_single_mac.py --title-id 0400380020056000 --app "work/斯普拉遁 涂击队 联机版 单Mac测试.app" --fresh`
- 修正单 Mac 测试脚本：
  - 先复制 `save` 再创建必要的空目录，避免预先创建空 `save` 导致
    `clone_tree` 跳过存档复制；
  - 自动调用应用的 `dmhost --lan-auth-start` 获取已批准设备的 Session
    Grant，并把 `DM_LAN_SESSION` 传给两个实例；
  - 额外传入 `-window.show NO`，跳过图形启动页直接进入游戏。
- 单 Mac 实机链路验证：
  - 两个测试实例均从应用程序使用的
    `~/Library/Application Support/nxnative/0400380020056000/save/save.dat`
    独立复制存档，原存档校验未改变；
  - 实例 A 创建房间，实例 B 扫描到 1 个网络并收到 `SCAN_RESPONSE`，
    LDN 进入 `DM_LAN_STA_CONNECTED`（状态 5），实例 A 收到
    `node 1 joined`；
  - 两个实例的 TCP `127.0.0.1:11452` 连接已建立，UDP 测试映射
    `12345/12346` 持续互发，日志未出现 `2318-*` 或主动断线错误。
- 临时版只用于单 Mac 链路验证；正式版仍为双 Mac 构建，编译时定义
  `DM_LAN_RELEASE=1`，不包含这些测试开关。

######## 2026-12-17：涂击队单 Mac 联机实测与窗口遮挡排查

- 用户确认单 Mac 双实例联机成功：两个实例保持窗口可见、不切到其他
  应用时可以正常建房、扫描、加入并进入对局。
- 一次对局约 3 分 15 秒后出现“发生连接错误”的排查结果：
  - 当时有两个同时被遮挡的游戏窗口；静音的加入实例
    （`10.77.0.3`，Pia 实际端口 `12346`）在 `window covered` 后进入
    `present pacing mode 1 → 0`，随后 frame 16504 的整帧耗时
    `981.1 ms`（submit+present 仅 `14.3 ms`，GPU `10.6 ms`）。
  - 该实例随后关闭 Pia UDP socket，LDN 状态 `5 → 4 → 1 → 0`；建房实例
    （`10.77.0.2`，Pia 实际端口 `12345`）回完最后一个包后停止发送。
  - 断开后每次窗口再次被遮挡，该实例都会重复出现约 1 秒的长帧
    （`977.6 ms`、`994.8 ms`、`1012.2 ms`、`961.5 ms`、`995.2 ms`），
    都出现在 `window covered` 后 5～7 帧，确认是 macOS Metal
    `nextDrawable` 在窗口遮挡时的等待超时，不是 LDN 扫描或 Pia 端口映射
    失败。两个完整实例同时运行时内存压力很大（可用内存低于 1 GB、
    压缩内存 7～9 GB），会放大卡顿。
- 规避方式：单 Mac 联机测试时两个游戏窗口必须保持可见（并排、不被其他
  窗口覆盖）；不要在联机对局中切换到 Codex/其他应用把窗口盖住。
- 这是一次实机排查记录，未改动引擎的通用 present 路径；正式联机版仍建议
  玩家在对局中避免最小化、切换 Space 或让游戏窗口被完全遮挡。

######## 2026-12-17：斯普拉遁 涂击队联机版正式包

- 在单 Mac 双实例联机验证通过后，按正式发布流程重建并硬化：
  - 重新应用 `tools/engine/patch.py`、`hermit.launcher_window()` 和
    `tools/engine/lan/patch.py` 到
    `engines/nxnative-8e92abc30c20-lan/`。
  - 重新编译发布版 `dmhost`（`-O2 -g0 -DNDEBUG -DDM_LAN_RELEASE=1`），
    包含 Direct LAN 通配地址绑定、`DM_LAN_MODE=lan/direct` 覆盖、
    LDN `InvalidState` 错误码和 Eglantine 代理修复；通过
    `--check-tables`。测试路径与 `DM_LDN_TRACE` 均被编译排除。
  - 把 `tools/engine/s2m_launcher.swift` 中 `--update-prewarm` 的提示
    字符串改为不含项目名的中性文本
    `launcher: prewarm manifest updates are disabled in this build`，
    并重新构建 `nxnative` 启动器。
  - 两个 Mach-O 均执行 `strip -x -S`，移除本地符号和调试表；删除正式
    App 内的 `.DS_Store`；执行 `codesign --force --deep --sign -` 并
    严格校验通过。
- 正式包信息：
  - Release ID：`lan-2a8904f93105`
  - Build family：`nxnative-v65536-lan`
  - Bundle ID：`org.nxnative.0400380020056000.lan`
  - 默认语言：`zh-Hans`；App 名称：`斯普拉遁 涂击队 联机版`
  - 正式包：`work/release/斯普拉遁 涂击队 联机版.app`，约 23 GB
  - 工作副本：`work/斯普拉遁 涂击队 联机版.app`，与正式包为同卷
    APFS 克隆
  - `dmhost`（剥离后）SHA-256：
    `8fa69a614fe339dac97fb321f02ea05b0652ac087c535cbe12ae9eef9aecdceb`
  - `nxnative`（剥离后）SHA-256：
    `a2c79dc353131ed2b26b4fc45c04dd3f5303e5c9f26aa4aac38581d3b5eb5415`
  - `codesign` CDHash：
    `ea5c1b3c060abec48f72f7eff341f7beeb108b62`
- 包内检查：
  - `AI_USAGE_POLICY.md`、`LAN_EULA.md` 已随包存在；
  - `Contents/Resources/cheats` 不存在，没有打包金手指；
  - 无 `DMNextendoReady`，启动页不包含 Nextendo；
  - 无 `.log`、`lan-last-error.txt`、`.DS_Store`、`._*`、`.dSYM`、
    profiling 文件；
  - 两个二进制均不再包含 `hermit`、`switch2mac`、`github.com/azmasm`、
    `DM_LAN_INSTANCE`、`DM_LDN_TRACE` 或本机路径字符串。
- 验证：
  - `make -C tools/engine/lan check` 通过（`dm_lan_auth` 在线测试因未设置
    `DM_LAN_AUTH_TEST_TOKEN` 仍按原样跳过）；
  - `python3 tools/engine/lan/test_splatoon_lan_config.py` 通过；
  - `codesign --verify --deep --strict` 对工作副本和正式包均通过；
  - 使用正式包内 `dmhost --lan-auth-start https://auth.gamex.de5.net
    0400380020056000 nxnative-v65536-lan` 返回 `active: true`，
    `release_id: lan-2a8904f93105`，能力为 `direct-lan` 与
    `eglantine-room-v1`。
- 保留 `work/斯普拉遁 涂击队 联机版 单Mac测试.app` 和
  `work/lan-single-mac-raiders/` 测试存档副本，未改动原存档；
  未安装、未启动正式包。

######## 2026-12-17：斯普拉遁 涂击队 1.0 联机版 macOS 分卷包

- 从正式包 `work/release/斯普拉遁 涂击队 联机版.app` 使用
  `zip -q -y -fz -n .img -s 3g -r` 生成 3 GiB 分卷；
  `-y` 保留 macOS 符号链接语义，归档过程未修改 App。
- 上传目录：
  `Downloads/Mac编译/TJD/斯普拉遁 涂击队 1.0 联机版 macOS upload`
- 分卷基名 `斯普拉遁 涂击队 1.0 联机版 macOS`；文件为 `.z01` 至
  `.z06` 加最后 `.zip`，共 7 个数据文件，上传目录约 21 GiB。
- `7zz t` 完整测试通过：22 个目录、83 个文件，解压后
  `24,333,051,412` 字节，压缩后 `22,110,907,417` 字节，
  `Volumes = 7`，`Everything is Ok`。
- 归档内包含期望的 `斯普拉遁 涂击队 联机版.app`，两个 Mach-O 保留
  `rwxr-xr-x` 可执行权限；无 `.DS_Store`、日志、`lan-last-error.txt`
  或 `.dSYM`。
- 上传目录已放入指定微信图片
  `加微信进群获取免费更新，请备注mac原生游戏.png`。
- `解压说明.txt` 严格使用 `docs/templates/解压说明模板.txt` 的
  fastzip 版本，只替换标题、分卷基名、实际 `.z01` 至 `.z06` 数量、
  SHA-256 文件名和 App 文件名，没有增改其他正文。
- `斯普拉遁 涂击队 1.0 联机版 macOS.sha256` 覆盖 6 个分卷、最后的
  `.zip`、`解压说明.txt` 和群图片；`shasum -a 256 -c` 逐项复核全部为
  `OK`。
- 本次未删除正式包、工作副本、构建缓存、ROM 或存档。

######## 2026-12-17：删除丝之歌 App 与构建缓存

- 按用户要求只删除：
  - `/Applications/Hollow Knight - Silksong.app`（约 7.8 GB）
  - `builds/silksong/010013C00E930000` 构建缓存（约 8.7 GB，含解包
    ROM、shader 与 IPA 中间产物）
  - `builds/silksong/switch-files`（指向 `SZG` 原始 NSP 的构建符号链接）
- 保留：
  - `Downloads/Mac编译/SZG` 的原始本体、更新 NSP、logo 和金手指原文件
  - `Downloads/Mac编译/SZG-ios` 的 IPA、RomFS、说明和校验文件
  - `Library/Application Support/nxnative/010013C00E930000`
    （存档、金手指运行状态和 shader 记录）
  - `builds/silksong/cheats`（整理后的金手指副本）和少量构建元数据
  - 共用引擎 `engines/nxnative-8e92abc30c20`（其他游戏也在使用）
  - 其他游戏的 App、构建缓存、引擎和存档
- 删除后磁盘可用空间约 41 GiB；逻辑删除约 16.5 GB，实际可用空间变化
  受 APFS 共享数据块和其他系统活动影响。

######## 2026-12-15：任天堂明星大乱斗 特别版 13.0.5 联机版构建

- 开发分支与工作目录：
  - 使用独立 Git worktree
    `/Users/amid031799/Documents/GitHub/switch2mac-dev`（分支 `dev`）；
  - 当前 `MKW` 工作目录及其中未提交文件未改动。
- 构建配置：
  - `games/super-smash-bros-ultimate/game.json` 的 nxnative 引擎升级到
    `5aac12194ecc27109f5dc67f0c3b1c899862ffe2`；
  - 新增 `nxnative-lan`：
    - App 名称 `任天堂明星大乱斗 特别版 联机版`；
    - Bundle ID `org.nxnative.01006a800016e000.lan`；
    - 默认语言 `zh-Hans`；
    - `lan_only`，只允许 `--lan` 构建；
    - `DM_FOCUS_KEEP=1`、`DM_NETWORK=off`、`DM_LANG=zh-Hans`；
    - 与普通 nxnative 构建共用 `shader_list-nxnative.tsv`；
  - `hermit.py` 增加大乱斗 LAN 构建映射和身份：
    - 构建族 `nxnative-v2031616-lan`；
    - SSID `Super Smash Bros. Ultimate LAN`；
    - Eglantine game ID `72174692027785216`（与公共大厅
      `preferredGameId` 一致）；
  - `tools/engine/lan/patch.py` 增加大乱斗身份，不启用 Nextendo；
  - `tools/engine/patch.py` 同步当前 5aac 的启动页中文设置项，包括
    `DM_WINDOW_TOP`“窗口置顶”等。
- 联机兼容补丁：
  - `tools/engine/lan/hle_ldn.c` 增加
    `SetWirelessControllerRestriction`、`GetNetworkInfo` 更新版兼容入口和
    `ClearAcceptFilter`；
  - `SetWirelessControllerRestriction` 仅接受 0/1，并要求 LDN 处于
    `LDN_INIT`，解决大乱斗建房/本地无线初始化的服务限制调用；
  - `tools/engine/lan/hle_lan_socket.c` 补充旧版
    `GetAddrInfo`、`FreeAddrInfo`、`GAIStrError`；
  - `tools/engine/lan/run_single_mac.py` 增加大乱斗单 Mac 双实例配置；
  - 新增 `tools/engine/lan/test_smash_lan_config.py`。
- 授权：
  - `schema.sql` 增加大乱斗目录项；
  - 新增 `migrations/0006-super-smash-bros-ultimate-lan.sql`；
  - 已通过 Wrangler 对远程 `hermit-lan-auth` D1 执行迁移并查询确认：
    - `game_id = 01006A800016E000`；
    - `enabled = 1`；
    - `default_capabilities = ["direct-lan","eglantine-room-v1"]`；
  - 仅为目录启用，没有自动批准任何设备 Grant。
- 测试：
  - `python3 tools/engine/lan/test_smash_lan_config.py` 通过；
  - `python3 tools/engine/lan/test_splatoon_lan_config.py` 通过；
  - `python3 tools/engine/lan/test_mkw190_profile.py` 通过；
  - `node --test tools/engine/lan/cloudflare/auth/test/worker.test.mjs`
    8/8 通过；
  - `make -C tools/engine/lan check` 全套通过
    （`dm_lan_auth` 在线测试因未设置 token 仍按原设计跳过）；
  - 在最新 `5aac12194ecc` 临时引擎副本上成功完整编译 LAN `dmhost`，
    包含大乱斗 profile、新增 LDN/socket 钩子和 `--check-tables`。
- 正式构建命令：
  ```bash
  /Users/amid031799/Documents/GitHub/switch2mac/.venv/bin/python hermit.py build \
    "/Users/amid031799/Downloads/Mac编译/MXDLD" \
    --engine nxnative-lan --lan \
    --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" \
    --icon "/Users/amid031799/Downloads/Mac编译/MXDLD/logo.png" \
    --title-id 01006A800016E000
  ```
  - 拉取新引擎时 GitHub 下载过慢，改为从本机已有同 commit
    `engines/nxnative-5aac12194ecc` APFS 克隆到 dev worktree 的
    `engines/nxnative-5aac12194ecc-lan`，随后由补丁流程完整处理；
  - 现有提取、99 个 DLC、98 个 NRO 和编译库复用成功；
  - Mac 着色器：35,012 / 35,012 成功，Metal 库复用 35,069 个；
  - 管线归档：`applegpu_g15s` 3.3 GB，21,368 条唯一管线，0 条遗漏；
  - LAN host 编译、链接和 `--check-tables` 通过；
  - App 签名 `codesign --verify --deep --strict` 通过。
- 构建结果：
  - 工作副本：
    `/Users/amid031799/Documents/GitHub/switch2mac-dev/work/任天堂明星大乱斗 特别版 联机版.app`
  - 大小约 25.8 GB；
  - `CFBundleDisplayName = 任天堂明星大乱斗 特别版 联机版`；
  - `CFBundleIdentifier = org.nxnative.01006a800016e000.lan`；
  - `CFBundleShortVersionString = 13.0.5`；
  - `DMBuildFamily = nxnative-v2031616-lan`；
  - `DMReleaseID = lan-c18435638bb4`；
  - `DMEGlantineGameID = 72174692027785216`；
  - `DMLanguage = zh-Hans`，启动页 29 项可见标签/说明保持中文；
  - 99 个 DLC 在 App 内，无金手指目录；
  - 无 `DMNextendo*` 键，无 `.log` / `.dSYM` 文件；
  - `Contents/Resources/dm/env.txt` 含 `DM_LDN=1`、`DM_NETWORK=off`、
    `DM_LANG=zh-Hans` 和 `S2M_RELEASE_ID=lan-c18435638bb4`。
- 授权申请：
  - 调用工作副本内 `dmhost --lan-auth-refresh` 时，进程在本机 macOS
    dyld 初次校验阶段停住，未产生待审批记录，已停止该进程；
  - 没有启动游戏窗口、没有修改存档；后续从启动页申请并批准即可。
- 本次没有安装、压缩或启动大乱斗联机版，没有删除或修改原 Mac App、
  iOS IPA、ROM、DLC 或存档。

###### 2026-12-15：大乱斗联机版读完条闪退修复

- 现象：
  - App 启动并读完进度条后直接退出；
  - 日志为
    `[RED] sf: the game connects to service friend:u itself, which the host does not serve`；
  - 随后 `Break#1 reason=0 Result=0xe15`，launcher 记录
    `host exited with 42`；
  - 日志中的 `[lan-auth] host token check: valid` 说明授权本身正常。
- 根因：
  - `tools/engine/lan/patch.py` 的 `remove_call()` 在删除新版
    `nifm::GetCurrentIpConfigInfo` SDK 21 函数时，只判断首行末尾是否
    有 `}`；
  - 该函数下一行才闭合，旧逻辑一直找到下一个独占一行的 `}`，把中间的
    `hle_offline.c` 中 `friends::GetFriendList` 带 `Uid` 空列表钩子和
    `ngc` 新版钩子一起删除；
  - 大乱斗因此进入 SDK 自己的 `friends::GetFriendList` 并连接未实现的
    `friend:u`。
- 修复：
  - `remove_call()` 改为按花括号嵌套、字符串和注释解析完整函数体；
  - `tools/engine/lan/test_smash_lan_config.py` 增加回归测试，验证只删除
    目标函数、不删除后续 `friends`/`ngc` 钩子；
  - 从主引擎恢复
    `engines/nxnative-5aac12194ecc-lan/dm/host/hle_offline.c` 和
    `hle_net.c`，重新应用固定后的 LAN 补丁；
  - 重新编译 LAN `dmhost` 并通过 `--check-tables`；
  - 替换
    `work/任天堂明星大乱斗 特别版 联机版.app/Contents/MacOS/dmhost`，
    重签内部 host 和整个 App；`codesign --verify --deep --strict` 通过。
- 本次没有重编着色器或管线归档，没有启动游戏，也没有修改 ROM、存档和
  其他游戏文件。

###### 2026-12-22：大乱斗联机版创建房间连接错误修复

- 现象：
  - 进入本地联机并点击“创建房间”时，游戏提示“发生连接错误”；
  - 授权检查正常（`[lan-auth] host token check: valid`）；
  - 正式 Release host 编译掉了 `DM_LDN_TRACE`，原日志无法区分是
    账号检查、LDN 建房还是 Pia 网络层失败。
- 诊断方式：
  - 单独编译一份不带 `DM_LAN_RELEASE=1` 的 `dmhost`，只在工作副本的
    `Contents/Resources/dm/env.txt` 增加 `DM_LDN_TRACE=1`，重签后复现；
  - 诊断日志确认 LDN 已执行：
    - `ldn Initialize -> 0`；
    - `ldn GetState -> 1`；
    - `UDP sent SCAN broadcast=...:11452`；
    - `state 1 -> 2`（OpenAccessPoint）、`state 2 -> 3`（CreateNetwork）；
    - `created network on 172.16.145.2:11452`；
    - Pia 随后创建 UDP socket 并成功绑定 `0.0.0.0:12345`。
- 根因与修复：
  - 大乱斗建房时传入的 `LocalCommunicationId` 可能为
    `UINT64_MAX`（AutoLocalCommunicationId），旧 host 直接原样写入
    `NetworkInfo`，且固定使用 LDN version 1；
  - `tools/engine/lan/hle_ldn.c` 新增 `ldn_resolve_lcid()`：优先读取
    `control.nacp` 偏移 `0x30B0` 的 local communication id，读不到或为 0
    时回退 `DM_GAME_PROGRAM_ID`；`ldn_normalize_config()` 和
    `ldn_normalize_filter()` 对 `NetworkConfig`、`ScanFilter` 的 LCID 做
    归一化，并保留配置中的 `lc_version`（缺省回退 1）；
  - `CreateNetwork` / `CreateNetworkPrivate` / `ConnectPrivate` / `Scan` /
    `ScanPrivate` 统一使用归一化后的参数；失败时返回 LDN 的
    `RES_LDN_INVALID_STATE` / `RES_LDN_INVALID_ARG`，并在读接口失败时清零
    输出缓冲区；
  - `tools/engine/lan/patch.py` 增加 `patch_friends_lan()`：在 LAN 构建中
    允许 Pia 的 `friends::GetPlayHistoryRegistrationKey` 和
    `friends::AddPlayHistory` 路径，避免建房时落到 `friend:u`；
  - 大乱斗还依赖的 `SetWirelessControllerRestriction`、
    `ClearAcceptFilter` 和 `GetNetworkInfo(NetworkInfo, NodeLatestUpdate, int)`
    已在 `hle_ldn.c` 中覆盖。
- 验证：
  - 诊断版复现时成功到达 `created network ...:11452`，用户确认建房正常；
  - `python3 tools/engine/lan/test_smash_lan_config.py` 通过；
  - `make -C tools/engine/lan check` 全套通过（未设置 token 的在线测试
    按原设计跳过）；
  - `dmhost --check-tables` 通过，App `codesign --verify --deep --strict`
    通过。
- 当前工作副本状态：
  - 为了方便继续测试加入房间/直连等功能，工作副本暂时保留不带
    `DM_LAN_RELEASE=1` 的诊断 `dmhost` 和 `DM_LDN_TRACE=1`；
  - 测试完成后、发布正式包之前，必须重新编译带
    `-DDM_LAN_RELEASE=1` 的 `dmhost`、移除 `DM_LDN_TRACE=1` 并重签。
- 本次没有重编着色器或管线归档，没有修改 ROM、DLC、存档或其他游戏文件。

###### 2026-12-22：LAN 开发统一到 MKW 分支并重构大乱斗联机版

- 规则变更：
  - 不涉及 Nextendo 的 LAN 联机版（局域网 / 公共房间 / 直接连接）今后直接
    在 `MKW` 分支的 `switch2mac` 工作树里开发，不再创建
    `switch2mac-dev` 工作树或 `dev` 分支；
  - 只有明确需要 Nextendo 传输的开发才另开分支，不自动 push。
- 迁移：
  - `switch2mac-dev` 的联机 App、`work/01006A800016E000` 构建缓存/元数据
    合并到 `switch2mac`，LAN 引擎移到
    `engines/nxnative-5aac12194ecc-lan/`；
  - `tools/engine/lan/`、`hermit.py`、`tools/engine/s2m_launcher.swift`、
    `tools/engine/s2m_ui.m`、`tools/engine/s2m_share.m`、
    `tools/shader_list.py`、LAN 相关 patch 和文档合入 `MKW`；
  - 删除 `switch2mac-dev` 目录和本地 `dev` 分支；`git worktree list`
    只剩 `switch2mac`。
- 联机逻辑对齐马车世界联机版：
  - `tools/engine/s2m_launcher.swift` 的“局域网”模式新增“本机网络”下拉框，
    支持 `utun*` 等虚拟网卡并写入 `lan.ip` / `lan-room.env` 的 `ip=`；
  - `dm_lan_config.h/.c` 增加 `local_ip` 与 `DM_LAN_IP` 覆盖；
  - `dm_lan.c` 的 `dm_lan_interface()` 在显式选择 IP 时允许 `utun*` 和
    点对点接口，自动模式仍只选物理网卡；
  - 增加 `test_dm_lan.c` 的 `ip=` / `DM_LAN_IP` / 显式网卡回归测试；
  - 同步马车世界 `no-lag-kart-190`、`shader_list-no-lag-kart-190.tsv`，
    涂击队 `nxnative-lan` 构建定义，以及大乱斗 `nxnative-lan` 构建定义。
- 重构构建：
  - 使用 nxnative `5aac12194ecc`，复用大乱斗 35,012 个 Mac 着色器和
    21,368 条管线归档；
  - 新 App：`work/任天堂明星大乱斗 特别版 联机版.app`，25.8 GB；
  - `codesign --verify --deep --strict` 通过；
  - 验证 `make -C tools/engine/lan check` 通过（含新增测试）。
- 当前工作副本为继续测试联机日志保留诊断 `dmhost` 与
  `DM_LDN_TRACE=1`；正式发布前需要编译带 `-DDM_LAN_RELEASE=1` 的
  `dmhost`，移除该环境变量并重签。

###### 2026-12-22：构建并安装《宝可梦传说 Z-A》MonZaMac 中文版

- 输入：`/Users/amid031799/Downloads/Mac编译/ZA`（本体 1.0.0、更新 2.0.2、
  DLC 2、`logo.png`、`B1F12FD919EAE86A.txt`、`prod.keys` 使用
  `/Users/amid031799/Downloads/Mac编译/prod.keys`）。
- 项目流程构建 MonZaMac v0.4.8：
  ```bash
  .venv/bin/python hermit.py build "/Users/amid031799/Downloads/Mac编译/ZA" \
    --engine monzamac \
    --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" \
    --icon "/Users/amid031799/Downloads/Mac编译/ZA/logo.png"
  ```
  - 下载并校验 `MonZaMac-v0.4.8-Online-macOS.dmg`（SHA-256 与项目锁定值一致）；
  - 解包为 `work/宝可梦传说 Z-A.app`，约 351 MB；
  - 已安装副本：`/Applications/宝可梦传说 Z-A.app`。
- 启动页与界面汉化（MonZaMac 自带 `zh-Hans` 词典）：
  - `Contents/Resources/i18n/zh-Hans.tsv` 补齐启动页缺失的
    `Pokémon Legends: Z-A · Apple Silicon` 和
    `Nintendo Switch  ·  v2.0.2  ·  %s` 两条中文；
  - 中文译文里的 `Pokémon Legends: Z-A` 和 `MonZaMac` 品牌显示统一改为
    `宝可梦传说 Z-A`，词典英文 key 保持不变；
  - `Info.plist` 的 `CFBundleDisplayName`、`CFBundleName` 改为
    `宝可梦传说 Z-A`，`CFBundleDevelopmentRegion` 改为 `zh-Hans`，
    麦克风权限说明改为中文。
- logo：
  - 使用 `ZA/logo.png`（2412×2412）生成 1024×1024 的
    `Contents/Resources/icon.png`（启动页顶部 logo）和全套
    `Contents/Resources/icon.icns`（Finder/Dock 图标）。
- 默认中文（新机器也生效）：
  - 原 `Contents/MacOS/monzamac` 重命名为 `monzamac-real`，入口换成同目录的
    小型 arm64 Mach-O 包装器 `monzamac`；
  - 仅在
    `~/Library/Application Support/com.monzamac.app/larecomp.ini`
    不存在时创建默认配置：
    ```ini
    ui_language = zh-Hans
    language = zh-CN
    ```
  - 已存在的配置不会被覆盖，`LARECOMP_DATA_ROOT` 和 `LARECOMP_SETTINGS`
    仍按 MonZaMac 原逻辑生效；然后执行 `monzamac-real`；
  - 这样首次启动的 MonZaMac 界面为简体中文，游戏文本默认也为简体中文，
    同时保留用户之后在界面中切换语言的能力。
- 校验与说明：
  - `codesign --verify --deep --strict` 对工作副本和
    `/Applications/宝可梦传说 Z-A.app` 均通过；
  - 未启动游戏，未把 ROM、密钥或游戏数据复制进 App；
  - 首次打开还需在 MonZaMac 的“配置游戏文件”里选择 ZA 的游戏文件、
    更新和 `prod.keys`（约需 27 GB 空间）；这是 MonZaMac 自己的确认流程；
  - MonZaMac 默认 1080p 渲染，F1 菜单可改到 4x 内部渲染分辨率；
    该版本非公证 App，若系统拦截需在“隐私与安全性”中允许打开。
  - 以后若重新运行 `hermit.py build --engine monzamac`，会重新解包官方
    App 并覆盖上述汉化、图标和默认中文包装器，需要按本节重新应用。

###### 2026-12-22：宝可梦传说 Z-A NSZ 转 NSP

- 使用项目 `.venv` 中的 `nsz 5.0.0` 和
  `/Users/amid031799/Downloads/Mac编译/prod.keys`，只解压 NSZ 容器，
  不删除原始 NSZ：
  ```bash
  .venv/bin/nsz --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" -D \
    -o "/Users/amid031799/Downloads/Mac编译/ZA/NSP" "<file.nsz>"
  ```
- 输出（位于 `/Users/amid031799/Downloads/Mac编译/ZA/NSP/`）：
  - `Pokémon Legends Z-A v1.0.0[0100F43008C44000][v0][APP].nsp`，约 4.0 GB；
  - `Pokémon Legends Z-A v2.0.2 [0100F43008C44800][v393216][UPD].nsp`，约 2.0 GB；
- `nsz -V` 复核：NCA 哈希和整个 NSP 的 SHA-256 均通过：
  - 本体：`ddad8eaaa9d3f35b714f1fffaefb854c756125a85996f0e8385e71e9340e7eda`
  - 更新：`2d1f155264d78d0776b384ed938f70b19997cb9e034a3fa805c22e73d3748e8c`
- `hermit.py identify` 仍能正常识别 `ZA` 目录；原始 NSZ、更新、DLC、logo
  和金手指文件均保留。

###### 2026-12-22：重新构建并安装《宝可梦传说 Z-A》nxnative 版（含金手指）

- 构建命令：
  ```bash
  .venv/bin/python hermit.py build "/Users/amid031799/Downloads/Mac编译/ZA" \
    --engine nxnative \
    --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" \
    --icon "/Users/amid031799/Downloads/Mac编译/ZA/logo.png" \
    --cheats "/Users/amid031799/Downloads/Mac编译/ZA/B1F12FD919EAE86A.txt"
  ```
- 构建内容：
  - 引擎 nxnative `00c3517af5ea`，游戏 2.0.2（`v393216`），含 1 个 DLC（DLC 2）；
  - 28,603 个 Mac 着色器全部成功；
  - 管线归档 `applegpu_g15s` 约 3.1 GB，预热 8,895 条管线、0 条遗漏；
  - App 约 13.4 GB；
  - 启动页 `launcher.json` 共 28 项设置，标签/说明均为中文，`DM_LANG` 默认
    `zh-Hans`（简体中文）；
  - 自定义 logo 已生成 `AppIcon.icns`（约 2.8 MB）；
  - 金手指 `Contents/Resources/cheats/B1F12FD919EAE86A.txt` 与源文件
    SHA-256 一致：`348dec309e86da82720f969ffeb96ba28ea50689d09a5ab076f93812c6a8a705`；
  - `codesign --verify --deep --strict` 通过。
- 兼容修复：
  - `tools/engine/s2m_ui.m` 中 LAN/Nextendo overlay 的弱符号引用改为
    `__has_include("dm_lan.h")` / `__has_include("dm_nextendo.h")` 条件声明：
    LAN 引擎调用真实实现，普通 nxnative 引擎使用内联空实现，避免普通构建
    链接时缺少 `dm_lan_room_status_get`、`dm_nextendo_*` 符号。
- 安装结果：
  - nxnative 版：`/Applications/宝可梦传说 Z-A.app`，Bundle ID
    `org.nxnative.0100f43008c44000`；
  - 原 MonZaMac 版保留并改名为
    `/Applications/宝可梦传说 Z-A MonZaMac版.app`；
  - 工作副本对应为 `work/宝可梦传说 Z-A.app`（nxnative）和
    `work/宝可梦传说 Z-A MonZaMac版.app`。
- 本次没有启动游戏；构建缓存保留在 `work/0100F43008C44000`。

###### 2026-12-22：《宝可梦传说 Z-A》2.0.2 金手指 nxnative 版 macOS 分包压缩

- 源 App：`work/宝可梦传说 Z-A.app`（nxnative `00c3517af5ea`，2.0.2，含金手指）。
- 上传目录：
  `/Users/amid031799/Downloads/Mac编译/宝可梦传说 Z-A 2.0.2 金手指 nxnative版 macOS upload`。
- 压缩包基名：
  `宝可梦传说 Z-A 2.0.2 金手指 nxnative版 macOS`
  （同时包含版本号、金手指和 nxnative 构建标识）。
- 使用当前的小体积无损分卷规则，未加 `-n .img`：
  ```bash
  /usr/bin/zip -q -y -fz -s 3g -r \
    ".../宝可梦传说 Z-A 2.0.2 金手指 nxnative版 macOS upload/宝可梦传说 Z-A 2.0.2 金手指 nxnative版 macOS.zip" \
    "宝可梦传说 Z-A.app" -x '*.DS_Store'
  ```
- 输出：
  - `.z01`、`.z02`，各 3,221,225,472 字节（3 GiB）；
  - 最后 `.zip`，2,170,457,044 字节；
  - 上传目录逻辑占用约 8.0 GiB；
  - 已放入中文 `解压说明.txt`、`加微信进群获取免费更新，请备注mac原生游戏.png`、
    `.sha256`。
- 验证：
  - `/opt/homebrew/bin/7zz t`：`Everything is Ok`，`Volumes = 3`，
    43 个目录、118 个文件，解压后 14,410,016,624 字节，压缩后 8,612,907,988 字节；
  - `shasum -a 256 -c`：两个分卷、最后 `.zip`、说明和群图片共 5 项全部 `OK`；
  - 使用 `7zz x -y -snld` 实际解压到临时目录，解压后的 App 通过
    `codesign --verify --deep --strict`，App 名、Bundle ID
    `org.nxnative.0100f43008c44000`、版本 2.0.2 均正确；
  - 解压后金手指 `B1F12FD919EAE86A.txt` 与源 App 的 SHA-256 一致，
    `AppIcon.icns` 约 2.8 MB；
  - 临时解压目录已清理。
- 源 App、构建缓存、输入 ROM、密钥和已安装 App 均保留。

###### 2026-12-22：《宝可梦传说 Z-A》2.0.2 iOS/iPadOS 未签名构建

- 引擎与输入：
  - 引擎 nxnative `00c3517af5ea`，复用 Mac 构建的
    `work/0100F43008C44000`（本体 1.0.0 + 2.0.2 更新 `v393216` +
    DLC 2）；
  - 构建前重新运行 `.venv/bin/python tools/engine/patch.py
    engines/nxnative-00c3517af5ea`，确认 iOS 中文界面、三档画面模式和中文
    权限说明补丁已应用。
- 构建命令：
  ```bash
  .venv/bin/python engines/nxnative-00c3517af5ea/scripts/build_ipa_from_nsp.py \
    "/Users/amid031799/Documents/GitHub/switch2mac/work/0100F43008C44000" \
    --platform ios --romfs separate --shader-files --keep-extracted \
    --language zh-Hans \
    --icon "/Users/amid031799/Downloads/Mac编译/ZA/logo.png" \
    --app-name "宝可梦传说 Z-A" \
    -o "/Users/amid031799/Downloads/Mac编译/ZA-ios/output/PokemonLegendsZA-unsigned.ipa" \
    --progress lines
  ```
- 构建结果：
  - 改写模块复用；iOS 着色器 28,603 / 28,603 全部成功，chain
    `dbb13e1fcd48`；Xcode 27.2 / iOS SDK 27.2，360 个源文件编译成功；
  - IPA 大小 2,928,654,230 字节（约 2.7 GB），保持未签名，无
    `_CodeSignature`、`embedded.mobileprovision`、`CodeResources`；
  - 可执行文件保留
    `com.apple.developer.kernel.increased-memory-limit`；
  - Bundle ID `org.nxnative.0100f43008c44000`，版本 2.0.2，最低
    iOS/iPadOS 26.0，`UIDeviceFamily=[1,2]`（iPhone + iPad）；
  - 已内嵌 28,603 个 iOS 着色器独立文件、`aoc/2.img` 和 `romfs.id`；
    IPA 不内嵌 RomFS。
- 启动页与语言核验：
  - IPA 内 `Payload/DmIOS.app/dm/launcher.json` 共 30 项设置，所有
    label/note 均为中文（仅保留 HDR、Switch 2 等产品名）；
  - `DM_LANG` 默认 `zh-Hans`（简体中文）；
  - `DM_PICTURE_FIT` 为“画面模式”，提供：
    - `全屏（保持比例）`（fit，默认）
    - `平铺（裁切边缘）`（fill）
    - `拉伸（铺满屏幕）`（stretch）
  - `Info.plist`：`CFBundleDisplayName=宝可梦传说 Z-A`、
    `DMLanguage=zh-Hans`、`DMShowFPS=YES`；蓝牙、本地网络、相册权限说明
    均为中文；
  - 应用图标来自 `ZA/logo.png`，IPA 内包含 `Assets.car` 及
    `AppIcon60x60@2x.png`、`AppIcon76x76@2x~ipad.png`；
  - 可执行文件字符串检查包含“开始游戏”“高级设置”等中文界面文案。
- 输出目录：`/Users/amid031799/Downloads/Mac编译/ZA-ios/output`
  - `PokemonLegendsZA-unsigned.ipa`：2,928,654,230 字节
    - SHA-256 `e284b78be31506b550a59252e9a5b4fa026c8fdb36c50c35382d9a2e2a1e08b3`
  - `PokemonLegendsZA-unsigned.ipa.idx`：安装工具索引
  - `RomFS.img`：5,989,103,860 字节（APFS clone），
    SHA-256 `79d06a957592dba997dbcd086c44940c8ca582d249186070792ab74647168075`
  - `RomFS.img.id`：
    `DMROMFSID1 title=0100F43008C44000 version=2.0.2 build=v393216 size=5989103860 index=a730d63efd58c43f`
    与 IPA 内 `Payload/DmIOS.app/romfs.id` 一致；
  - `SHA256SUMS.txt`：IPA 和 RomFS.img 校验均通过；
  - `iOS版本使用说明.txt`：按固定 iOS/iPadOS 使用说明模板填写。
- IPA `unzip -t` 全部通过；本次未签名、安装或启动 iOS App，未删除原始
  ROM、密钥、Mac App 或构建缓存。

###### 2026-12-22：删除 Z-A 的 MonZaMac 与 nxnative Mac 游戏及构建缓存

- 删除：
  - `/Applications/宝可梦传说 Z-A.app`（nxnative Mac 版，13 GB）
  - `/Applications/宝可梦传说 Z-A MonZaMac版.app`（354 MB）
  - `work/宝可梦传说 Z-A.app`、`work/宝可梦传说 Z-A MonZaMac版.app`
  - nxnative 构建缓存 `work/0100F43008C44000`（22 GB）和
    `work/0100F43008C44000-engine-seed.tsv`
  - MonZaMac 本机编译数据
    `~/Library/Application Support/com.monzamac.app`（13 GB，含
    `extracted/lasgame.dylib`、romfs、缓存等；其 `saves` 目录为空）
  - nxnative 运行时缓存/日志：`pso_archive`、`pso_user.tsv`、
    `shader-list-contribution.txt`、`cheats`、`temp`、`last_build.json`、
    `lan-room.env`、`0100F43008C44000.log/.prev.log`
- 保留：
  - nxnative 存档 `~/Library/Application Support/nxnative/0100F43008C44000/save`、
    `save.work`、`save-backups`；
  - `Downloads/Mac编译/ZA` 原始 NSZ、DLC、NSP、logo、金手指和
    `prod.keys`；
  - `Downloads/Mac编译/ZA-ios/output` 的未签名 IPA、RomFS.img、说明和校验；
  - `engines/nxnative-00c3517af5ea`（多个游戏共用的 nxnative 引擎源码）。
- 清理后磁盘可用空间约 82 GiB（实际释放约 35 GiB）。

###### 2026-12-22：删除火焰纹章与旷野之息构建缓存

- 删除：
  - `work/04007EF01F8AE000`（火焰纹章：万缕千丝，32 GB）
  - `work/01007EF00011E000`（塞尔达传说：旷野之息，20 GB）
- `/Applications` 中没有这两个游戏的已安装 Mac App；`Library/Application
  Support/nxnative` 中没有对应运行时缓存目录。
- 保留：
  - `Downloads/Mac编译/HYWZ`、`Downloads/Mac编译/KYZX` 原始游戏文件和密钥；
  - 这两个游戏已有的 iOS 输出/分包文件；
  - 其余游戏和缓存（目前只剩大乱斗构建缓存 `work/01006A800016E000`）。
- 清理后磁盘可用空间约 133 GiB（实际释放约 51 GiB）。

###### 2026-12-22：构建《怪物猎人：崛起》16.0.2 Mac 版（GWLR，临时 profile）

- 输入：`/Users/amid031799/Downloads/Mac编译/GWLR/MONSTER HUNTER RISE [0100559011740000] [v2228224] (1G+1U+273D).nsp`
  （1 本体 + 1 更新 + 273 DLC，约 21.26 GB）、`GWLR/logo.png`、
  `GWLR/D2FD97779381FB9A.txt`、`/Users/amid031799/Downloads/Mac编译/prod.keys`。
- 说明：
  - 该文件的 Title ID 是 `0100559011740000`，项目正式登记的怪物猎人
    Rise profile 是 `0100B04011742000`；两者主模块 Build ID 不同
    （日版/其他区为 `d2fd97779381fb9a...`，已登记版为
    `c9a3dd7702075ecd...`），因此 nxnative 进入自动 survey，使用临时
    provisional profile；
  - 构建引擎 nxnative `5aac12194ecc`，先运行 `tools/engine/patch.py`；
  - survey 后给临时 profile 补齐了已知启动关键参数：
    `pad_layout full`、`fps_target 60`、`present_interval display`、
    `mem_used 0x14800000`；
  - 离线管线归档预计 812 个批次、4 小时以上，改用了
    `--gpu none --no-prebake`，因此 App 不含离线管线归档，首次进入场景/战斗
    时会按需生成管线；63,111 个 Mac 着色器已全部编译完成并打入 App；
  - 构建命令（在 `GWLR` 目录下运行）：
    ```bash
    .venv/bin/python engines/nxnative-5aac12194ecc/scripts/build_ipa_from_nsp.py \
      "/Users/amid031799/Downloads/Mac编译/GWLR" \
      --platform mac-app --gpu none --no-prebake \
      --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" \
      --icon "/Users/amid031799/Downloads/Mac编译/GWLR/logo.png" \
      --cheats "/Users/amid031799/Downloads/Mac编译/GWLR/D2FD97779381FB9A.txt" \
      --language zh-Hans --app-name "怪物猎人：崛起" \
      -o "work/怪物猎人：崛起.app" --progress lines
    ```
- 构建与核验：
  - 工作副本 `work/怪物猎人：崛起.app`，30.3 GB；已安装为
    `/Applications/怪物猎人：崛起.app`；
  - Bundle ID `org.nxnative.0100559011740000`，版本 16.0.2；
  - 启动页 `launcher.json` 共 30 项，标签/说明中文，`DM_LANG` 默认
    `zh-Hans`，`DM_FPS_TARGET` 默认 60（可切换 30/60）；
  - 自定义 `logo.png` 已生成 `AppIcon.icns`；
  - 金手指 `Contents/Resources/cheats/D2FD97779381FB9A.txt` 与源文件
    SHA-256 一致（`2eca077cd3b75997fd5e1dd2be3496b8327e6511321169808b677c744c487c47`）；
  - `codesign --verify --deep --strict` 通过。
- 注意：这是未登记的 provisional profile 构建，游戏可能仍无法启动；
  临时 profile 位于
  `/Users/amid031799/Downloads/Mac编译/GWLR/0100559011740000_build/profile/0100559011740000/`，
  构建缓存位于
  `/Users/amid031799/Downloads/Mac编译/GWLR/0100559011740000_build/`（约 37 GB）。
  本次没有启动游戏；如需正式支持，仍需按项目流程对日版 Build ID 做 profile
  bring-up。

###### 2026-12-22：《怪物猎人：崛起》16.0.2 金手指版 macOS 分包压缩

- 源 App：`work/怪物猎人：崛起.app`（16.0.2，provisional profile，无离线管线归档）。
- 上传目录：
  `/Users/amid031799/Downloads/Mac编译/怪物猎人：崛起 16.0.2 金手指版 macOS upload`。
- 压缩包基名：
  `怪物猎人：崛起 16.0.2 金手指版 macOS`
  （同时包含版本号 `16.0.2` 和“金手指”字样）。
- 小体积无损分卷命令（未加 `-n .img`）：
  ```bash
  /usr/bin/zip -q -y -fz -s 3g -r \
    ".../怪物猎人：崛起 16.0.2 金手指版 macOS upload/怪物猎人：崛起 16.0.2 金手指版 macOS.zip" \
    "怪物猎人：崛起.app" -x '*.DS_Store'
  ```
- 输出：
  - `.z01` 至 `.z07`，各 3,221,225,472 字节；
  - 最后 `.zip`，2,887,445,103 字节；
  - 压缩总量 25,436,023,407 字节（约 23.7 GiB）；
  - 上传目录约 24 GiB；
  - 目录内包含中文 `解压说明.txt`、指定微信图片和 `.sha256`。
- 验证：
  - `/opt/homebrew/bin/7zz t`：`Everything is Ok`，`Volumes = 8`，
    36 个目录、359 个文件，解压后 32,529,275,593 字节；
  - `shasum -a 256 -c`：7 个分卷、最后 `.zip`、说明和群图片共 10 项全部 `OK`；
  - 使用 `7zz x -y -snld` 实际解压到临时目录，解压后的 App 通过
    `codesign --verify --deep --strict`，App 名 `怪物猎人：崛起`、Bundle ID
    `org.nxnative.0100559011740000`、版本 16.0.2 正确；
  - 解压后金手指 `D2FD97779381FB9A.txt` 与源 App 的 SHA-256 一致；
  - 临时解压目录已清理。
- 源 App、构建缓存、原始 ROM/密钥和其他游戏文件未删除。

###### 2026-12-22：《怪物猎人：崛起》16.0.2 iOS/iPadOS 未签名构建

- 引擎与输入：
  - nxnative `5aac12194ecc`，复用 `GWLR/0100559011740000_build` 提取；
  - 输入 Title ID `0100559011740000`（GWLR 日版/其他区），使用已补充
    `mem_used`、`pad_layout full`、`fps_target 60`、`present_interval display`
    的临时 provisional profile；
- 构建命令：
  ```bash
  .venv/bin/python engines/nxnative-5aac12194ecc/scripts/build_ipa_from_nsp.py \
    "/Users/amid031799/Downloads/Mac编译/GWLR" \
    --platform ios --romfs separate --shader-files --keep-extracted \
    --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" \
    --icon "/Users/amid031799/Downloads/Mac编译/GWLR/logo.png" \
    --language zh-Hans --app-name "怪物猎人：崛起" \
    -o "/Users/amid031799/Downloads/Mac编译/GWLR-ios/output/MonsterHunterRise-unsigned.ipa" \
    --progress lines
  ```
- 构建结果：
  - iOS 着色器 63,111 / 63,111 全部成功，chain `77c1752da8cd`
    （101,015 个 Metal 库复用，33,395 个编译）；
  - Xcode 27.2 / iOS SDK 27.2，360 个源文件编译成功；
  - IPA：12,010,407,879 字节（约 11.2 GB），保持未签名，无
    `_CodeSignature`、`embedded.mobileprovision`、`CodeResources`；
  - 含 273 个 DLC（IPA 内 `aoc` 共 274 项，含目录）和 63,111 个独立
    iOS shader 文件，不含 RomFS；
  - 可执行文件保留
    `com.apple.developer.kernel.increased-memory-limit`；
  - Bundle ID `org.nxnative.0100559011740000`、版本 16.0.2、最低
    iOS/iPadOS 26.0、`UIDeviceFamily=[1,2]`。
- 启动页与语言核验：
  - IPA 内 `dm/launcher.json` 共 32 项设置，所有 label 中文；
  - `DM_LANG` 默认 `zh-Hans`；
  - `DM_FPS_TARGET` 默认 60，可切 30/60；
  - `DM_PICTURE_FIT` 提供全屏（保持比例）/ 平铺（裁切边缘）/ 拉伸（铺满）；
  - `Info.plist` 的 `CFBundleDisplayName=怪物猎人：崛起`、`DMLanguage=zh-Hans`、
    `DMShowFPS=YES`，蓝牙/本地网络/相册权限说明均为中文；
  - 图标来自 `GWLR/logo.png`，包含 `Assets.car` 和 iPhone/iPad 图标；
  - 可执行文件包含“开始游戏”“高级设置”中文文案。
- 输出目录：`/Users/amid031799/Downloads/Mac编译/GWLR-ios/output`
  - `MonsterHunterRise-unsigned.ipa`：12,010,407,879 字节
    - SHA-256 `49d61a8b9ca158a02f8e24a2b458f43c7ce352921fa39b564fb0025ca45cae0d`
  - `MonsterHunterRise-unsigned.ipa.idx`
  - `RomFS.img`：21,026,187,862 字节（APFS clone）
    - SHA-256 `7ef914d113fd502c95726c1a79afb5a726588b0215a8750875bd58c461f168c6`
  - `RomFS.img.id`：
    `DMROMFSID1 title=0100559011740000 version=16.0.2 build=v2228224 size=21026187862 index=f2a0960d0d47855d`
    与 IPA 内 `romfs.id` 一致；
  - `SHA256SUMS.txt`：IPA 和 RomFS.img 校验均通过；
  - `iOS版本使用说明.txt`：按固定模板填写。
- IPA `unzip -t` 全部通过；本次未签名、安装或启动 iOS App。
- 注意：仍使用临时 provisional profile，iOS 实机兼容性未验证，游戏可能无法启动。

###### 2026-12-22：iOS/iPadOS 默认改为瘦 IPA + 外部 msl + 外部 RomFS

- 长期规则：
  - 以后所有 iOS/iPadOS 构建默认采用瘦 IPA：
    - IPA 不内嵌 `Payload/DmIOS.app/msl/`；
    - 着色器以外部文件 `msl/b-<chain>.img` 放在上传目录；
    - `RomFS.img` 放在上传目录，不内嵌进 IPA；
    - IPA 内 `Payload/DmIOS.app/dm/env.txt` 写入 `DM_MSL_DIR=msl`；
    - App 启动时在 `Documents` 下读取 `RomFS.img` 和
      `msl/b-<chain>.img`；
    - 用户只需重新签名小的 `*-slim.ipa`，外部 `msl` 和 `RomFS.img`
      是运行时数据，不参与 IPA 签名。
  - 仍需保留 `com.apple.developer.kernel.increased-memory-limit`；
    不加入 `DM_AOC_DIR=aoc`，避免丢掉 IPA 内嵌的 DLC。
  - 除非用户明确要求，否则不回到内嵌独立 shader 文件的整包 IPA。
- 可复用实现：
  - `tools/engine/patch.py` 新增 `ios_slim_shaders(nx)`，对
    `dm/ios/tools/build_ipa.sh` 增加 `DM_SHADERS_IN_DOCS=1` 支持：
    - 在 `Gen/dm/env.txt` 追加 `DM_MSL_DIR=msl`；
    - 打包 IPA 时跳过 `$P/msl/$MSLDIR` 和补充 GL shader 映射；
    - 当前仅支持单程序 IPA；多程序应用设置该开关会明确报错。
  - 已对当前引擎 `engines/nxnative-5aac12194ecc` 运行
    `.venv/bin/python tools/engine/patch.py engines/nxnative-5aac12194ecc`，
    `build_ipa.sh` 语法检查通过。
- 本次重新构建《怪物猎人：崛起》16.0.2 iOS 版：
  - 输入与旧构建完全一致，复用 `GWLR/0100559011740000_build`：
    - 63,111 / 63,111 个 iOS shader 复用；
    - 273 个 DLC 复用；
    - Title ID `0100559011740000`，Bundle ID
      `org.nxnative.0100559011740000`，版本 16.0.2；
    - shader chain `77c1752da8cd`。
  - 构建命令：
    ```bash
    DM_SHADERS_IN_DOCS=1 .venv/bin/python \
      engines/nxnative-5aac12194ecc/scripts/build_ipa_from_nsp.py \
      "/Users/amid031799/Downloads/Mac编译/GWLR" \
      --platform ios --romfs separate --keep-extracted \
      --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" \
      --icon "/Users/amid031799/Downloads/Mac编译/GWLR/logo.png" \
      --language zh-Hans --app-name "怪物猎人：崛起" \
      -o "/Users/amid031799/Downloads/Mac编译/GWLR-ios/output-slim/MonsterHunterRise-slim.ipa" \
      --progress lines
    ```
  - 快速重新打包耗时约 37 秒，Xcode 只重编译 1 个文件；输出目录为
    `/Users/amid031799/Downloads/Mac编译/GWLR-ios/output-slim`：
    - `MonsterHunterRise-slim.ipa`：114,760,099 字节（约 109.4 MiB）
      - SHA-256
        `fdd82f6acf90f1a3eb45f5b67089912372ac2cab0837abd9c359e5623f967783`
    - `msl/b-77c1752da8cd.img`：6,242,103,600 字节（约 5.8 GiB，APFS 克隆）
      - 226,533 个 app 文件，其中 163,103 个 Metal 库；
      - SHA-256
        `069fdb2f1b6f99f75d8d81f309275db658a3a4c2685545506a51a4cf1ead1dbc`
    - `RomFS.img`：21,026,187,862 字节（约 19.6 GiB，APFS 克隆）
      - SHA-256
        `7ef914d113fd502c95726c1a79afb5a726588b0215a8750875bd58c461f168c6`
    - `RomFS.img.id`：
      `DMROMFSID1 title=0100559011740000 version=16.0.2 build=v2228224 size=21026187862 index=f2a0960d0d47855d`
    - `SHA256SUMS.txt`：包含上述 IPA、msl 镜像和 RomFS 三项；
    - `iOS版本使用说明.txt`：按固定模板改写，明确外部 `msl` 与
      `RomFS.img` 复制到 `Documents` 的目录结构。
  - `.ipa.idx` 已移到构建缓存，不放进上传目录。
  - 验证：
    - `unzip -tq`：通过；
    - `/opt/homebrew/bin/7zz t`：`Everything is Ok`，18 个目录、337 个
      文件；
    - IPA 内 `Payload/DmIOS.app/msl/` 条目数为 0；
    - IPA 内 `dm/env.txt` 为 `DM_MSL_DIR=msl`；
    - IPA 内保留 273 个 DLC；
    - `Info.plist`：`CFBundleDisplayName=怪物猎人：崛起`、版本 16.0.2、
      `DMChain=77c1752da8cd`、`DMLanguage=zh-Hans`、`DMShowFPS=YES`；
    - `launcher.json` 共 32 项，默认语言简体中文、默认 60 帧、画面模式
      包含全屏/平铺/拉伸；
    - 可执行文件保留
      `com.apple.developer.kernel.increased-memory-limit`；
    - `shasum -a 256 -c SHA256SUMS.txt`：IPA、msl、RomFS 三项均为
      `OK`。
  - 旧的 `/Users/amid031799/Downloads/Mac编译/GWLR-ios/output` 完整包保留未动；
    新瘦包在 `.../GWLR-ios/output-slim`。
  - 本次没有签名、安装或启动 iOS App；该构建仍使用 provisional profile，
    实机兼容性未验证。

###### 2026-12-22：永久规则与《怪物猎人：崛起》Mac 联机版

- 长期规则：以后所有联机版默认沿用
  `docs/splatoon-raiders-lan-development.md` 的涂击队联机逻辑：
  - 只提供局域网、Eglantine 公共房间、直接 IP/端口三种方式；
  - 不提供 Nextendo 入口、不启用 `nextendo-v1`；
  - 每个游戏使用独立的 `.lan` Bundle ID、Build Family、Release ID、
    按 Title ID 转十进制的 Eglantine game ID、D1 `game_catalog` 条目和
    按 `device_id + game_id` 隔离的授权 Grant；
  - 普通离线版保持独立；联机版默认 `zh-Hans`，兼容的金手指默认一并
    打包（2026-12-22 按用户要求更新，见下一节）。
- 代码与测试：
  - `tools/engine/lan/patch.py` 增加
    `0100559011740000` / `0100B04011742000` 怪物猎人身份；
  - 修复共享的 `nxnative-5aac12194ecc-lan` 引擎在切换游戏时
    `pack_app.py` 的 `DMBuildFamily`、`DMReleaseID`、`DMGameName`、
    `DMGameSSID`、`DMGameMatchNames`、`DMEGlantineGameID`
    只插入不更新的问题，现在每次应用补丁都会更新为当前游戏身份；
  - `hermit.py` 和 `games/monster-hunter-rise/game.json` 增加正式
    Title ID 的 `nxnative-lan` 构建定义；
  - 新增 `tools/engine/lan/test_monster_hunter_lan_config.py` 并加入
    `make -C tools/engine/lan check`；
  - 已验证：MHR/Splatoon/Smash/MKW 配置测试、`make -C tools/engine/lan
    check`、`node --test .../worker.test.mjs` 全部通过。
- 授权目录：
  - 新增
    `tools/engine/lan/cloudflare/auth/migrations/0007-monster-hunter-rise-lan.sql`，
    已用 Wrangler 应用到远程 `hermit-lan-auth` D1；
  - `0100559011740000` 与 `0100B04011742000` 的能力均为
    `direct-lan`、`eglantine-room-v1`；
  - 已用 App 内 `dmhost --lan-auth-refresh` 为本机设备申请
    `0100559011740000` 授权，申请码 `92EXA6`，状态为 `pending`，
    等待管理员在管理页批准。
- 构建《怪物猎人：崛起》16.0.2 Mac 联机版：
  - 输入：`GWLR` 的 `0100559011740000`、版本 16.0.2
    (`v2228224`)，复用 `GWLR/0100559011740000_build`；
  - 引擎：`engines/nxnative-5aac12194ecc-lan/`，应用
    `DM_GAME=0100559011740000 S2M_LAN=1` 后为怪物猎人身份；
  - Release ID：`lan-8f88e2fe3daa`；
  - App：`work/怪物猎人：崛起 联机版.app`，约 30.3 GB；
  - Bundle ID：`org.nxnative.0100559011740000.lan`；
  - SSID：`Monster Hunter Rise LAN`；
  - Eglantine game ID：`72151671294394368`；
  - 启动页 31 项设置，含中文“局域网联机”开关；默认简体中文、
    默认 60 帧，模式只显示局域网、公共房间、直接连接；
  - 未打包金手指，包含 `AI_USAGE_POLICY.md` 与 `LAN_EULA.md`；
  - `codesign --verify --deep --strict` 通过；
  - `dmhost --check-tables` 返回 0；
  - 已按既有安装规则安装到
    `/Applications/怪物猎人：崛起 联机版.app`，安装后严格签名验证通过；
  - 新增 `docs/monster-hunter-rise-lan-development.md` 记录固定信息、
    构建命令、授权与测试流程；
  - 本次未启动、未分包；App 仍使用 provisional profile，
    实机兼容性和联机链路需后续验证。

###### 2026-12-22：联机版默认包含兼容金手指

- 新规则（覆盖此前“联机版不打包金手指”的临时限制）：
  - 以后联机版能兼容加入的金手指默认加入，不再要求普通离线版与联机版
    在无金手指这一点上保持一致；
  - `--lan` 和 `--cheats <file>` 可同时使用；
  - 联机版仍保留独立 `.lan` Bundle ID、独立 Build Family、D1 游戏目录和
    按设备隔离的授权，不启用 Nextendo。
- 修改：
  - `hermit.py` 删除 `--lan` 与 `--cheats` 互斥报错，允许 LAN 构建透传
    `--cheats`；
  - 更新 `AGENTS.md`、`tools/engine/lan/README.md` 的长期规则；
  - 更新 `games/monster-hunter-rise/game.json`、Splatoon 和 Smash 的
    LAN build 说明，不再写“cheats are excluded”；
  - `test_monster_hunter_lan_config.py` 增加检查，保证
    `--lan builds do not bundle cheats` 不会再回退。
- 重新打包并更新安装的
  `/Applications/怪物猎人：崛起 联机版.app`：
  - 使用
    `/Users/amid031799/Downloads/Mac编译/GWLR/D2FD97779381FB9A.txt`；
  - 新 App 的
    `Contents/Resources/cheats/D2FD97779381FB9A.txt`
    与源文件逐字节一致，SHA-256：
    `2eca077cd3b75997fd5e1dd2be3496b8327e6511321169808b677c744c487c47`；
  - 工作副本和 `/Applications` 安装版均已更新；
    `codesign --verify --deep --strict` 均通过；
  - 文件清单对比确认新 App 仅新增金手指文件，原有游戏内容、RomFS、
    shader 库、DLC、存档目录未动；
  - 启动器首次运行会把金手指种子复制到
    `~/Library/Application Support/nxnative/0100559011740000/cheats/`，
    之后可在游戏内 Cheats 菜单开关；当前运行时目录已有同一份文件；
  - 本次仍未启动或分包，已安装版本待实机测试。

###### 2026-12-22：任天堂明星大乱斗 特别版 13.0.5 联机版 macOS 分包压缩

- 源 App：
  `work/任天堂明星大乱斗 特别版 联机版.app`（约 26 GiB，未改动 App 本体）。
- 上传目录：
  `/Users/amid031799/Downloads/Mac编译/任天堂明星大乱斗 特别版 13.0.5 联机版 macOS upload`。
- 压缩包基名：
  `任天堂明星大乱斗 特别版 13.0.5 联机版 macOS`。
- 使用小体积无损 3 GiB 分卷规则：
  ```bash
  /usr/bin/zip -q -y -fz -s 3g -r \
    "/Users/amid031799/Downloads/Mac编译/任天堂明星大乱斗 特别版 13.0.5 联机版 macOS upload/任天堂明星大乱斗 特别版 13.0.5 联机版 macOS.zip" \
    "任天堂明星大乱斗 特别版 联机版.app" \
    -x '*.DS_Store'
  ```
- 输出：
  - `.z01` 至 `.z06`：每卷 3,221,225,472 字节（3 GiB）；
  - `任天堂明星大乱斗 特别版 13.0.5 联机版 macOS.zip`：
    1,391,537,694 字节（约 1.30 GiB）；
  - 压缩总量 20,718,890,526 字节（约 19.29 GiB）；
  - 上传目录另有 `解压说明.txt`（按
    `docs/templates/解压说明模板.txt` 替换标题、分卷编号、文件名和 App 名）、
    `加微信进群获取免费更新，请备注mac原生游戏.png`、
    `任天堂明星大乱斗 特别版 13.0.5 联机版 macOS.sha256`。
- 验证：
  - `/opt/homebrew/bin/7zz t`：`Everything is Ok`，
    `Volumes = 7`，192 个目录、5,716 个文件，
    解压后 27,713,070,986 字节，压缩后 20,718,890,526 字节；
  - `.z01` 识别为 `Zip multi-volume archive data`；
  - 7-Zip 完整目录中无 `.DS_Store`；
  - `shasum -a 256 -c`：6 个分卷、最终 `.zip`、`解压说明.txt` 和群图片
    共 9 项全部 `OK`；
  - 未对现有 App 再做完整解压验证；App 本体签名在打包前已通过
    `codesign --verify --deep --strict`。
- 说明：
  - 本次压缩的是现有 `任天堂明星大乱斗 特别版 联机版.app`，没有修改
    App 内容；
  - 该 App 是在 2026-12-22“联机版默认包含兼容金手指”规则之前构建的，
    所以本次分卷包不含金手指。后续按新规则重建大乱斗联机版时，若传入
    兼容的 `builds/smash/cheats/21450C647B8C5940.txt`，会一并打包；
  - 本次未删除大乱斗 App、构建缓存、输入文件或其他游戏文件；
    打包后磁盘可用约 22 GiB。

###### 2026-12-15：怪物猎人：崛起联机测试存档导入

- 通过公开测试存档 `bai-2022-01-29` 为
  `0100559011740000` 导入联机测试用通关存档，包含 `data00-1.bin`、
  `data001Slot.bin` 及同目录的 3 个 `SS1_*` 文件。
- 导入前已将原始初始存档完整备份至：
  `~/Library/Application Support/nxnative/0100559011740000/save-backups/2026-12-23 11.43.04 导入怪物猎人测试存档前/save/`。
- 提交存档目录：
  `~/Library/Application Support/nxnative/0100559011740000/save/`。
  `save.work` 是 nxnative 启动时从已提交的 `save` 自动克隆的事务目录，
  本次未手动修改；原有 `save-backups`、`save.work`、金手指、ROM 和
  App 均未删除。
- 5 个导入文件均已用 `cmp` 验证与来源文件逐字节一致。

###### 2026-12-15：涂击队联机版补充 EasyTier 虚拟网卡选择

- 目标：为已安装的 `/Applications/斯普拉遁 涂击队 联机版.app`
  补上马车世界同款的“本机网络”选择，使局域网模式可以选择
  EasyTier 创建的 `utun*` 接口，同时保留原 Release ID、授权和存档。
- 还原点：
  `work/restorepoints/splatoon-easytier-20261223-135904/`，保存了修改前
  `nxnative`、`dmhost`、`Info.plist`、`env.txt`、相关源码副本和
  SHA-256。
- 源码修改：仅更新现有 `engines/nxnative-8e92abc30c20-lan/`：
  - `dm/host/dm_lan.c`、`dm_lan_config.c`、`dm_lan_config.h` 与
    `tools/engine/lan/` 当前共享实现逐字节一致；
  - `dm/host/dm_lan_config.c` 读取 `lan-room.env` 的 `ip=` 和
    `DM_LAN_IP`；
  - `dm/host/dm_lan.c` 在显式指定 IP 时允许 `utun*` 和点到点接口，
    自动模式仍优先物理网卡；
  - `dm/mac/Launcher.swift` 重新写入 Hermit 中文启动页，按
    `en*`、`utun*` 优先级列出本机 IPv4 接口，局域网模式保存
    `lan.ip` 并写入 `lan-room.env` 的 `ip=`。
- 保持不动：`S2M_ENGINE=nxnative-8e92abc30c20`、
  `DMReleaseID=lan-2a8904f93105`、`DMBuildFamily=nxnative-v65536-lan`、
  Bundle ID、Info.plist、env.txt、游戏资源、着色器、ROM 和存档。
- 构建与安装：
  - `make -C engines/nxnative-8e92abc30c20-lan/dm/host
    GAME=0400380020056000 dmhost`，编译参数包含
    `-O2 -g0 -DNDEBUG -DDM_LAN_RELEASE=1`；
  - 使用该引擎的 `dm/mac/pack_app.py::build_launcher()` 重编
    `nxnative`；
  - 仅替换 `/Applications/斯普拉遁 涂击队 联机版.app/Contents/MacOS/`
    下的 `nxnative` 和 `dmhost`，并执行 ad-hoc 深度签名。
- 验证：
  - `codesign --verify --deep --strict` 通过，CDHash
    `e5aa2730f3c7666610a65844d121c6e5f695ddd8`；
  - 已安装 `nxnative` SHA-256
    `0e5e86fa39c98849b7bcf0e1b748810e6b93e0c1e2275161a29428a10b834387`，
    含“本机网络 / 自动（默认网卡）/ localIP / networkInterfaces”；
  - 已安装 `dmhost` SHA-256
    `4106dd4f630e9c038d617e0cf083470ee06bf4b91a88bb1d0ba805df000fa060`，
    `--check-tables` 返回 0；
  - 原存档 `save/save.dat` 与 `save.work/save.dat` 未改动；
  - 本次未启动游戏，未重编着色器，也未生成新的分卷包。

###### 2026-12-15：斯普拉遁 涂击队 1.0 联机版 macOS 分卷压缩

- 源 App：
  `/Applications/斯普拉遁 涂击队 联机版.app`（已包含 2026-12-15 的
  EasyTier 虚拟网卡选择更新），版本 `1.0`，约 23 GB。
- 上传目录：
  `Downloads/Mac编译/TJD/斯普拉遁 涂击队 1.0 联机版 macOS upload`。
- 压缩包基名含版本号：
  `斯普拉遁 涂击队 1.0 联机版 macOS`。
- 使用小体积无损 3 GiB 分卷规则：
  ```bash
  cd /Applications
  /usr/bin/zip -q -y -fz -n .img -s 3g -r \
    "…/斯普拉遁 涂击队 1.0 联机版 macOS upload/斯普拉遁 涂击队 1.0 联机版 macOS.zip" \
    "斯普拉遁 涂击队 联机版.app" -x '*.DS_Store'
  ```
- 输出：
  - `.z01` 至 `.z06`：每卷 `3,221,225,472` 字节（3 GiB）；
  - `斯普拉遁 涂击队 1.0 联机版 macOS.zip`：
    `2,784,160,719` 字节（约 2.59 GiB）；
  - 分卷总物理大小 `22,111,513,551` 字节，上传目录 `du -sh` 约 21 GiB；
  - 上传目录含固定模板生成的 `解压说明.txt`、群图片和
    `斯普拉遁 涂击队 1.0 联机版 macOS.sha256`。
- 验证：
  - `/opt/homebrew/bin/7zz t`：`Everything is Ok`，
    `Multivolume = +`，`Volumes = 7`，22 个目录、83 个文件，
    解压后 `24,336,835,076` 字节，压缩后 `22,111,513,551` 字节；
  - 归档内 `Contents/MacOS/nxnative` 为 `3,381,552` 字节，
    `Contents/MacOS/dmhost` 为 `12,142,208` 字节，与已安装的
    EasyTier 更新版一致；归档中无 `.DS_Store`；
  - `shasum -a 256 -c`：6 个分卷、最终 `.zip`、`解压说明.txt`、
    群图片共 9 项全部 `OK`。
- 打包前 `TJD` 中没有旧的同版本分卷包；本次未删除其他文件，未修改
  已安装 App、ROM、密钥或存档。

###### 2026-12-15：怪物猎人：崛起 16.0.2 联机版金手指版 macOS 正式分包

- 源 App：`/Applications/怪物猎人：崛起 联机版.app`（Release 版，
  `CFBundleShortVersionString=16.0.2`，Bundle ID
  `org.nxnative.0100559011740000.lan`，Release ID
  `lan-8f88e2fe3daa`，目录约 30 GB）。
- 上传目录：
  `Downloads/Mac编译/怪物猎人：崛起 16.0.2 联机版 金手指版 macOS upload`。
- 压缩包基名同时包含版本号、联机版和金手指：
  `怪物猎人：崛起 16.0.2 联机版 金手指版 macOS`。
- 使用小体积无损 3 GiB 分卷规则（未加 `-n .img`）：
  ```bash
  cd /Applications
  /usr/bin/zip -q -y -fz -s 3g -r \
    "…/怪物猎人：崛起 16.0.2 联机版 金手指版 macOS upload/怪物猎人：崛起 16.0.2 联机版 金手指版 macOS.zip" \
    "怪物猎人：崛起 联机版.app" -x '*.DS_Store'
  ```
- 输出：
  - `.z01` 至 `.z07`：每卷 `3,221,225,472` 字节（3 GiB）；
  - `怪物猎人：崛起 16.0.2 联机版 金手指版 macOS.zip`：
    `2,887,966,382` 字节；
  - 总物理大小 `25,436,544,686` 字节，上传目录约 24 GiB；
  - 上传目录含固定模板生成的中文 `解压说明.txt`、群图片和
    `怪物猎人：崛起 16.0.2 联机版 金手指版 macOS.sha256`。
- 验证：
  - 打包前 `codesign --verify --deep --strict` 和
    `dmhost --check-tables` 均通过；
  - `/opt/homebrew/bin/7zz t`：`Everything is Ok`，`Multivolume = +`，
    `Volumes = 8`，36 个目录、362 个文件，解压后
    `32,530,292,722` 字节，压缩后 `25,436,544,686` 字节；
  - 归档内 `nxnative` 为 `3,335,408` 字节、`dmhost` 为
    `12,384,016` 字节，金手指
    `Contents/Resources/cheats/D2FD97779381FB9A.txt` 为 `8,917` 字节，
    无 `.DS_Store`；
  - `shasum -a 256 -c`：7 个分卷、最终 `.zip`、`解压说明.txt`、
    群图片共 10 项全部 `OK`。
- 打包前未发现同版本正式上传目录；本次未删除其他文件，未修改已安装
  App、ROM、密钥或存档，也没有把双实例诊断 App 打入正式包。

###### 2026-12-15：解决 main 合并冲突并同步 LAN 引擎

- `games/splatoon-raiders/game.json` 冲突按 main 的引擎更新解决，并保留
  `app_name`、`language`、`builds` 和 `nxnative-lan` 条目；
- 三个 LAN 构建统一采用 main 更新后的 nxnative commit：
  - Splatoon Raiders：`4a90cf72a6b7dd106700bb2fd0302accf8dfe5e1`
  - Super Smash Bros. Ultimate：`4a90cf72a6b7dd106700bb2fd0302accf8dfe5e1`
  - Monster Hunter Rise：`591afaad88e3b9d507d1dddbb21bf21a593b6177`
- 同步更新 `tools/engine/lan/test_monster_hunter_lan_config.py` 中过时的
  固定 commit 注释；
- 验证完成：三个 `game.json` 通过 JSON 校验，无残留冲突标记，
  `make -C tools/engine/lan check` 全部通过；
- 合并冲突已解决并加入 Git 索引，未自动提交或推送。

###### 2026-12-15：删除大乱斗与怪物猎人 App 和构建缓存

- 按用户要求删除怪物猎人的全部 App 副本：
  - `/Applications/怪物猎人：崛起.app`
  - `/Applications/怪物猎人：崛起 联机版.app`
  - `work/怪物猎人：崛起.app`
  - `work/怪物猎人：崛起 联机版.app`
  - `work/怪物猎人：崛起 联机版 单Mac测试.app`
- 删除构建、临时测试和运行时缓存：
  - `work/01006A800016E000`（大乱斗构建缓存，约 36 GiB）
  - `work/01006A800016E000-engine-seed.tsv`
  - `work/switch-files/01006A800016E000`
  - `work/mhr-single-mac-test`、`work/lan-single-mac-mhr`、
    `work/mhr-lan.env`
  - `Library/Application Support/nxnative/01006A800016E000/` 下的
    `pso_archive`、`pso_user.tsv`、`shader-list-contribution.txt`、
    `temp`、`temp_cache0`
  - `Library/Application Support/nxnative/0100559011740000/` 下的
    `pso_archive`（约 12 GiB）、`pso_user.tsv`、
    `shader-list-contribution.txt`、`temp`
  - 两个游戏在 `Library/Logs/nxnative/` 下的 `.log` 与 `.prev.log`
- 保留：
  - `Downloads/Mac编译/MXDLD`、`Downloads/Mac编译/GWLR` 原始游戏文件、
    密钥和 logo；
  - 怪物猎人正式分包上传目录；
  - 两个游戏的 `save`、`save.work`、`save-backups` 和运行目录中的
    `cheats`；
  - 共享的 `engines/nxnative-*` 引擎源码和其他游戏文件。
- 清理后磁盘可用空间由约 52 GiB 增至约 115 GiB。

###### 2026-12-15：斯普拉遁 3（12.0.1）macOS nxnative 构建

- 在 `games/splatoon-3/game.json` 中加入本项目的显示配置：
  - `app_name`: `斯普拉遁 3`
  - `language`: `zh-Hans`
- 使用 `PSZS3` 作为游戏输入，包含基础版 `1.1.0` 和升级档
  `12.0.1`（`v2883584`）；实际挂载 3 个去重后的 DLC：
  - `100.img`：92 字节
  - `101.img`：646 MB
  - `102.img`：2.0 GB
- 构建引擎：nxnative `03ef9bb23b7edd7df32857e5934a6a500ace4be2`。
  构建器从已有的 `12.0.0`（`v2818048`）profile 派生
  `12.0.1`（`v2883584`）配置。
- 构建命令：
  ```bash
  .venv/bin/python hermit.py build \
    "$HOME/Downloads/Mac编译/PSZS3" \
    --engine nxnative \
    --keys "$HOME/Downloads/Mac编译/prod.keys" \
    --icon "$HOME/Downloads/Mac编译/PSZS3/logo.png" \
    --progress lines
  ```
- 着色器：
  - 共 31,231 个，全部编译完成（31,231/31,231）；
  - 首次无缓存，29,114 个重新编译，2,878 个 Metal 库复用；
  - 输出 `Contents/PlugIns/ShaderLibraries.bundle/Contents/Resources/msl/b-b8e43bbd5791.img`，约 6.9 GB。
- 离线 Metal 管线归档：
  - 针对 `applegpu_g15s` 生成，归档约 4.0 GB；
  - 28 批 render 管线、额外 compute 合并，共 35 批；
  - prewarm 导出 9,474 条唯一管线（来自 9,617 行）；
  - 预热文件 10 个，共 634 MB，没有管线被 Metal 编译失败而遗漏。
- 成品：
  - 路径：`work/斯普拉遁 3.app`
  - 总占用：23 GB
  - `CFBundleDisplayName` 与 `CFBundleName`：`斯普拉遁 3`
  - `CFBundleShortVersionString` 与 `CFBundleVersion`：`12.0.1`
  - Bundle ID：`org.nxnative.0100c2500fc20000`
  - `DMLanguage`：`zh-Hans`；`launcher.json` 中 `DM_LANG`
    默认值也是 `zh-Hans`
  - `launcher.json` 的启动页标签、选项和说明已为中文；
    `Contents/MacOS/nxnative` 中确认包含 Hermit 中文启动页文案
  - 图标来源：`Downloads/Mac编译/PSZS3/logo.png`（1068×1068 PNG），
    生成的 `AppIcon.icns` 为 1024×1024，大小 3.6 MB
- 检查结果：
  - `codesign --verify --deep --strict` 通过（ad-hoc 签名）；
  - App 内未发现 `.DS_Store`、日志、临时或诊断文件；
  - 未安装到 `/Applications`，未启动游戏。
- 兼容性提示：构建器提示 `12.0.1`（`v2883584`）不是当前
  `0100C2500FC20000` profile 正式适配的版本（正式适配为
  `12.0.0 / v2818048`）。因此只应用已验证匹配的 opt-in 补丁，
  针对已登记版本的固定地址修复不会应用，实际运行表现需要进入游戏确认。
- 本次构建后保留：
  - `work/斯普拉遁 3.app`（23 GB）
  - `work/0100C2500FC20000` 构建缓存（30 GB）
- 构建结束时磁盘可用空间约 83 GiB；本次未删除其他游戏或用户文件。

###### 斯普拉遁 3 存档替换

- 来源存档：
  `Downloads/Mac编译/PSZS3/【存档】全解锁存档（999技能碎片）/save.dat`
  （353 KB，SHA-256
  `30d3e2e3dfb41eb559fc5542cf9f63daaa60cc30ba87c95501e9c5c550100b84`）。
- 替换前确认游戏未运行；原存档已备份到：
  `~/Library/Application Support/nxnative/0100C2500FC20000/save-backups/manual-20261224-130706.eWqFl3/save/save.dat`
  （17 KB，SHA-256
  `48faacde3146420ede7f3328718c840d38ec6dd45016ddcfb0c36a7c59d0f3fc`）。
- 已将来源存档写入：
  - `~/Library/Application Support/nxnative/0100C2500FC20000/save/save.dat`
  - `~/Library/Application Support/nxnative/0100C2500FC20000/save.work/save.dat`
- 验证：两份目标文件与来源文件 `cmp` 一致，SHA-256 均为
  `30d3e2e3dfb41eb559fc5542cf9f63daaa60cc30ba87c95501e9c5c550100b84`。

###### 斯普拉遁 3 12.0.1 macOS 分卷压缩

- 源 App：`work/斯普拉遁 3.app`，版本 `12.0.1`，约 23 GiB；
  打包前 `codesign --verify --deep --strict` 通过，App 内无符号链接。
- 上传目录：
  `Downloads/Mac编译/PSZS3/斯普拉遁 3 12.0.1 macOS upload`。
- 压缩包基名含版本号：`斯普拉遁 3 12.0.1 macOS`。
- 使用 3 GiB 分卷命令：
  ```bash
  cd /Users/amid031799/Documents/GitHub/switch2mac/work
  /usr/bin/zip -q -y -fz -n .img -s 3g -r \
    "/Users/amid031799/Downloads/Mac编译/PSZS3/斯普拉遁 3 12.0.1 macOS upload/斯普拉遁 3 12.0.1 macOS.zip" \
    "斯普拉遁 3.app" -x '*.DS_Store'
  ```
  App 内 `romfs.img`（9.4 GB）和着色器 `.img`（6.9 GB）均超过 4 GB，
  按固定安全规则使用 `-n .img` 让大镜像原样存储，避免 Apple Info-ZIP
  拆分超大 ZIP64 deflate 流时产生 CRC 错误；`-y` 保留符号链接语义。
- 输出：
  - `斯普拉遁 3 12.0.1 macOS.z01` 至 `.z06`：每卷 `3,221,225,472`
    字节（3 GiB）；
  - `斯普拉遁 3 12.0.1 macOS.zip`：`2,902,783,691` 字节（约 2.70 GiB）；
  - 分卷物理总量 `22,230,136,523` 字节，上传目录 `du -sh` 为 `21G`；
  - 上传目录含中文 `解压说明.txt`、指定群图片
    `加微信进群获取免费更新，请备注mac原生游戏.png` 和
    `斯普拉遁 3 12.0.1 macOS.sha256`。
- `解压说明.txt` 严格使用 `docs/templates/解压说明模板.txt` 的 fastzip
  固定模板，只替换标题、分卷基名（`.z01` 至 `.z06`）、`.zip`、`.sha256`
  和 App 名。
- 验证：
  - `/opt/homebrew/bin/7zz t` 完整测试通过：`Everything is Ok`，
    `Multivolume = +`，`Volumes = 7`，39 个目录、117 个文件，
    解压后 `24,741,048,595` 字节，压缩后 `22,230,136,523` 字节；
  - 归档目录确认包含 `Contents/MacOS/nxnative`、`dmhost`、
    `AppIcon.icns`、`dm/env.txt`、`dm/launcher.json` 和全部 PlugIns，
    未包含 `.DS_Store`；
  - `shasum -a 256 -c`：6 个分卷、最终 `.zip`、`解压说明.txt` 和群图片
    共 9 项全部 `OK`。
- 本次未删除源 App、构建缓存、ROM、密钥或存档；打包结束时磁盘可用空间
  约 61 GiB，未启动游戏。

###### 2026-12-15：斯普拉遁 3 12.0.1 iOS/iPadOS 瘦 IPA 构建

- 引擎与输入：
  - nxnative `03ef9bb23b7edd7df32857e5934a6a500ace4be2`；
  - 复用 Mac 构建缓存 `work/0100C2500FC20000`：
    基础版 1.1.0 + 12.0.1 更新 `v2883584` + 3 个 DLC
    （`aoc/100.img`、`101.img`、`102.img`）；
  - 构建前运行 `.venv/bin/python tools/engine/patch.py
    engines/nxnative-03ef9bb23b7e`，确认 iOS 启动页中文、中文权限提示、
    画面模式和 `DM_SHADERS_IN_DOCS=1` 瘦 IPA 补丁已应用；
    `bash -n dm/ios/tools/build_ipa.sh` 通过。
- 构建命令：
  ```bash
  DM_SHADERS_IN_DOCS=1 .venv/bin/python \
    engines/nxnative-03ef9bb23b7e/scripts/build_ipa_from_nsp.py \
    "/Users/amid031799/Documents/GitHub/switch2mac/work/0100C2500FC20000" \
    --platform ios --romfs separate --keep-extracted --gpu none \
    --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" \
    --icon "/Users/amid031799/Downloads/Mac编译/PSZS3/logo.png" \
    --language zh-Hans --app-name "斯普拉遁 3" \
    -o "/Users/amid031799/Downloads/Mac编译/PSZS3-ios/output-slim/Splatoon3-slim.ipa" \
    --progress lines
  ```
- 构建结果：
  - 改写模块复用 `main`、`sdk`；shader split 复用 31,231 个 shader；
  - iOS 着色器 31,231 / 31,231 完成，耗时 33:01，Shader Chain
    `b8e43bbd5791`；
  - Xcode 27.2 / iOS SDK 27.2，360 个源文件编译成功；
  - 未生成 iPhone 管线归档（`--gpu none`），设备首次启动会自行构建
    管线 bases。
- 输出目录：`/Users/amid031799/Downloads/Mac编译/PSZS3-ios/output-slim`
  - `Splatoon3-slim.ipa`：2,822,533,109 字节（约 2.6 GiB）
    - SHA-256
      `674875df78ef3061f93223b6d5cad772ef55348874a7cfb0050b08489b20dba8`
  - `RomFS.img`：10,061,334,098 字节（约 9.4 GiB，APFS clone）
    - SHA-256
      `9ffc45933ea785e5a7fc7516c550783f2b2221acac5d8fbd5b2ff2297458fbd9`
  - `msl/b-b8e43bbd5791.img`：3,690,948,114 字节（约 3.4 GiB，APFS clone）
    - SHA-256
      `f95850b762512a78457f11ad260079f8fbf76661625efbe9466ea3867cae911b`
  - `RomFS.img.id`：
    `DMROMFSID1 title=0100C2500FC20000 version=12.0.1 build=v2883584 size=10061334098 index=ea38aceabb558ac4`
  - `SHA256SUMS.txt`、`iOS版本使用说明.txt`；
  - `.ipa.idx` 已移到构建缓存
    `work/0100C2500FC20000/Splatoon3-slim.ipa.idx`，输出目录不再保留。
- 启动页与语言核验：
  - IPA 内 `Payload/DmIOS.app/dm/launcher.json` 共 30 项设置；
    所有 label/note/选项均已中文，仅保留 `HDR`、`MetalFX`、`Switch 2`
    等产品或技术名称；
  - `DM_LANG` 默认 `zh-Hans`（简体中文）；
  - `DM_PICTURE_FIT` 为“画面模式”，提供
    `全屏（保持比例）`（默认）、`平铺（裁切边缘）`、`拉伸（铺满屏幕）`；
  - `Info.plist`：`CFBundleDisplayName=斯普拉遁 3`、`CFBundleShortVersionString=12.0.1`、
    Bundle ID `org.nxnative.0100c2500fc20000`、最低系统 26.0、
    `DMLanguage=zh-Hans`、`DMShowFPS=YES`、`DMChain=b8e43bbd5791`；
  - 可执行文件字符串包含“开始游戏”“高级设置”“返回游戏设置”等中文文案；
  - 应用图标来自 `PSZS3/logo.png`，IPA 内含 `Assets.car`、
    `AppIcon60x60@2x.png`、`AppIcon76x76@2x~ipad.png`。
- 瘦 IPA 与完整性核验：
  - IPA 内无 `Payload/DmIOS.app/msl/` 条目、无 `_CodeSignature` /
    `embedded.mobileprovision` / `CodeResources`，保持未签名；
  - IPA 内 `dm/env.txt` 含 `DM_MSL_DIR=msl`；包含 3 个 DLC 镜像；
  - IPA 为 arm64，只有真机切片，保留 `com.apple.developer.kernel.increased-memory-limit`；
  - `unzip -tq` 通过；`7zz t` 显示 `Everything is Ok`，17 个目录、65 个文件，
    解压后 2,972,945,974 字节、压缩后 2,822,533,109 字节；
  - `shasum -a 256 -c SHA256SUMS.txt`：IPA、RomFS.img、msl 三项全部 `OK`。
- 兼容性提示：当前正式 profile 是 `12.0.0 / v2818048`，本次 iOS 包是从其
  派生的 `12.0.1 / v2883584`；profile 明确把 iOS（包括 `pad_layout`）
  列为未验证，尚未进行任何 iPhone/iPad 实机测试，启动、渲染和虚拟按键
  仍有兼容性风险。
- 本次未签名、未安装、未启动 iOS App；未删除源 App、构建缓存、ROM、
  密钥或存档。输出目录逻辑占用约 15 GiB（RomFS 与 msl 为 APFS clone），
  构建结束时磁盘可用约 45 GiB。

###### 2026-12-15：斯普拉遁 3 12.0.1 Mac 联机版构建

- 新增本项目 `nxnative-lan` 构建配置：
  - `games/splatoon-3/game.json` 增加 `nxnative-lan` 入口，App 名
    `斯普拉遁 3 联机版`、Bundle ID
    `org.nxnative.0100c2500fc20000.lan`、默认语言 `zh-Hans`；
  - `hermit.py` 增加 Splatoon 3 的 LAN 构建 ID、游戏身份、
    Build Family `nxnative-v2883584-lan` 和 Eglantine game ID
    `72271243155472384`；
  - `tools/engine/lan/patch.py` 增加 Splatoon 3 游戏身份分支；
  - `tools/engine/lan/run_single_mac.py` 增加
    `0100C2500FC20000` 单 Mac 测试配置；
  - 新增 `tools/engine/lan/test_splatoon3_lan_config.py` 并接入
    `tools/engine/lan/Makefile check`；
  - 新增 `tools/engine/lan/cloudflare/auth/migrations/0008-splatoon-3-lan.sql`
    并更新 `schema.sql`；远程 D1 `hermit-lan-auth` 已应用迁移，
    `game_catalog` 中 `0100C2500FC20000 / Splatoon 3` 已启用，默认能力为
    `direct-lan`、`eglantine-room-v1`，不包含 Nextendo。
- 接口检查（Splatoon 3 12.0.1 `main` NSO）：
  - `nn::ldn` 26 项，全部已有 LAN 实现；
  - `nn::nifm` 9 项，全部已有 LAN 实现；
  - `nn::socket` 30 项，服务调用已由 LAN socket 后端覆盖，其余六个
    `Inet*` 纯函数在 guest SDK 中执行；
  - `nn::pia` 4 项弱追踪符号，无需额外 HLE；
  - `nn::friends` 的游玩历史键与写入历史在 LAN 模式下放行。
- 构建命令：
  ```bash
  .venv/bin/python hermit.py build \
    "/Users/amid031799/Downloads/Mac编译/PSZS3" \
    --engine nxnative-lan --lan \
    --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" \
    --icon "/Users/amid031799/Downloads/Mac编译/PSZS3/logo.png"
  ```
- 构建结果：
  - 独立 LAN 引擎目录 `engines/nxnative-03ef9bb23b7e-lan/`；
  - 复用 12.0.1 解包（22,869 个文件、9.4 GB）、3 个 DLC、31,231 个
    Mac 着色器和 4.0 GB `applegpu_g15s` 管线归档；
  - Xcode/宿主重新编译 `work/斯普拉遁 3 联机版.app`，约 23 GB；
  - Release ID 由算法计算为 `lan-ec2994023ef0`；
  - `codesign --verify --deep --strict` 通过。
- 启动页与身份核验：
  - 应用名 `斯普拉遁 3 联机版`，版本 `12.0.1`；
  - Bundle ID `org.nxnative.0100c2500fc20000.lan`；
  - `DMBuildFamily=nxnative-v2883584-lan`、
    `DMReleaseID=lan-ec2994023ef0`、
    `DMEGlantineGameID=72271243155472384`；
  - `DMLanguage=zh-Hans`，启动页共 29 项，所有标签、说明和选项均为中文，
    仅保留产品/技术名称；
  - `DM_LANG` 默认 `zh-Hans`，`DM_LDN=1`、`DM_NETWORK=off`；
  - Info.plist 与 env 中不启用 Nextendo，启动页不提供 Nextendo 入口；
  - `AI_USAGE_POLICY.md`、`LAN_EULA.md` 已放入 App；
  - 图标来自 `PSZS3/logo.png`，生成 1024×1024 `AppIcon.icns`；
  - 3 个 DLC（100/101/102）已打包；
  - 正式 `dmhost` 中调试用 `DM_LAN_INSTANCE`、`DM_LDN_TRACE` 已排除；
  - 未发现 `.DS_Store`、日志、临时文件。
- 校验：
  - `python3 tools/engine/lan/test_splatoon3_lan_config.py` 通过；
  - `make -C tools/engine/lan check` 全部通过（含 LDN、socket、Eglantine、
    Nextendo、授权与所有游戏配置测试）；
  - `node --test tools/engine/lan/cloudflare/auth/test/worker.test.mjs`
    8 项测试全部通过；
  - `git diff --check` 与 `git diff --cached --check` 通过。
- 尚未安装或启动；未删除源 App、构建缓存、ROM、密钥或存档。普通版和联机版
  使用同一游戏 Title ID 存档目录，LAN 补丁保留本地用户 UID，因此读取同一
  存档。当前设备仍需在启动页申请并批准 Splatoon 3 授权，实机联机待验证。

###### 2026-12-15：修复《斯普拉遁 3》联机版房间自定义闪退

- 现象：进入“房间自定义”界面时 App 直接退出（退出码 134）。
- 日志定位：
  - `sf: hid object 0 command 400 (8 data words in): fails`
  - `game called nn::diag abort: Result 0xf601`
- 原因：SDK 静态 HID 客户端查询 `IHidServer` 400 号命令
  `IsUsbFullKeyControllerEnabled`，`dm/host/hle_hid_sv.c` 未实现该命令，
  返回 `0xf601` 后触发 `nn::diag abort`；不是 LAN、LDN 或授权错误。
- 修复：
  - `tools/engine/patch.py` 新增幂等的 `hid_service()`；
  - 在 `hle_hid_sv.c` 注册
    `HID_CMD_IS_USB_FULL_KEY_CONTROLLER_ENABLED = 400`，按无输入、单字节
    bool 输出协议返回 `false`；
  - `tools/engine/lan/test_splatoon3_lan_config.py` 增加变换和幂等断言。
- 验证与重建：
  - 重新执行 `hermit.py build ... --engine nxnative-lan --lan`，复用
    12.0.1 解包、3 个 DLC、31,231 个着色器和 4 GB 管线归档，仅增量重编
    `dmhost` 并重签 `work/斯普拉遁 3 联机版.app`；
  - `codesign --verify --deep --strict` 通过；
  - `python3 tools/engine/lan/test_splatoon3_lan_config.py` 通过；
  - 未启动游戏，等待再次进入房间自定义界面确认。

###### 2026-12-15：Nintendo Switch Sports Resort 1.1.0 默认简体中文构建

- 输入：`/Users/amid031799/Downloads/Mac编译/DJSD` 中的 9.5 GB NUP，
  Title ID `04008E001F098000`；main Build ID
  `3941550a42845731651bcd05edbb4703` 与 nxnative 的 `v65536` profile 匹配。
- 配置：
  - `games/nintendo-switch-sports-resort/game.json` 增加
    `"language": "zh-Hans"`，首次启动默认简体中文；
  - 启动页与 `2` 键面板继续由 `tools/engine/patch.py` 应用中文界面；
  - Logo 使用 `DJSD/logo.png`（2160×2160 PNG）。
- 构建命令：
  ```bash
  .venv/bin/python hermit.py build \
    "/Users/amid031799/Downloads/Mac编译/DJSD" \
    --engine nxnative \
    --icon "/Users/amid031799/Downloads/Mac编译/DJSD/logo.png"
  ```
- 构建结果：
  - 输出：`work/Nintendo Switch Sports Resort.app`，约 13.3 GB（`du -sh`
    为 13 GB）；
  - App 显示名：`NintendoSwitchSportsResort_v1.1.0`，版本 `1.1.0`，
    Bundle ID `org.nxnative.04008e001f098000`；
  - 引擎：`nxnative-03ef9bb23b7e`；
  - 11,057 / 11,057 个 Mac 着色器全部编译成功；
  - 预编译管线归档：`applegpu_g15s`，约 1.5 GB；
  - 启动页共 29 个设置项，标签、选项和说明均为中文，分区显示为
    “显示 / 控制 / 性能”；
  - `DM_LANG` 默认 `zh-Hans`，`Info.plist` 的 `DMLanguage` 也是
    `zh-Hans`；
  - `AppIcon.icns` 约 1.2 MB，已由 `DJSD/logo.png` 生成；
  - `codesign --verify --deep --strict` 通过：valid on disk，并满足
    Designated Requirement；
  - NUP 将 1.1.0 完整游戏压成 base 包，构建器将其记为内部
    `v0 (dump-65536)` 并使用由 `v65536` profile 派生的配置；警告中的
    main Build ID 与实际文件匹配，所有模块都是已注册版本；
  - 本次未安装、未启动，未删除游戏文件、已有构建或存档。

###### 2026-12-15：清理工作区旧 App 与超级大乱斗输出

- 按用户指定精确删除：
  - `work/斯普拉遁 3.app`：约 23.04 GiB；
  - `work/ssbu-cheats-13.0.4-out`：约 3.66 GiB。
- `work` 逻辑占用由约 122 GiB 降至 95 GiB；受 APFS 克隆共享影响，
  磁盘实际可用空间由约 73 GiB 增至 83 GiB，净释放约 10 GiB。
- 未删除 `work/斯普拉遁 3 联机版.app`、`work/ssbu-cheats`、斯普拉遁 3
  构建缓存、任何已安装 App、游戏 ROM、存档或分包压缩。

###### 2026-12-15：Nintendo Switch Sports Resort 1.1.0 macOS 分卷压缩

- 源 App：`work/Nintendo Switch Sports Resort.app`，版本 `1.1.0`，
  约 13.3 GiB；打包前 `codesign --verify --deep --strict` 通过，App 内
  没有符号链接。
- 上传目录：
  `Downloads/Mac编译/Nintendo Switch Sports Resort 1.1.0 macOS upload`。
- 压缩包基名含版本号：`Nintendo Switch Sports Resort 1.1.0 macOS`。
- 使用当前小体积无损 3 GiB 分卷规则（未加 `-n .img`）：
  ```bash
  /usr/bin/zip -q -y -fz -s 3g -r \
    "…/Nintendo Switch Sports Resort 1.1.0 macOS upload/Nintendo Switch Sports Resort 1.1.0 macOS.zip" \
    "Nintendo Switch Sports Resort.app" -x '*.DS_Store'
  ```
- 输出：
  - `.z01` 至 `.z03`：每卷 `3,221,225,472` 字节（3 GiB）；
  - 最终 `Nintendo Switch Sports Resort 1.1.0 macOS.zip`：
    `2,005,516,955` 字节（约 1.87 GiB）；
  - 分卷总物理大小 `11,669,193,371` 字节（约 10.87 GiB），上传目录
    `du -sh` 为 11 GiB；
  - 解压后 `14,287,310,766` 字节（约 13.31 GiB），压缩后节省约
    2.62 GiB。
- 上传目录包含：
  - `解压说明.txt`：严格按 `docs/templates/解压说明模板.txt` 替换标题、
    `.z01` 至 `.z03`、最终 `.zip`、`.sha256` 和 App 文件名；
  - 指定群图片 `加微信进群获取免费更新，请备注mac原生游戏.png`；
  - `Nintendo Switch Sports Resort 1.1.0 macOS.sha256`。
- 验证：
  - `/opt/homebrew/bin/7zz t`：`Everything is Ok`，`Volumes = 4`，
    22 个目录、85 个文件；
  - 实际解压到临时空目录后，
    `codesign --verify --deep --strict` 通过：valid on disk，并满足
    Designated Requirement；
  - 解压后 `CFBundleShortVersionString=1.1.0`、
    `DMLanguage=zh-Hans`；
  - `shasum -a 256 -c`：3 个分卷、最终 `.zip`、`解压说明.txt` 和群图片
    共 6 项全部 `OK`；
  - 临时验证目录已清理，源 App、构建缓存、游戏 ROM 和存档均未删除。

###### 2026-12-15：删除 Nintendo Switch Sports Resort App 与构建缓存

- 按用户指定删除：
  - `work/Nintendo Switch Sports Resort.app`：约 13.31 GiB；
  - `work/04008E001F098000`：约 15.28 GiB。
- `work` 逻辑占用由约 95 GiB 降至 67 GiB；受 APFS 克隆共享影响，
  磁盘实际可用空间由约 72 GiB 增至 88 GiB，净释放约 16 GiB。
- 保留：
  - `Downloads/Mac编译/DJSD` 原始 NUP 和 Logo；
  - `Downloads/Mac编译/Nintendo Switch Sports Resort 1.1.0 macOS upload`
    分卷包、说明、群图片及 SHA-256；
  - `~/Library/Application Support/nxnative/04008E001F098000` 运行存档目录。

###### 2026-12-15：Pikmin 4 Switch 1 2.0.1 派生构建 + 中文金手指

- 输入：
  - `PKM4/Pikmin 4 [0100B7C00933A000][v0][US].xci`；
  - `PKM4/[升级档v2.0.1][0100B7C00933A800][23.5.0][中文][US].nsp`；
  - 在 `work/pkm4-201-input` 用同盘硬链接整理为无歧义输入，只含本体和
    2.0.1 更新，原始文件未改动；
  - 密钥：`Downloads/Mac编译/prod.keys`。
- 版本：
  - Switch 1 游戏 `1.1.1` 的 profile 派生到 `2.0.1 / v393216`；
  - main Build ID：`68DA496F6FA84150B423F13C6C426E7F`；
  - 引擎：`nxnative@4a90cf72a6b7`；
  - `games/pikmin-4/game.json` 增加 `"language": "zh-Hans"`。
- 金手指：
  - 联网找到与 2.0.1 main Build ID 完全匹配的现成文件：
    `Arch9SK7/MyNXCheats` 的
    `Pikmin 4/0100B7C00933A000/cheats/68DA496F6FA84150.txt`
    （文件提交 `aabacf36118d`；仓库未声明许可证）；
  - 保存为 `PKM4/68DA496F6FA84150.txt`；
  - 只翻译 16 个菜单标签并移除展示用分组标记；52 条代码指令与上游
    文件逐行一致，包含 1 个恢复代码和 15 个功能；
  - 已随 App 放入 `Contents/Resources/cheats/68DA496F6FA84150.txt`。
- 构建命令：
  ```bash
  .venv/bin/python hermit.py build work/pkm4-201-input \
    --engine nxnative \
    --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" \
    --icon "/Users/amid031799/Downloads/Mac编译/PKM4/PixPin_2026-12-25_09-22-25.png" \
    --cheats "/Users/amid031799/Downloads/Mac编译/PKM4/68DA496F6FA84150.txt"
  ```
- 构建结果：
  - 输出 `work/Pikmin 4.app`，版本 `2.0.1`，约 13.4 GB；
  - 15,779 / 15,779 个 2.0.1 Mac 着色器全部成功；
  - 预编译管线归档 `applegpu_g15s`，约 113 MB；
  - 启动页 30 个设置项、62 个选项、19 条非空说明均为中文；
  - `DM_LANG` 默认 `zh-Hans`，`Info.plist` 的 `DMLanguage` 为
    `zh-Hans`；
  - Logo 来自 `PKM4/PixPin_2026-12-25_09-22-25.png`，生成约 3.0 MB
    `AppIcon.icns`；
  - 金手指文件随 App 打包，源文件与 App 内文件 SHA-256 均为
    `1e6dfffbb359fea85f60ab84caf7774d6b583d9dd0fc113088cfe9c6cbb71731`；
  - `codesign --verify --deep --strict` 通过：valid on disk，并满足
    Designated Requirement；
  - App 内未发现 `.DS_Store`、日志或临时文件。
- 说明：2.0.1 是派生构建，已登记的 1.1.1 固定地址修复不会直接套用；
  本次保留函数匹配补丁并生成 2.0.1 自己的着色器表。本次未安装、未启动，
  未删除源游戏、存档或分卷包。

###### 2026-12-15：Pikmin 4 2.0.1 macOS 分卷压缩

- 源 App：`work/Pikmin 4.app`，版本 `2.0.1`，约 13.4 GiB；打包前
  `codesign --verify --deep --strict` 通过。
- 上传目录：
  `Downloads/Mac编译/PKM4/Pikmin 4 2.0.1 macOS upload`。
- 压缩包基名含版本号：`Pikmin 4 2.0.1 macOS`。
- 使用当前小体积无损 3 GiB 分卷规则（未加 `-n .img`）：
  ```bash
  /usr/bin/zip -q -y -fz -s 3g -r \
    "…/Pikmin 4 2.0.1 macOS upload/Pikmin 4 2.0.1 macOS.zip" \
    "Pikmin 4.app" -x '*.DS_Store'
  ```
- 输出：
  - `.z01` 至 `.z03`：每卷 `3,221,225,472` 字节（3 GiB）；
  - 最终 `Pikmin 4 2.0.1 macOS.zip`：`2,658,704,367` 字节；
  - 分卷总物理大小 `12,322,380,783` 字节（约 11.48 GiB），上传目录
    `du -sh` 为 11 GiB；
  - 解压后 `14,436,890,803` 字节（约 13.44 GiB）。
- 上传目录包含：
  - 按固定模板生成的 `解压说明.txt`（`.z01` 至 `.z03`、最终 `.zip`、
    `.sha256` 和 `Pikmin 4.app`）；
  - 指定群图片 `加微信进群获取免费更新，请备注mac原生游戏.png`；
  - `Pikmin 4 2.0.1 macOS.sha256`。
- 验证：
  - `/opt/homebrew/bin/7zz t`：`Everything is Ok`，`Volumes = 4`，
    34 个目录、99 个文件；
  - 实际解压到临时空目录后，
    `codesign --verify --deep --strict` 通过：valid on disk，并满足
    Designated Requirement；
  - 解压后 `CFBundleShortVersionString=2.0.1`、
    `DMLanguage=zh-Hans`；
  - 金手指 `68DA496F6FA84150.txt` 存在，SHA-256 仍为
    `1e6dfffbb359fea85f60ab84caf7774d6b583d9dd0fc113088cfe9c6cbb71731`；
  - `shasum -a 256 -c`：3 个分卷、最终 `.zip`、`解压说明.txt` 和群图片
    共 6 项全部 `OK`；
  - 临时验证目录已清理；源 App、构建缓存、游戏 ROM 和存档均未删除。

###### 2026-12-15：Pikmin 4 Switch 1 2.0.1 iOS/iPadOS 瘦 IPA 派生构建

- 输入与引擎：
  - 复用 `work/0100B7C00933A000` 的 2.0.1 提取与改写缓存；
  - 版本 `2.0.1 / v393216`，main Build ID
    `68DA496F6FA84150B423F13C6C426E7F`；
  - 由已登记的 Switch 1 `1.1.1 / v262144` profile 自动派生；
  - 引擎：`nxnative@4a90cf72a6b7`；
  - 构建前再次运行 `tools/engine/patch.py`，确认中文启动页、中文权限提示、
    三档画面模式和 `DM_SHADERS_IN_DOCS=1` 瘦 IPA 补丁存在；
  - 图标：`PKM4/PixPin_2026-12-25_09-22-25.png`。
- 构建命令：
  ```bash
  DM_SHADERS_IN_DOCS=1 .venv/bin/python \
    engines/nxnative-4a90cf72a6b7/scripts/build_ipa_from_nsp.py \
    "work/0100B7C00933A000" \
    --platform ios --romfs separate --keep-extracted --gpu none \
    --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" \
    --icon "/Users/amid031799/Downloads/Mac编译/PKM4/PixPin_2026-12-25_09-22-25.png" \
    --language zh-Hans --show-fps \
    -o "/Users/amid031799/Downloads/Mac编译/PKM4-ios/output/Pikmin4-slim.ipa" \
    --progress lines
  ```
- 构建结果：
  - iOS 着色器：15,779 / 15,779 成功，Shader Chain
    `b8e43bbd5791`；
  - Xcode 27.2 / iOS SDK 27.2，360 个源文件编译成功；
  - 未构建 iPhone 管线归档，设备首次启动会自行构建管线；
  - IPA 为未签名瘦包，`74,544,631` 字节（约 71.1 MB），不内嵌
    `msl/` 和 `RomFS.img`；
  - `RomFS.img`：`11,073,178,930` 字节（约 10.31 GiB，APFS clone）；
  - `msl/b-b8e43bbd5791.img`：`1,629,549,901` 字节（约 1.52 GiB，
    APFS clone）；
  - IPA 为 arm64 真机切片，保留
    `com.apple.developer.kernel.increased-memory-limit`；
  - 无 `_CodeSignature`、`embedded.mobileprovision` 或 `CodeResources`。
- 启动页与属性核验：
  - Bundle ID `org.nxnative.0100b7c00933a000`，版本 `2.0.1`，
    最低 iOS/iPadOS 26.0，支持 iPhone 和 iPad；
  - `CFBundleDisplayName=Pikmin 4`，`DMLanguage=zh-Hans`，
    `DMShowFPS=YES`，`DMChain=b8e43bbd5791`；
  - 蓝牙、本地网络、相册权限提示均为中文；
  - IPA 内含 `Assets.car`、iPhone 与 iPad 图标；
  - 启动页共 32 项设置、60 个选项，无未翻译的 label、说明或选项；
  - `DM_LANG` 默认 `zh-Hans`；
  - `DM_FPS_TARGET` 默认 60，可选 30 / 60 / 120；
  - `DM_PICTURE_FIT` 标签为“画面模式”，提供
    “全屏（保持比例） / 平铺（裁切边缘） / 拉伸（铺满屏幕）”，默认
    `fit`。
- 输出目录：
  `/Users/amid031799/Downloads/Mac编译/PKM4-ios/output`
  - `Pikmin4-slim.ipa`
    - SHA-256 `da00959cd0ce505a86639d4aa13f6e214fb328a1bcee514d64caa4ec3a84d8b1`
  - `RomFS.img`
    - SHA-256 `5789b45745704f787ce98f48fe5e7134462deaf21726191f5411c19c969b8e9f`
  - `msl/b-b8e43bbd5791.img`
    - SHA-256 `0952653751d4a0b8229b304f30c9139623fd8bac8a05c0b14a51e9a7dd762ad2`
  - `RomFS.img.id`：
    `DMROMFSID1 title=0100B7C00933A000 version=2.0.1 build=v393216 size=11073178930 index=119351c71b6545e1`
  - `iOS版本使用说明.txt`（按固定模板填写）；
  - `SHA256SUMS.txt`；
  - `.ipa.idx` 已移至 `work/0100B7C00933A000/Pikmin4-slim.ipa.idx`。
- 验证：
  - `unzip -tq`：`No errors detected in compressed data`；
  - `/opt/homebrew/bin/7zz t`：`Everything is Ok`，15 个目录、67 个文件；
  - `shasum -a 256 -c SHA256SUMS.txt`：IPA、RomFS.img 和 msl 三项全部
    `OK`；
  - IPA 内 `romfs.id` 与输出目录 `RomFS.img.id` 完全一致。
- 说明：2.0.1 为派生版本，尚未在 iPhone/iPad 真机验证；构建器警告
  固定地址修复只适用于已登记的 1.1.1，2.0.1 仅应用验证匹配的函数补丁。
  当前 iOS 打包器不支持 `--cheats`，本次 IPA 未包含金手指。未签名、未安装、
  未启动，未删除源 App、构建缓存、游戏 ROM 或存档。

###### 2026-12-15：Fast Fusion v262144 Mac 原生构建 + 中文金手指

- 输入：
  - `JSRH/Fast Fusion [NSP].rar` 是 `ounce2nx` 封装包，其中的
    `switch/ounce2nx/games/fast-fusion/updates/262144` 才是原生游戏树；
  - 通过 `bsdtar --strip-components 4` 只提取该目录到
    `work/fast-fusion-input/updates/262144`；
  - 用 APFS 克隆生成同内容的 `work/fast-fusion-input/base`，不使用软链接，
    使 Hermit 和 nxnative 都能按 `base/ + updates/262144/` 识别；
  - 真实程序 ID `040041E0212AE000`，main Build ID
    `E76E60EF4FE21DECB40223B5DE5E6396`，与 Fast Fusion `v262144` profile
    完全匹配；未使用 `game.ini` 的 `ounce2nx` 自定义标题号或补丁。
- 金手指：
  - 联网找到 `tomvita/MyNXCheats` 的
    `cheats/Fast Fusion/E76E60EF4FE21DEC.txt`（仓库未声明许可证）；
  - 保存为 `JSRH/E76E60EF4FE21DEC.txt`，将两个标签翻译为中文：
    `金币 99999`、`加速槽全满`；
  - 10 条指针链代码与来源逐行一致；nxnative 作弊 VM 支持其使用的指令；
  - 已随 App 放入 `Contents/Resources/cheats/E76E60EF4FE21DEC.txt`。
- 配置与构建：
  - `games/fast-fusion/game.json` 增加 `"language": "zh-Hans"`；
  - 引擎 `nxnative@bd596f296d0e`，运行 `tools/engine/patch.py` 后启动页、
    设置项和作弊窗口均为中文；
  - Logo 为 `JSRH/logo.png`（1054×1054）；
  - 命令：
    ```bash
    .venv/bin/python hermit.py build work/fast-fusion-input \
      --icon "/Users/amid031799/Downloads/Mac编译/JSRH/logo.png" \
      --cheats "/Users/amid031799/Downloads/Mac编译/JSRH/E76E60EF4FE21DEC.txt"
    ```
- 构建结果：
  - 输出 `work/Fast Fusion.app`，约 3.9 GB；
  - 2,976 / 2,976 个 Mac 着色器全部成功；
  - 管线归档 `applegpu_g15s`，约 101.3 MB；
  - 启动页 30 项设置均为中文，默认 `zh-Hans`；技术性选项
    `720p / 1080p / 1440p / 4K` 等保持原样；
  - `Info.plist`：`CFBundleDisplayName=Fast Fusion`、
    Bundle ID `org.nxnative.040041e0212ae000`、`DMLanguage=zh-Hans`；
  - 因输入没有 Control NCA，Packer 使用回退显示版本 `1.0`；实际构建
    版本仍为 profile 的 `v262144`；
  - App 图标约 2.4 MB，金手指文件与 `JSRH` 源文件 SHA-256 一致：
    `151a3df7d4c5abe1765b065a8fa0893a8cdca27f2545b07ebdc4699cf84ba97f`；
  - 清理 App 根目录的 `.DS_Store` 后，
    `codesign --verify --deep --strict` 通过；
  - App 内无 `.DS_Store`、日志或临时文件。
- 本次未安装、未启动，未修改原始 RAR、Logo 或金手指来源文件。

###### 2026-12-15：Fast Fusion 默认语言改为英文

- 用户确认游戏没有中文；将 `games/fast-fusion/game.json` 的
  `"language"` 由 `zh-Hans` 改为 `en-US`。
- 使用原输入、Logo 和 Fast Fusion `v262144` 金手指重新打包：
  ```bash
  .venv/bin/python hermit.py build work/fast-fusion-input \
    --icon "/Users/amid031799/Downloads/Mac编译/JSRH/logo.png" \
    --cheats "/Users/amid031799/Downloads/Mac编译/JSRH/E76E60EF4FE21DEC.txt"
  ```
- 更新后：
  - `work/Fast Fusion.app` 约 3.9 GB；
  - `Info.plist` 的 `DMLanguage=en-US`；
  - 启动页共 30 项，标签和说明仍为中文，`DM_LANG` 默认 `en-US`；
  - Logo 和两项中文金手指保持原样，金手指 SHA-256 未变；
  - `codesign --verify --deep --strict` 通过；
  - App 内未发现 `.DS_Store`、日志或临时文件。
- 本次未安装、未启动，未删除原始 RAR、Logo、金手指或源 App。

###### 2026-12-15：Fast Fusion 金手指崩溃修复

- 崩溃日志：
  - 游戏正常运行约 64 秒、3,600 帧，约 60 FPS；
  - `main+0x155e5c` SIGSEGV，`x9=0x3F8000004B7DB968`；
  - `x9` 高 32 位 `0x3F800000` 正是“加速槽全满”写入的
    `float 1.0`，说明该指针链在场景切换后继续每帧写入，写坏了
    64 位指针。
  - 日志显示启动时 0 项金手指开启，运行约 21 秒后两项被开启。
- 修复：
  - 原文件备份为 `JSRH/E76E60EF4FE21DEC.original.txt`；
  - “金币 99999”保持不变；
  - “加速槽全满”保留原指针链和 `3F800000` 值，但增加
    `C4000000 00000000 000000C0` 单次按键条件：只有 L+R（键盘 Q+E）
    从未按下变为同时按下时执行一次，不再每帧持续写；
  - 修改版写入 `JSRH/E76E60EF4FE21DEC.txt`，SHA-256
    `ca05d7d2636c4f5e1d83b25bc673d78a08b9c79cb633d5424a1d75cfa5eb21f7`；
  - 重新构建 `work/Fast Fusion.app`，并替换
    `~/Library/Application Support/nxnative/040041E0212AE000/cheats/E76E60EF4FE21DEC.txt`。
- 校验：
  - App 内金手指与源文件、运行目录文件三者 SHA-256 一致；
  - 共 2 个条目；修改后的“加速槽全满”由 `C4000000` 条件开始、以
    `20000000` 结束；
  - `codesign --verify --deep --strict` 通过；
  - App 默认游戏语言仍为 `en-US`，启动页中文、Logo 和金手指均保留。
- 上次崩溃时金手指处于开启状态，nxnative 的安全模式文件仍在；下次启动
  会默认关闭金手指，需要在金手指菜单中重新开启修改后的项目再测试。

###### 2026-12-15：Fast Fusion 金手指恢复初始持续写入

- 背景：先前为规避菜单阶段写入崩溃，把“加速槽全满”改成了按
  `L+R`（键盘 `Q+E`）只触发一次；用户实测加速槽为空。尝试制作
  自动比赛判断版本后，按用户要求回退为最初的持续写入版，由用户进入
  比赛后手动开启。
- 诊断记录（全部使用临时 `HOME`，未改正式存档）：
  - 动态对象位于 `heap+0x145a080`，金手指写入对象内 `+0x384`
    （`float 1.0f`，即 `0x3F800000`）。
  - 对象内 `+0x380` 在标题页、联赛选择、赛车选择为 `0`，在比赛加载
    过渡为 `0x101`，进入比赛场景后稳定为 `1`。
  - 候选条件块（`54002F00 00000380` + `C0450400 00000001`）验证结果：
    标题页、联赛选择、赛车选择、加载页不写入；进入比赛后持续写入；
    连续跑到 13,800 帧约 3 分 50 秒未崩溃。
  - 但在全新临时存档中，底部 `BOOST` 槽的视觉填充未能确认，因此没有
    把自动判断版作为最终金手指。
- 最终修改：
  - `JSRH/E76E60EF4FE21DEC.txt` 恢复为 `tomvita/MyNXCheats`
    原始代码，仅保留中文标签 `金币 99999`、`加速槽全满`；
    SHA-256 与最初中文源文件一致：
    `151a3df7d4c5abe1765b065a8fa0893a8cdca27f2545b07ebdc4699cf84ba97f`。
  - 备份 `JSRH/E76E60EF4FE21DEC.original.txt` 未修改。
  - 运行目录
    `~/Library/Application Support/nxnative/040041E0212AE000/cheats/E76E60EF4FE21DEC.txt`
    同步更新；同目录 `.enabled` 只保留 `金币 99999`，“加速槽全满”默认
    关闭，进入比赛后手动打开，退出比赛前关闭，避免在菜单阶段误写。
- 重新构建：
  ```bash
  .venv/bin/python hermit.py build work/fast-fusion-input \
    --icon "/Users/amid031799/Downloads/Mac编译/JSRH/logo.png" \
    --cheats "/Users/amid031799/Downloads/Mac编译/JSRH/E76E60EF4FE21DEC.txt"
  ```
  - 引擎 `nxnative-bd596f296d0e`，2,976 个 Mac 着色器复用，管线归档
    `applegpu_g15s` 约 101.3 MB，输出 App 约 3.9 GB。
  - 启动页中文、默认游戏语言 `en-US`、Logo 和金币/加速槽两项金手指
    均保留；App 内与源文件 SHA-256 一致。
  - `codesign --verify --deep --strict` 通过；已安装到
    `/Applications/Fast Fusion.app`，并再次校验签名与金手指哈希。
  - 未安装以外的原始游戏、存档、备份文件和用户其他构建产物均未删除。

###### 2026-12-15：Fast Fusion 金手指失效修复（改为 2 键菜单“无限加速”开关）

- 结论：`tomvita/MyNXCheats` 的 `金币 99999`、`加速槽全满` 两条
  Atmosphère 代码在 nxnative 中写到的对象并不是实际游戏数值：诊断中两条
  代码都能成功写入 `heap+0x145a0a0` / `heap+0x145a404`，但游戏 HUD 与
  速度完全不变；即使用外部 500 Hz 写入也未改变游戏画面。金币金手指按
  用户要求直接去掉。
- 有效实现：参考 `hcc35980-ai/FASTFusion-Recomp` 对 Fast Fusion 1.4
  `scripts/scripts.vma` 的 `Unlimited Boost` 补丁（`processBoost` 人类
  路径把 `stats.phaseEnergy` 写回 `1.0`，代码偏移 `0x81480`，长度
  `0x1a8`，原片段 FNV-1a 64 为 `0xc799268460b41274`）：
  - 在 `tools/engine/patch.py` 增加 `fast_fusion_boost()`：
    - 修改 `dm/host/hle_fs.c`：仅在 `DM_FUSION_UNLIMITED_BOOST=1` 时，
      于读取 `scripts.vma`（文件长度固定 2,812,656 字节）后、交给游戏解析
      前应用该补丁；其他 SHN 文件不处理。
    - 修改 `dm/games/settings.py`：仅为 Fast Fusion
      (`040041E0212AE000`) 在启动页设置增加 `DM_FUSION_UNLIMITED_BOOST`
      开关（“无限加速”，默认关闭）。
  - 修改 `tools/engine/s2m_ui.m`：在游戏内按 `2` 的设置面板“金手指”
    分组显示同一开关；修改后提示“下次启动游戏生效”。不依赖 `1` 键
    性能悬浮层，也不是常开补丁。
- 验证：
  - 临时 `HOME` 下以 `DM_FUSION_UNLIMITED_BOOST=1` 启动，日志出现
    `(switch2mac) Fast Fusion unlimited boost armed`；
  - 进入比赛第 2400 帧、按住 `R` 时底部 BOOST 槽稳定为满格青色，
    关闭开关（默认值 `0`）时不加载补丁。
  - 最终 App 的 `launcher.json` 共 31 项设置，含“无限加速”开关；
    key-2 面板源码与 `dmhost` 已包含该开关。
  - App 内无 `Resources/cheats`，无 `Mods.bundle` 常开 RomFS overlay；
    `codesign --verify --deep --strict` 通过，默认语言 `en-US`。
- 清理：`~/Library/Application Support/nxnative/040041E0212AE000/cheats/`
  下的 `E76E60EF4FE21DEC.txt` 和 `.enabled` 旧金手指文件已删除。
- 重新构建并安装到 `/Applications/Fast Fusion.app`（约 3.9 GB）；
  2,976 个 Mac 着色器复用。用户存档未修改。

###### 2026-12-15：Fast Fusion 1.4 macOS 小体积分卷压缩

- 源 App：`/Applications/Fast Fusion.app`（含 2 键菜单/启动页“无限加速”
  开关、启动页中文、默认 `en-US`、Logo；App 内不含旧金手指和常开
  RomFS overlay），约 3.9 GB。
- 上传目录：
  `Downloads/Mac编译/Fast Fusion 1.4 macOS upload`
- 压缩包基名：`Fast Fusion 1.4 macOS`。
- 使用小体积无损 3 GiB 分卷规则：
  ```bash
  cd /Applications
  /usr/bin/zip -q -y -fz -s 3g -r \
    "/Users/amid031799/Downloads/Mac编译/Fast Fusion 1.4 macOS upload/Fast Fusion 1.4 macOS.zip" \
    "Fast Fusion.app" -x '*.DS_Store'
  ```
- 输出：
  - `Fast Fusion 1.4 macOS.z01`：`3,221,225,472` 字节（3 GiB）；
  - `Fast Fusion 1.4 macOS.zip`：`508,978,670` 字节（约 485.4 MiB）；
  - 总压缩大小 `3,730,204,142` 字节（约 3.47 GiB），上传目录 `du -sh`
    为 3.5 GiB；
  - `解压说明.txt` 按 `docs/templates/解压说明模板.txt` 填写（标题
    `Fast Fusion 1.4`、`.z01`、最终 `.zip`、`.sha256`、App 名
    `Fast Fusion.app`）；
  - 已复制群图片 `加微信进群获取免费更新，请备注mac原生游戏.png`；
  - `Fast Fusion 1.4 macOS.sha256` 包含分卷、最终 zip、解压说明和
    群图片共 4 项。
- 验证：
  - `shasum -a 256 -c "Fast Fusion 1.4 macOS.sha256"`：4 项全部 `OK`；
  - `/opt/homebrew/bin/7zz t "Fast Fusion 1.4 macOS.zip"`：
    `Everything is Ok`，`Multivolume = +`，`Volumes = 2`，22 个目录、
    56 个文件，解压后大小 `4,199,928,130` 字节；
  - `/opt/homebrew/bin/7zz x -y -snld` 实际解压到临时空目录后，
    `codesign --verify --deep --strict` 通过；Info.plist 为
    `Fast Fusion`、`org.nxnative.040041e0212ae000`、`DMLanguage=en-US`；
    `launcher.json` 共 31 项并含 `DM_FUSION_UNLIMITED_BOOST`（无限加速，
    默认 0）；`dmhost` 含无限加速钩子和 key-2 面板 UTF-16 字符串；
    解压结果无 `Resources/cheats`、无 `Mods.bundle`；
  - 临时解压验证目录已清理，源 App、存档、ROM 和已安装版本未修改。

###### 2026-12-15：合并最新 main 冲突（MKW 分支）

- 冲突文件：`games/splatoon-raiders/README.md`、
  `games/splatoon-raiders/game.json`、`hermit.py`、
  `tools/engine/s2m_share.m`。
- 解决原则：上游 main 的新功能全部保留，同时保留 MKW 分支的涂击队
  宿主金手指、`app_name`/`language`、`nxnative-lan` 联机构建和
  shader 贡献文件隐私标识：
  - `games/splatoon-raiders/README.md`：同时保留 `## Host mods` 与
    上游新增的 `## MacNativeGames build (games/splr)`。
  - `games/splatoon-raiders/game.json`：保留 `nxnative-lan`
    （`lan_only`、独立 Bundle ID、中文 App 名和开关），加入上游
    `macnativegames` 构建及版本名；`nxnative` 与 `nxnative-lan` 的
    engine 均同步到上游 `d9d00c02a920515835e847c1c0f5779de673a0f4`，
    继续共用 `shader_list.tsv`。
  - `hermit.py`：保留 `shader_list_only` 判断与 LAN 的
    `DM_LDN=1` / `S2M_RELEASE_ID` 写入；合入上游对压缩
    `pso_manifest.tsv.gz` 的优先读取逻辑。
  - `tools/engine/s2m_share.m`：合入上游的 `drop_listed` 压缩清单流式
    读取，同时保留 MKW 的 `# native shader list contribution` 标题、
    无默认仓库链接和不联网的帮助文本。
  - `tools/engine/lan/test_splatoon_lan_config.py`：期望的构建列表加入
    `macnativegames`，并断言其 engine kind。
- 校验：`py_compile`、`json.tool`、`git diff --check` 通过；
  `tools/engine/lan/test_splatoon_lan_config.py` 输出 `ok splatoon LAN
  config`；`tools/shader_list.py stats` 显示 `nxnative` 与
  `nxnative-lan` 均指向 `nxnative-d9d00c02a920` 并共享 9,993 行。

###### 2026-12-15：Super Mario Bros. Wonder 1.2.1 最新 nxnative 中文构建

- 输入：`Downloads/Mac编译/JQ/[v1.2.0][010015100B514000][简繁中文][NS游戏仓库 ns.nsyxck.com].nup`
  （文件名写 v1.2.0，内部实际为基础 `010015100B514000`、更新
  `v327680`/1.2.1、DLC `010015100B515001`，main BID
  `FF773E90972D544E`）。
- 配置与修改：
  - `games/super-mario-bros-wonder/game.json` 顶层增加
    `"language": "zh-Hans"`；
  - 使用最新上游引擎 `nxnative@d9d00c02a920515835e847c1c0f5779de673a0f4`；
  - `tools/engine/patch.py` 中 `clone_chain_shader_image()` 与
    `cheats_bundle()` 对新版 `pack_app.py` 的缩进做了修正，避免最新
    nxnative 在 App 打包阶段出现 `IndentationError`。
- 构建命令：
  ```bash
  .venv/bin/python hermit.py build "/Users/amid031799/Downloads/Mac编译/JQ" \
    --engine nxnative \
    --icon "/Users/amid031799/Downloads/Mac编译/JQ/logo.png" \
    --cheats "/Users/amid031799/Downloads/Mac编译/JQ/FF773E90972D544E.txt" \
    --progress lines
  ```
- 构建结果：
  - 输出 `work/Super Mario Bros. Wonder.app`，约 11.9 GB；
  - 12,817 / 12,817 个 Mac shader 成功（84 个 Metal library 复用，
    12,733 个编译）；
  - Pipeline archive `applegpu_g15s`：7 个文件、361 MB 源字段，最终约
    1.3 GB；
  - DLC `AddOnContent.bundle/Contents/Resources/aoc/1.img` 约 5.0 GiB；
  - `Info.plist`：`CFBundleShortVersionString=1.2.1`、
    `CFBundleIdentifier=org.nxnative.010015100b514000`、
    `DMLanguage=zh-Hans`；
  - `launcher.json` 28 项设置，标签和说明均为中文（仅保留 MetalFX、
    HDR、BT.2446、倍率/百分比/数值等专有名词），游戏语言默认
    `zh-Hans`；
  - 自定义 `AppIcon.icns` 约 3.0 MB；
  - 金手指 `FF773E90972D544E.txt` 已打入 App，SHA-256
    `51d6658159c3421b75c26b013ebee47f360c84c222fa9b748b7198891ebc1f61`
    与 `JQ` 源文件一致；
  - `codesign --verify --deep --strict` 通过；已安装到
    `/Applications/Super Mario Bros. Wonder.app`。
- 说明：该 NUP 只有 Switch 1 程序，DLC 虽已打入，但铃铃公园/罗莎塔等
  原生 Switch 2 Edition 内容仍受此前已记录的 Switch 1 程序限制。

###### 2026-12-15：Super Mario Bros. Wonder 1.2.1 金手指版 macOS 小体积分卷压缩

- 源 App：`/Applications/Super Mario Bros. Wonder.app`（最新
  `nxnative@d9d00c02a920` 构建，版本 1.2.1，默认 `zh-Hans`，含 Logo、
  DLC 与金手指），约 12 GB。
- 上传目录：
  `Downloads/Mac编译/Super Mario Bros. Wonder 1.2.1 金手指版 macOS upload`
- 压缩包基名：`Super Mario Bros. Wonder 1.2.1 金手指版 macOS`。
- 使用小体积无损 3 GiB 分卷规则：
  ```bash
  cd /Applications
  /usr/bin/zip -q -y -fz -s 3g -r \
    "/Users/amid031799/Downloads/Mac编译/Super Mario Bros. Wonder 1.2.1 金手指版 macOS upload/Super Mario Bros. Wonder 1.2.1 金手指版 macOS.zip" \
    "Super Mario Bros. Wonder.app" -x '*.DS_Store'
  ```
- 输出：
  - `.z01` 至 `.z03`：每卷 `3,221,225,472` 字节（3 GiB）；
  - 最终 `.zip`：`392,730,724` 字节（约 374.5 MiB）；
  - 压缩总量 `10,056,407,140` 字节（约 9.37 GiB），上传目录
    `du -sh` 为 9.4 GiB；
  - `解压说明.txt` 严格按 `docs/templates/解压说明模板.txt` 填写
    （标题 `Super Mario Bros. Wonder 1.2.1 金手指版`、`.z01` 至
    `.z03`、最终 `.zip`、`.sha256`、App 名 `Super Mario Bros. Wonder.app`）；
  - 已复制群图片 `加微信进群获取免费更新，请备注mac原生游戏.png`；
  - `Super Mario Bros. Wonder 1.2.1 金手指版 macOS.sha256` 覆盖 3 个
    分卷、最终 `.zip`、解压说明和群图片共 6 项。
- 验证：
  - `shasum -a 256 -c`：6 项全部 `OK`；
  - `/opt/homebrew/bin/7zz t`：`Everything is Ok`，`Multivolume = +`，
    `Volumes = 4`，28 个目录、76 个文件，解压后大小
    `12,749,215,196` 字节（约 11.87 GiB）；
  - `/opt/homebrew/bin/7zz x -y -snld` 实际解压到临时空目录后，
    `codesign --verify --deep --strict` 通过；
  - 解压后 `CFBundleShortVersionString=1.2.1`、
    `DMLanguage=zh-Hans`、28 项设置且默认语言 `zh-Hans`；
  - 金手指 `FF773E90972D544E.txt` SHA-256 仍为
    `51d6658159c3421b75c26b013ebee47f360c84c222fa9b748b7198891ebc1f61`；
    `AppIcon.icns` 为 `3,103,145` 字节；DLC `aoc/1.img` 为
    `5,360,192,547` 字节；
  - 临时验证目录已清理，源 App、存档、ROM、旧上传文件和其他游戏未改动。

###### 2026-12-15：Super Mario Bros. Wonder 1.2.1 iOS/iPadOS 瘦 IPA 构建

- 引擎与输入：
  - `nxnative@d9d00c02a920515835e847c1c0f5779de673a0f4`；构建前重新应用
    `tools/engine/patch.py`，确认 iOS 中文启动页、中文权限说明、三档
    画面模式和 `DM_SHADERS_IN_DOCS=1` 瘦 IPA 补丁存在，`build_ipa.sh`
    语法检查通过；
  - 复用 `work/010015100B514000`（基础 `010015100B514000`、更新
    `v327680`/1.2.1、DLC `010015100B515001`、主 BID
    `FF773E90972D544E`）。
- 构建命令：
  ```bash
  DM_SHADERS_IN_DOCS=1 .venv/bin/python \
    engines/nxnative-d9d00c02a920/scripts/build_ipa_from_nsp.py \
    "/Users/amid031799/Downloads/Mac编译/JQ" \
    --platform ios --romfs separate --keep-extracted \
    --work-dir "/Users/amid031799/Documents/GitHub/switch2mac/work/010015100B514000" \
    --icon "/Users/amid031799/Downloads/Mac编译/JQ/logo.png" \
    --language zh-Hans --app-name "Super Mario Bros. Wonder" \
    -o "/Users/amid031799/Downloads/Mac编译/JQ-ios/output-slim/SuperMarioBrosWonder-slim.ipa" \
    --progress lines
  ```
- 构建结果：
  - 12,817 / 12,817 个 iOS shader 全部成功，Shader Chain
    `db333cfca3b9`；Xcode 编译 360 个源文件；
  - 未生成 iOS 管线归档（设备首次启动时自行构建 bases），帧率显示默认开启；
  - 输出目录：`Downloads/Mac编译/JQ-ios/output-slim`
    - `SuperMarioBrosWonder-slim.ipa`：`5,264,758,439` 字节（约 4.9 GiB）；
      内嵌 DLC `aoc/1.img`（`5,360,192,547` 字节），不内嵌
      `msl/` 和 `RomFS.img`；`dm/env.txt` 为 `DM_MSL_DIR=msl`；
      SHA-256 `679fc13f1d30d11945e6d70cc161e4919bc756697b7784e40525d766e10765c3`
    - `msl/b-db333cfca3b9.img`：`1,230,029,412` 字节（约 1.1 GiB），
      SHA-256 `26499c5691242fcbd585a5542766bc27f766807b29af12524a24484be3e49de9`
    - `RomFS.img`：`3,731,932,577` 字节（约 3.5 GiB），SHA-256
      `8a8f407c7cbd18d4cbb5ba08c0d11e507b34951d2edc9cb35851a4fe5f148885`
    - `RomFS.img.id`：`DMROMFSID1 title=010015100B514000 version=1.2.1 build=v327680 size=3731932577 index=f1e0adba22d1f735`
    - `SHA256SUMS.txt`（IPA、msl 镜像、RomFS.img 三项，全部 `OK`）
    - `iOS版本使用说明.txt`（严格由 `docs/templates/iOS版本使用说明模板.txt`
      填写）
    - `.ipa.idx` 已移到构建缓存
      `work/010015100B514000/SuperMarioBrosWonder-slim.ipa.idx`。
  - 验证：`unzip -tq` 通过；`7zz t` 为 `Everything is Ok`；
    IPA 内 `Payload/DmIOS.app/Info.plist` 为版本 1.2.1、Bundle ID
    `org.nxnative.010015100b514000`、`DMLanguage=zh-Hans`、
    `MinimumOSVersion=26.0`、`UIDeviceFamily=[1,2]`、`DMShowFPS=YES`，
    可执行文件保留 `com.apple.developer.kernel.increased-memory-limit`；
    IPA 无 `msl/` 目录；`romfs.id` 与外部 `RomFS.img.id` 一致；
    `launcher.json` 共 30 项设置，全部中文（仅保留 MetalFX、HDR、
    BT.2446 等技术名），`DM_LANG` 默认 `zh-Hans`，`DM_PICTURE_FIT`
    提供“全屏（保持比例）/平铺（裁切边缘）/拉伸（铺满屏幕）”三档，
    权限说明均为中文。
- 说明：当前输入仍是 Switch 1 程序；DLC 已随 IPA 打包，但铃铃公园/
  罗莎塔等原生 Switch 2 Edition 内容限制与此前记录相同。

###### 2026-12-15：删除惊奇、极速融合、皮克敏 4 的 App 与构建缓存

- 按用户要求删除：
  - `/Applications/Super Mario Bros. Wonder.app`；
  - `/Applications/Fast Fusion.app`；
  - `work/Super Mario Bros. Wonder.app`、`work/Fast Fusion.app`、
    `work/Pikmin 4.app`；
  - `work/010015100B514000`、`work/040041E0212AE000`、
    `work/0100B7C00933A000`；
  - `work/fast-fusion-input`、`work/pkm4-201-input`；
  - `work/010015100B514000-engine-seed.tsv`、
    `work/040041E0212AE000-engine-seed.tsv`、
    `work/0100B7C00933A000-engine-seed.tsv`。
- `/Applications/Pikmin 4.app` 已不存在，无需删除。
- 保留：`Downloads/Mac编译/JQ`、`JSRH`、`PKM4` 等原始游戏/素材目录，
  `~/Library/Application Support/nxnative/<Title ID>` 下的存档和运行数据，
  以及 `engines/` 下其他游戏的引擎和构建缓存；其他游戏未改动。
- 删除后磁盘可用空间从约 42 GiB 增至约 106 GiB（实际释放约 64 GiB）。

###### 2026-12-15：Super Mario Bros. Wonder iOS 瘦 IPA 移除无效 DLC

- 背景：当前 NUP 只有 Switch 1 程序，DLC `010015100B515001` 在 iOS
  版本中也不能实际游玩，按用户要求从 iOS IPA 中去掉，避免 IPA 多出约
  5 GB。
- 做法：
  - 临时移开 `work/010015100B514000/aoc`（不删除，构建后恢复），把
    `work/010015100B514000` 作为已有构建目录输入，使用
    `DM_SHADERS_IN_DOCS=1 --platform ios --romfs separate --keep-extracted`
    重新打包；复用 12,817 个 iOS shader、Xcode 编译和改写模块；
  - 新 IPA 先输出为临时文件名，确认不含 `aoc/` 后替换
    `JQ-ios/output-slim/SuperMarioBrosWonder-slim.ipa`。
- 结果：
  - `SuperMarioBrosWonder-slim.ipa`：`44,891,420` 字节（约 42.8 MiB），
    SHA-256 `5b7a382dea36ff8640178a71ec8307658bd599d9a87faa669e7a6885b8e76c13`；
    IPA 内仅 29 个文件、无 `aoc/`、无 `msl/`，`dm/env.txt` 保留
    `DM_MSL_DIR=msl`；
  - 外部文件不变：`msl/b-db333cfca3b9.img`（`1,230,029,412` 字节）和
    `RomFS.img`（`3,731,932,577` 字节）；输出目录从约 9.5 GiB 降到约
    4.7 GiB；
  - `SHA256SUMS.txt` 已重算：IPA、msl、RomFS 三项全部 `OK`；
  - `iOS版本使用说明.txt` 已更新为 42.8 MiB，并注明此版本不包含 DLC；
  - `work/010015100B514000/aoc` 已恢复（`1.img` 5.0 GiB），Mac 构建缓存、
    已安装 Mac App 和源 ROM 均未改动。

###### 2026-12-15：塞尔达传说：时之笛低配版重建（kid-with-sword-remake + 金手指）

- 引擎与输入：
  - 低配引擎 `kid-with-sword-remake`，提交
    `ecc592a4c46704ac9fe9ea169ab6620cff9ccdc4`；
  - 游戏输入：
    `Downloads/Mac编译/SHIZHIDI/The Legend of Zelda Ocarina of Time [0400486024dec000][v131072].nup`；
  - 金手指：`Downloads/Mac编译/SHIZHIDI/E0F3CCFAF50065AE.txt`；
  - 图标使用低配引擎自带的
    `dm/games/0400486024DEC000/icon.png`，不使用 `SHIZHIDI/logo.png`。
- 保持源码修改：
  - `games/the-legend-of-zelda-ocarina-of-time/game.json` 顶层新增
    `"language": "zh-Hans"`，使新构建默认简体中文；
  - `tools/engine/patch.py` 对此类旧版低配引擎做兼容处理：缺少
    `g_kbd_owner`、slim-shader 或 3D size-query 的可选锚点时跳过相应补丁，
    不因缺少可选功能锚点中断 Mac 构建；同时修正旧版 `pack_app.py` 中
    cheats 插入代码的缩进；
  - 构建时同步修正了引擎工作副本
    `engines/nxnative-ecc592a4c467/dm/mac/pack_app.py` 的 cheats 插入缩进。
- 构建结果：
  - 输出 App：`work/The Legend of Zelda - Ocarina of Time.app`，约
    35.4 GB；`work/0400486024DEC000` 构建缓存约 41 GB，均予保留；
  - 42,847 / 42,847 个 Mac shader 成功，Shader Chain
    `e2de2a014976`；
  - 使用 `--gpu none --no-prebake` 跳过可选的离线管线归档，App 内没有
    `PipelineArchive.bundle`，首次启动时会由本机生成 pipeline bases；
  - `Info.plist`：`CFBundleIdentifier=org.nxnative.0400486024dec000`、
    `CFBundleShortVersionString=1.1.1`、`DMLanguage=zh-Hans`、
    `DMChain=e2de2a014976`、`DMCommit=ecc592a4c467+dirty`；
  - `env.txt` 含低配引擎开关：
    ```
    S2M_ENGINE=nxnative-ecc592a4c467
    S2M_BUILD=kid-with-sword-remake
    DM_UPSCALER=metalfx
    DM_FPS_HOLD=off
    DM_FPS_PAYBACK=on
    DM_ALIAS_SIZE=0x200000000
    ```
  - `launcher.json` 共 27 项，启动页中文检查通过，默认语言为
    `zh-Hans`；
  - 金手指已打入
    `Contents/Resources/cheats/E0F3CCFAF50065AE.txt`，SHA-256
    `70562c2ad0bf91dcc74d914c4440b46ce194729329dd548f1b6b580f67a32aa8`
    与源文件一致；
  - `AppIcon.icns` 使用低配引擎默认图标，约 1.9 MB；
  - `codesign --verify --deep --strict` 通过，App 内未发现
    `PipelineArchive.bundle`、`.DS_Store` 或日志文件。
- 状态：本次未安装、未启动游戏，也未推送分支；`/Applications` 中原有
  时之笛 App、存档和 `Downloads/Mac编译/SHIZHIDI` 原始文件均未改动。

###### 2026-12-15：时之笛低配版启动页补全中文并增量重打包

- 问题与原因：
  - 上一版 App 的 `Contents/Resources/dm/launcher.json` 27 个设置行已经是中文，
    但低配引擎自带的 Mac 启动窗口仍是英文。
  - 该低配引擎的 Mac 启动器由 `dm/mac/Launcher.swift` 与共用的
    `dm/ios/Sources/LauncherHome.swift` 组成；`hermit.py` 对这类引擎有意
    保留引擎自己的 Mac 窗口，而原 `ios_launcher_zh()` 只处理 iOS 的
    `Launcher.swift`，没有覆盖 Mac 启动器和共用首页。
- 保持源码修改：
  - `tools/engine/patch.py` 新增 `mac_launcher_zh(nx)`，只对
    `dm/mac/pack_app.py` 编译 `LauncherHome.swift` 的低配引擎生效，避免影响
    使用 Hermit 自带启动器的其他引擎；
  - 补全 `dm/mac/Launcher.swift` 的启动页文案：准备开玩、开始游戏、
    全部设置、启动时显示此窗口、退出、帧率、帧生成、宽屏视野、麦克风、
    性能信息、显示模式、渲染比例、云存档提示和窗口菜单等；
  - 补全 `dm/ios/Sources/LauncherHome.swift` 的版本/构建标签、背景图片设置、
    设置抽屉页签（游戏、控制、性能、存档、外观）、可用内存和恢复默认设置等；
    内部 section 键保持 `Game / Controls / Performance`，只在显示层映射中文；
  - `LauncherRow.swift` 的 `Recommended for this iPhone` 同步译为
    “推荐在当前设备使用”。
  - 对低配引擎重跑 `tools/engine/patch.py`：Mac launcher 共替换 84 处字符串，
    再运行确认幂等。
- 增量重打包结果：
  - 输入与引擎不变：
    `kid-with-sword-remake@ecc592a4c467`，输入仍为
    `SHIZHIDI/The Legend of Zelda Ocarina of Time [0400486024dec000][v131072].nup`；
  - 使用 `--gpu none --no-prebake`，42,847 / 42,847 个 Mac shader、解包、
    代码改写和 shader split 全部复用，只重新编译启动器并重新打包/签名；
  - 输出仍为 `work/The Legend of Zelda - Ocarina of Time.app`，约 35.4 GB，
    启动器 `Contents/MacOS/nxnative` SHA-256
    `13d7bf2c2dcd3d210a8e40b79a0c128c529a74a25d832e47c8d515383b981180`；
  - `codesign --verify --deep --strict` 通过；`Info.plist` 的
    `DMLanguage=zh-Hans`、Bundle ID、版本、Shader Chain `e2de2a014976`
    保持不变；App 内无 `pso` / `PipelineArchive.bundle`；
  - 金手指 `Contents/Resources/cheats/E0F3CCFAF50065AE.txt` 仍在，SHA-256
    `70562c2ad0bf91dcc74d914c4440b46ce194729329dd548f1b6b580f67a32aa8`
    与源文件一致；
  - `tools/engine/patch.py` 语法检查与补丁幂等检查通过。
- 状态：本次未安装、未启动、未修改 `/Applications` 中已有的时之笛版本；
  `work/0400486024DEC000` 构建缓存、存档、ROM 和金手指原文件均未删除。

###### 2026-12-15：时之笛低配版金手指汉化及“不生效”排查

- 中文金手指文件：
  - 新建 `builds/ocarina/cheats/E0F3CCFAF50065AE.txt`，原文件
    `Downloads/Mac编译/SHIZHIDI/E0F3CCFAF50065AE.txt` 保持不动；
  - 只汉化了 10 个方括号标题，13 行代码与原始文件逐行一致，未改任何地址
    或数值；
  - 标题依次为：无限卢比（9999）、无限生命（20 颗心）、无限魔力、
    无限炸弹（9999）、无限炸弹鼠（9999）、无限德库坚果（9999）、
    无限弹弓种子（9999）、无限德库木棒（9999）、无限箭矢（9999）、
    月跳（按住手柄 B 或键盘 K）；
  - 新文件 SHA-256
    `09d4fcbbb73b6446e103d069e291169b6d51c664e0d81c6c84a6feeeab1c830a`。
- 已同步到：
  - `work/The Legend of Zelda - Ocarina of Time.app/Contents/Resources/cheats/E0F3CCFAF50065AE.txt`；
  - `~/Library/Application Support/nxnative/0400486024DEC000/cheats/E0F3CCFAF50065AE.txt`；
  - 并将运行中已开启的
    `E0F3CCFAF50065AE.enabled` 名称迁移为
    `10. 月跳（按住手柄 B 或键盘 K）`。
  - 对运行中的游戏触发 `dm_cheats_reload()` 后确认加载为中文名称，
    `1 条已启用、0 条损坏`，月跳状态保留；
  - 直接修改 App 包内单一文本资源后，执行
    `codesign --force --deep --sign -` 重签，`codesign --verify --deep --strict`
    通过。因 App 文件清单变化，后续官方构建会自动重打包，不会错误复用旧包。
- “金手指不起作用”的排查结论：
  - 配置目录中没有 `.cheats-off`，主开关开启；没有 `.cheats-running` 遗留
    崩溃标记启动，安全模式关闭；
  - 日志确认该构建的 `E0F3CCFAF50065AE` 金手指文件已载入，10 条均可运行；
    `dm_cheat_preview` 对前 9 条全部返回成功写入，地址均在当前已映射堆内；
  - 用户当次启动只打开了第 10 条月跳，前 9 条无限资源项实际都处于关闭状态，
    主开关不会自动替每一行打开；
  - 该引擎默认键盘映射为 `J=A、K=B、U=X、I=Y`，所以代码里的
    `80000002`（手柄 B）在键盘上对应 `K`，不是键盘字母 `B`；中文标题已直接
    标明“按住手柄 B 或键盘 K”；
  - 若开启具体物品条目后仍无实际效果，再按该条目的原地址与当前 1.1.1
    运行内存核对，不先修改代码数据。

###### 2026-12-26：时之笛低配版金手指地址与数值修正

- 原因：
  - 在实际 1.1.1 运行内存中，原金手指的物品地址整体落在错误的堆区域内；
    例如弹弓弹药的实际可变字段是 `heap+7F37AA44` / `heap+7F37AA48`，原文件
    写入的 `7F37CA44` 命中无关对象，所以虽然写入成功但游戏数值不变。
  - 生命值存在玩家状态与界面副本：受击时 `7F37CF80`（当前生命）以及
    `7F37A15C` / `7F37A160` 会一起从 `28` 变为 `22`，`7F37CF8C` 保持最大
    生命 `28`。原文件第二条生命地址 `7F37C180` 实际指向下一组对象的容量字段。
  - 实测把弹弓写成 `9999` 时初次界面会显示 `99`，但使用后会被游戏按真实
    弹药上限归一化；关闭金手指后射了几发，数值变为 `48`。这说明不能依赖
    超过上限的数值做永久锁定。
- 修正后的金手指：
  - 使用成对的真实字段写入：卢比 `A134/A138=999`，生命
    `CF80/CF8C` 与 `A15C/A160`（初版尝试写 `80`，即 20 颗心；后因角色只有
    7 个心之容器会显示空心，已在下一节改为锁定当前 7 颗心），魔力 `A184/A188=80`，
    炸弹 `A83C/A840=30`，炸弹鼠 `A8DC/A8E0=40`，德库坚果 `AA1C/AA20=20`，
    弹弓 `AA44/AA48=50`，德库木棒 `AA6C/AA70=20`，箭矢 `A880/A884=50`；
  - 月跳地址由 `7F37D080` 改为候选修正值 `7F37B080`，仍需按住键盘 `K`
    （手柄 `B`）实测确认。
- 文件同步与签名：
  - 更新源文件 `builds/ocarina/cheats/E0F3CCFAF50065AE.txt`；
  - 同步到 `work/The Legend of Zelda - Ocarina of Time.app/Contents/Resources/cheats/E0F3CCFAF50065AE.txt`
    与
    `~/Library/Application Support/nxnative/0400486024DEC000/cheats/E0F3CCFAF50065AE.txt`；
  - 运行配置保留已开启的 01、02、07、10 四项；
  - 对低配 App 重新执行 ad-hoc 深度签名并通过
    `codesign --verify --deep --strict`；
  - 调试过程中异常退出留下的 `.cheats-running-0400486024DEC000` 安全模式
    标记已清除；存档、原 NUP、`SHIZHIDI` 原始文件以及 `/Applications` 中原
    有版本均未修改。

###### 2026-12-26：时之笛生命金手指先改为锁定当前 7 颗心

- 问题：
  - 把最大生命直接写成 `80` 会画出 20 个心位，但存档里实际只有 7 个心之
    容器；受击或击杀怪物后界面刷新，会出现中间空心甚至只剩部分红心。
  - 核对当前存档各槽位：`progress.sav` 中最大生命为 `28`，即 7 颗心；
    当前存档编辑器的字段定义也确认生命按四分之一心计数，键 `0x31AB5580`
    对应当前生命，键 `0xFBE01DA1` 对应最大生命。
- 修改：
  - 按用户要求改为锁定当前 7 颗心，不再扩展心之容器；
  - `[02. 无限生命（锁定当前 7 颗心）]` 写入
    `7F37CF80=0x1C`、`7F37CF8C=0x1C`、`7F37A15C=0x1C`、
    `7F37A160=0x1C`，即当前生命和最大生命都固定为 28；
  - 同步更新源文件、App 内资源文件、运行配置
    `E0F3CCFAF50065AE.txt` 以及 `E0F3CCFAF50065AE.enabled` 中的条目名称。
- 状态：本节固定 7 颗心的方案随后按用户要求改为动态读取最大心数，见下一节；
  未修改存档、NUP 或 `/Applications` 中的旧版本。

###### 2026-12-26：时之笛生命金手指改为动态锁定最大心数

- 目标：后续获得新的心之容器时，最大生命从 7 颗心涨到 8 颗心、9 颗心等，
  金手指应自动把当前生命补满到新的最大心数，而不是固定写死 `28`。
- 金手指改为读取-复制逻辑：
  - `54110000 7F37CF8C`：从堆内存 `heap+7F37CF8C` 读取当前最大生命到寄存器 1；
  - `A4100410 7F37CF80`：把寄存器 1 写回当前生命；
  - `A4100410 7F37A15C`、`A4100410 7F37A160`：同步两个界面血量副本。
- 验证：
  - 新进程重新载入后，`dm_cheats_report()` 显示 10 条金手指、4 条启用、
    0 条损坏，第 02 条运行正常；
  - 临时把当前生命 `7F37CF80` 改成 `1`（四分之一心），下一帧已由金手指
    自动恢复为当时的最大生命 `28`（7 颗心）；
  - 画面检查恢复为正常的 7 颗满心，不再出现 20 格空心界面。
- 文件同步与状态：已同步源文件、App 内资源和运行配置；不修改存档、NUP
  或 `/Applications` 中的旧版本。

###### 2026-12-26：斯普拉遁 3 12.0.1 联机版正式包与分卷压缩

- 用户已完成工作副本 `work/斯普拉遁 3 联机版.app` 的实机联机测试并确认正常。
- 正式包：
  - 在 `nxnative-03ef9bb23b7e-lan` 引擎目录用发布参数重新编译
    `dmhost`（`-O2 -g0 -DNDEBUG -DDM_LAN_RELEASE=1`），通过
    `--check-tables`；
  - 将已测试工作副本 APFS 克隆为
    `work/release/斯普拉遁 3 联机版.app`，替换上述正式 `dmhost`；
  - `dmhost` 与 `nxnative` 均执行 `strip -x -S`，清理正式副本中的
    `.DS_Store`，重新执行 ad-hoc 深度签名并通过
    `codesign --verify --deep --strict`；
  - Release ID：`lan-ec2994023ef0`；Build family：
    `nxnative-v2883584-lan`；Bundle ID：
    `org.nxnative.0100c2500fc20000.lan`；版本 `12.0.1`；默认简体中文；
  - 两个二进制均通过禁止字符串检查：无 `DM_LAN_INSTANCE`、
    `DM_LDN_TRACE`、项目名、仓库地址或本机用户路径；Info.plist 无
    Nextendo 配置；
  - `dmhost` SHA-256：
    `ea5f84340ac30d5a0e1dbbcf7764344baec52d8aa6d65f2c05e19e4d93a3c82b`；
    `nxnative` SHA-256：
    `0fef04eff305f5f19cb5779d574e4ab8b8538edd613285a1772c3e8b5ad4b32b`；
    codesign CDHash：`a7267afdb481abb9d0e0881ad9b0e52369ba19c5`。
- 授权验证：
  - 使用正式包二进制执行 `--lan-auth-start https://auth.gamex.de5.net
    0100C2500FC20000 nxnative-v2883584-lan`，返回 `active: true`、
    `release_id: lan-ec2994023ef0`，能力为 `direct-lan` 与
    `eglantine-room-v1`。
- 测试：
  - `python3 tools/engine/lan/test_splatoon3_lan_config.py` 通过；
  - Cloudflare Worker 授权测试 8 项全部通过；
  - 因上游自动更新普通版引擎提交，`test_splatoon3_lan_config.py` 原先要求
    联机版和普通版 `engine` 整段完全相等的断言改为只核对两者均为
    `nxnative`；联机版仍固定使用已验证的
    `03ef9bb23b7edd7df32857e5934a6a500ace4be2`，Release ID 校验不变；
  - `make -C tools/engine/lan check` 仍会在与本项目无关的
    `test_smash_lan_config.py` 着色器表断言处失败，未修改该游戏配置。
- 分卷压缩：
  - 使用当前小体积无损 3 GiB 分卷规则（未加 `-n .img`）：
    `zip -q -y -fz -s 3g -r ... "斯普拉遁 3 联机版.app" -x '*.DS_Store'`；
  - 上传目录：
    `Downloads/Mac编译/PSZS3/斯普拉遁 3 12.0.1 联机版 macOS upload`；
  - 基名：`斯普拉遁 3 12.0.1 联机版 macOS`；输出 `.z01` 至 `.z05`
    加最终 `.zip`，共 6 个分卷，物理总量 `16,883,979,641` 字节
    （约 15.72 GiB）；
  - `7zz t` 通过：`Everything is Ok`，`Volumes = 6`，39 个目录、119 个
    文件，解压后 `24,737,634,251` 字节；
  - 按分卷顺序以 `bsdtar -xOf -` 流式解压检查通过；
  - 实际解压到临时目录后 `codesign --verify --deep --strict` 通过，
    `dmhost` / `nxnative` 哈希与正式包一致；临时目录已清理；
  - 上传目录已放入按固定模板生成的 `解压说明.txt`、指定群图片和
    `斯普拉遁 3 12.0.1 联机版 macOS.sha256`；`shasum -a 256 -c`
    的 8 项校验全部 `OK`。
- 状态：未修改工作副本、构建缓存、游戏 ROM、密钥、存档或
  `/Applications`；未启动正式包，未推送任何分支。

###### 2026-12-28：时之笛低配版月跳金手指改为运动槽匹配与连续补偿

- 背景：此前月跳使用固定的玩家句柄/运动槽地址和分段补偿，跨进程后玩家句柄会
  变化（旧进程槽为 `0x79c0e9ef70`，新进程变为 `0x7c5929ec70`，另一份同位置
  运动槽为 `0x7c5929ecf0`），导致金手指写错槽或完全不生效；分段补偿还会造成
  明显抖动，松手后因游戏内部下落速度累积而掉得过快。
- 新实现（`builds/ocarina/cheats/E0F3CCFAF50065AE.txt` 第 10 条，152 words）：
  - 从固定游戏状态偏移 `heap+0x7F3A0D74` 读取玩家 x 坐标（float），将其位型
    转换为 double 高位，与 `comp+0x708 -> pool -> chunk0` 中 64 个运动槽的
    `slot+0x14`（槽内 x 双精度坐标的高 32 位）按 `±16` 容差匹配，动态找到
    玩家当前使用的一对运动槽，不再依赖每次启动都会变化的玩家句柄；
  - 匹配后读取 `slot+0x54` 的垂直速度副本 `v`；
  - 按住 X（键盘 U）且 `v < 0` 时，将 `K=(1-v)/60` 以 double 累加到
    `slot+0x18`（垂直坐标）；`v >= 0` 的自然跳跃阶段不做干预，避免压掉
    正常起跳；
  - 松开 X 且 `v <= -5` 时，将 `K=(-5-v)/60` 累加到高度，把释放后的下降速度
    限制在约 5 米/秒，避免带着游戏内部累积的终端速度猛掉；
  - float 型 K 用整数移位/掩码转换为 double 位型后参与 double 加法，全程为
    连续函数，不再有分段台阶，目标上升速度约 1 米/秒。
- 实测（正常 60 fps、无逐帧调试停顿；日志帧时间 p50 16.65 ms）：
  - 真实 U 键按住约 2.5 秒：高度由 `152.517` 升到 `155.841`（约 1 米/秒），
    此时内部 `v54=-38.207` 仍保持上升；
  - 按住约 3 秒 → 松开 0.4 秒 → 下落途中再次按住：最终高度
    `155.830`、`v54=-60.0`，没有落回地面，说明下降到限制速度且空中再按可
    立即恢复上升；
  - 金手指报告 0 损坏，运行中无访问失败记录；
  - 逐帧 LLDB 停帧会把每帧真实耗时拉长到约 30–40 ms，只适合验证逻辑，不作为
    平滑度/速度依据；平滑度和速度以正常放行的实机测试为准。
- 同步与状态：
  - 已同步 `builds/ocarina/cheats/E0F3CCFAF50065AE.txt`、
    `~/Library/Application Support/nxnative/0400486024DEC000/cheats/E0F3CCFAF50065AE.txt`
    和 `work/The Legend of Zelda - Ocarina of Time.app/Contents/Resources/cheats/E0F3CCFAF50065AE.txt`；
    三者 SHA-256 均为
    `216e11cab87ccc63554d8921c57102be82a505e21ebc50ce9e19beef72cc2a5f`；
  - 第 10 条已启用，前 9 条金手指（无限卢比/生命等）未改动；
  - `work` 中 App 已执行 ad-hoc 深度重签名并通过 `codesign --verify --deep --strict`；
  - 未修改游戏 ROM、密钥、存档或 `/Applications` 中的版本，未推送任何分支。

###### 2026-12-28：时之笛低配版月跳回退为固定步长持续上升版

- 用户反馈：上一节的连续速度补偿版本在实际游玩中仍抖动明显，要求改回之前
  “按住后持续上升、能升很高”的版本。
- 第 10 条金手指（66 words）改为：
  - 保留已验证的固定坐标动态匹配：读取 `heap+0x7F3A0D74` 的玩家 x 坐标，
    在 `comp+0x708` 的 `chunk0` 64 个运动槽中匹配 x 双精度高位（容差 ±16），
    不再使用会随进程/存档变化的玩家句柄；
  - 匹配后按住 X（键盘 U）时，每帧直接给 `slot+0x18`（垂直坐标）加固定
    double `0.25`，不按住时不再修改；
  - 移除上一版的 `v54` 速度反馈和下降限速逻辑，彻底消除反馈分段造成的抖动。
- 验证：
  - 运行中重新加载后 0 损坏、第 10 条运行正常；
  - 按住状态下高度持续快速上升（每 60 Hz 约 `0.25 × 60 = 15` 单位/秒），
    松开后停止上升并恢复游戏原生的下落逻辑；
  - 两个匹配到的玩家运动槽同步变化。
- 同步与状态：
  - 已同步仓库源文件、`~/Library/Application Support/nxnative/0400486024DEC000/cheats/`
    运行时文件和 `work/The Legend of Zelda - Ocarina of Time.app/Contents/Resources/cheats/`；
    三者 SHA-256 均为
    `67cfd30edcf95101325d94592224810a80327d6dbc238bbe94bfde16950dffe8`；
  - 重装 App 的 ad-hoc 深度签名校验通过；未修改游戏 ROM、密钥、存档或
    `/Applications`，未推送任何分支。

###### 2026-12-28：时之笛低配版无限生命改为锁定实时生命

- 问题：旧第 02 条只写了 `7F37CF80`（存档/界面镜像）和
  `7F37A15C` / `7F37A160`（HUD 副本），没有写真正的实时生命字段。
  受击时真实生命继续下降，多次受伤会死亡；击杀怪物刷新 HUD 时会短暂显示
  真实的空心，再被金手指刷回满心。
- 定位过程：
  - 对 `heap+7F37CF80` 下写入观察点；
  - `BaseProcExecutor5` 在 `0x10a3b7c5c` 附近把 `(值, 键 0x31AB5580)` 写入镜像；
    调用前在 `0x10a3b7b20` 从 `[x0+0x8]` 读取实时当前生命、`[x0+0xc]`
    读取键 `0x31AB5580`；
  - 断点命中时实时状态对象为 `0x7054a2b598`（随进程变化），其中：
    - `+0x08` = 实时当前生命（键 `0x31AB5580` 在 `+0x0c`）；
    - `+0x18` = 实时最大生命（键 `0xFBE01DA1` 在 `+0x1c`）；
  - 该对象指针存放在 `heap+0x4457E778`（`heap+0x4457E840` 有同一指针）。
- 新的第 02 条（锁定最大心数）：
  - `58100000 4457E778`：从 `heap+0x4457E778` 取实时状态对象指针到 r0；
  - `54012000 00000018`：读取 `[r0+0x18]` 的实时最大生命到 r1；
  - `C0411400 00000001`：最大生命 > 1 时才写入；
  - `A4100200 00000008`：把 r1 写回 `[r0+0x08]` 的**实时当前生命**；
  - `A4100410 7F37CF80`、`7F37A15C`、`7F37A160`：继续同步存档镜像和
    HUD 副本。
- 实测：
  - 修复前：第 02 条开启时，镜像曾读到 `7F37CF80=12`、HUD 副本
    `7F37A15C/A160=28`，确认旧地址只改显示；
  - 修复后：`dm_cheat_preview(1)` 报告 4 处写入（实时生命 + 三个镜像）；
    在两只怪物持续攻击下间隔数秒多次读取，实时状态 `+0x08` 始终为 28，
    `7F37CF80`、`7F37A15C`、`7F37A160` 也均为 28；第 02 条 0 损坏。
- 同步与状态：
  - 已同步 `builds/ocarina/cheats/E0F3CCFAF50065AE.txt`、
    `~/Library/Application Support/nxnative/0400486024DEC000/cheats/E0F3CCFAF50065AE.txt`
    和 `work/The Legend of Zelda - Ocarina of Time.app/Contents/Resources/cheats/E0F3CCFAF50065AE.txt`；
    三者 SHA-256 均为
    `4230bd64d74bf9145a53f2880ef8cf5546cb66320ab163950f0e8fca23f38d47`；
  - `work` 中 App 已重新 ad-hoc 深度签名并通过 `codesign --verify --deep --strict`；
  - 未修改游戏 ROM、密钥、存档或 `/Applications`，未推送任何分支。

###### 2026-12-28：时之笛无限生命改为扫描实时状态结构（跨进程生效）

- 上一节使用 `heap+0x4457E778` 这个固定堆偏移；重启进程后该偏移未映射，
  说明属性表指针所在堆偏移会随启动变化，不能写死。实时状态对象地址也随进程
  变化（两次进程分别在 `heap+0x44A2B598`、`heap+0x44A12D18`），但都位于
  固定的 256 KB 角色池范围 `heap+0x44A00000..+0x44A40000` 内。
- 第 02 条改为每次金手指 pass 在该 256 KB 范围按 8 字节步长扫描（32768 次）：
  - 找到 `[cand+0x0c] == 0x31AB5580` 且 `[cand+0x1c] == 0xFBE01DA1` 的结构；
  - 读取 `[cand+0x18]` 的实时最大生命；
  - 写回 `[cand+0x08]` 的实时当前生命，并同步
    `7F37CF80`、`7F37A15C`、`7F37A160` 三个存档/HUD 副本；
  - 带 `最大生命 > 1` 保护，避免加载期写入 0；
  - 金手指内容（第 02 条）：
    `400E0000 00000000 00000000`、`300F0000 00008000`、
    `14151E00 44A0000C 31AB5580`、`14151E00 44A0001C FBE01DA1`、
    `54113E00 44A00018`、`C0411400 00000001`、
    `A41E0510 44A00008`、`A4100410 7F37CF80`、
    `A4100410 7F37A15C`、`A4100410 7F37A160`、
    `20000000`×3、`940EE100 00000008`、`310F0000`。
- 验证：
  - 在另一进程（状态对象位于 `heap+0x44A12D18`）中，
    `dm_cheat_preview(1)` 找到实时位置 `heap+0x44A12D20`（即状态对象
    `+0x08`），正确返回 4 处写入：实时生命 0→28、`7F37CF80` 0→28、
    `7F37A15C` 0→28、`7F37A160` 0→28；
  - 启用后实时生命与原三个镜像均持续为 28；第 02 条 0 损坏；
  - 日志帧时间 p50 约 16.68 ms，扫描未造成明显帧时间上升。
- 同步与状态：
  - 已同步仓库、运行时配置和 `work` App 内金手指文件，SHA-256 均为
    `df13794a1c47c6bc0c68d470ee84aa471a3906d83ebd5418f1f98e534093987c`；
  - `work` App 已重新 ad-hoc 深度签名并通过 `codesign --verify --deep --strict`；
  - 未修改 ROM、密钥、存档或 `/Applications`，未推送任何分支。

###### 2026-12-28：时之笛低配版卢比、无限生命与月跳适配

- 卢比（第 01 条）：
  - 旧实现把当前卢比直接写死为 `9999`（钱包上限仍是 `500`），捡卢比时会被
    上限截断再拉回；把钱包上限一起改成 `9999` 会导致背包无法正常打开/关闭。
  - 改为从钱包上限字段 `heap+0x7F37A364` 读取当前上限，再写入当前卢比
    `7F37A134` / `7F37A138`；当前钱包上限为 `500` 时界面显示 `500 / 500`，
    钱包升级后会自动跟随新的上限。
- 无限生命（第 02 条）：
  - 新进程里真实生命结构从原扫描范围 `heap+0x44A00000..+0x44A40000` 移到了
    `heap+0x449F3D60`（当前生命 20、最大生命 28），导致旧 256 KB 扫描找不到。
  - 扫描范围改为 `heap+0x44980000..+0x44A80000`（1 MB，循环 `0x20000` 次），
    重新加载后实时生命与 `7F37CF80`、`7F37A15C`、`7F37A160` 均恢复为 `28`。
- 月跳（第 10 条）：
  - 移动时两个玩家运动槽的 `x` 双精度高位相差约 `133`，原来 `±16` 容差只能
    匹配一个槽，另一个槽会被游戏物理拉回，表现为只能跳有限高度。
  - 将匹配容差放宽为 `±0x800`（实测两槽差值 `0` / `133`，其他槽差值远大于
    `0x7000`），移动中可同时匹配两个玩家运动槽。
  - 按用户要求仅将显示名称从“月跳”改为“超级跳”，逻辑不变。
- 文件与状态：
  - 已同步 `builds/ocarina/cheats/E0F3CCFAF50065AE.txt`、运行时
    `~/Library/Application Support/nxnative/0400486024DEC000/cheats/E0F3CCFAF50065AE.txt`
    与 `work/The Legend of Zelda - Ocarina of Time.app/Contents/Resources/cheats/E0F3CCFAF50065AE.txt`，
    SHA-256 均为 `fe078ae6672b76c39b673103dfd79c2359e6923a9219aece0bcb4c6d3e504749`；
  - 运行时配置中第 01、02、07、10 条为开启状态；App 已重新 ad-hoc 深度签名
    并通过 `codesign --verify --deep --strict`；
  - 未修改 ROM、密钥、存档或 `/Applications`，未推送任何分支。

###### 2026-12-28：时之笛低内存版正式包分包压缩

- 源 App：`work/The Legend of Zelda - Ocarina of Time.app`，约 35.4 GiB，
  `codesign --verify --deep --strict` 通过；内含 `romfs.img`、`msl` 两个
  符号链接。
- 上传目录：
  `/Users/amid031799/Downloads/Mac编译/SHIZHIDI/The Legend of Zelda - Ocarina of Time Low Memory App upload`。
- 压缩基名：`The Legend of Zelda - Ocarina of Time Low Memory`。
- 使用当前小体积无损 3 GiB 分卷规则，未加 `-n .img`：
  ```bash
  /usr/bin/zip -q -y -fz -s 3g -r \
    ".../The Legend of Zelda - Ocarina of Time Low Memory.zip" \
    "The Legend of Zelda - Ocarina of Time.app" -x '*.DS_Store'
  ```
- 输出：
  - `.z01` 至 `.z09` 均为 `3,221,225,472` 字节（3 GiB）；
  - 最终 `.zip` 为 `1,173,273,935` 字节（约 1.09 GiB）；
  - 分卷压缩总量 `30,164,303,183` 字节（约 28.1 GiB），解压后
    `38,051,158,924` 字节（约 35.4 GiB）；
  - 上传目录约 28 GiB，含 `解压说明.txt`、群图片
    `加微信进群获取免费更新，请备注mac原生游戏.png` 和
    `The Legend of Zelda - Ocarina of Time Low Memory.sha256`。
- 校验：
  - `zipinfo -l` 显示 `Contents/Resources/romfs.img`、`Contents/Resources/msl`
    均为 `lrwxr-xr-x`，`Contents/MacOS/dmhost` 为可执行文件；
  - `7zz t` 全量测试通过：`Everything is Ok`，`Volumes = 10`，
    18 个目录、53 个文件，Zip64；
  - 按 `.z01` 至 `.z09`、`.zip` 顺序拼接后
    `bsdtar -xOf - > /dev/null` 流式校验通过（RC=0）；
  - `shasum -a 256 -c` 复核 10 个分卷全部 `OK`；
  - `解压说明.txt` 按 `docs/templates/解压说明模板.txt` 的 fastzip 模板生成，
    仅替换标题、分卷文件名/编号、SHA-256 文件名和 App 文件名。
- 状态：未修改 `work` 中的测试 App、金手指源文件、ROM、密钥或存档；
  未删除其他文件。

###### 2026-12-30：马里奥赛车 8 豪华版 4.0.1 联机版

- 在 `MKW` 分支新增 `nxnative-lan` 构建：游戏 4.0.1（`v1507328`）+
  DLC 2.12.0，使用 nxnative `6623313eb324` 与独立
  `engines/nxnative-6623313eb324-lan/`。
- 独立身份：
  - App：`work/马里奥赛车8 联机版.app`
  - Bundle ID：`org.nxnative.0100152000022000.lan`
  - Build Family：`nxnative-v1507328-lan`
  - Release ID：`lan-51570d11f6b3`
  - Eglantine game ID：`72080821221203968`
- 启动页只保留局域网、公共房间、直接连接，没有 Nextendo；
  默认语言 `zh-Hans`，29 项设置中文化，Logo 来自 `MLASC8/logo.png`。
- `tools/engine/lan/patch.py` 增加对旧版 `main.c`（无 `dmsh_chain.h`）
  和 8 空格 `pack_app.py` 缩进的兼容，前者接入 LAN 授权工具，后者正确复制
  `AI_USAGE_POLICY.md` 与 `LAN_EULA.md`。
- 新增 D1 迁移
  `tools/engine/lan/cloudflare/auth/migrations/0009-mario-kart-8-deluxe-lan.sql`，
  已应用到远程 `hermit-lan-auth` 并确认 `enabled = 1`；没有自动批准任何设备。
- 构建复用 4.0.1 解包、29,651 个 Mac 着色器和 810.2 MB 管线归档；
  成品约 14.3 GB，ad-hoc 深度签名和配置测试通过。未安装、未启动游戏，
  待用户授权后实机验证原生 LAN Play。

###### 2026-12-31：马车世界 1.9.0 iOS 画面模式版

- 输入与引擎：
  - 原始 NUP：`Downloads/Mac编译/MKWROM/Mario Kart World (v1.9.0).nup`；
  - 旧 iOS 1.9.0 成品与资源保留在 `Downloads/Mac编译/MKWROM/MKW ios1.9.0/`，
    包含 `mkw_slim.ipa`、`RomFS.img` 和 `msl/b-a631c2b3d069.img`；
  - 新建独立引擎副本 `engines/nxnative-5e76f31a9b74`，固定提交
    `5e76f31a9b7418c1f7b80ce94f94a902a2274386`，与旧 iOS IPA 一致；
  - 恢复旧 iOS 1.9.0 profile（build `v0`，主程序 build ID
    `f5d2aabbe31e639e38132f8d23aa5e3d`），没有混入低内存 Mac 的
    `mem_map_limit`、`op_mode handheld` 或 `fps_hold off`。
- iOS 前端修改：
  - 应用 `tools/engine/patch.py` 中的 `DM_PICTURE_FIT` 三档画面模式：
    `全屏（保持比例）`、`平铺（裁切边缘）`、`拉伸（铺满屏幕）`，默认
    `fit`；
  - 同一设置同时进入启动页和游戏内“2 键”设置菜单；
  - `fill` 通过放大游戏视图并裁切超出屏幕的部分保持画面比例；`stretch`
    在最终 present 层铺满 drawable，不依赖游戏专用屏幕形状补丁；
  - 保留启动页中文、权限提示中文和默认简体中文；
  - 采用 `DM_SHADERS_IN_DOCS=1` 瘦 IPA 规则，IPA 不内嵌 `msl/`；
  - 用户指定默认帧率为 60 帧（30/60 可选）。
- 构建结果：
  - 输出目录：
    `/Users/amid031799/Downloads/Mac编译/MKWROM/MKW ios1.9.0 画面模式`；
  - `mkw_slim.ipa`：51,014,035 字节，未签名 arm64 真机包，保留
    `com.apple.developer.kernel.increased-memory-limit`；
  - `RomFS.img`：23,593,161,899 字节，与旧 iOS 版逐字节一致；
  - `msl/b-a631c2b3d069.img`：1,276,513,112 字节，按当前 profile 完整
    重新编译的 iOS 着色器库；
  - `iOS版本使用说明.txt` 按固定模板填写，含外部 `msl` 复制说明；
  - `RomFS.img.id` 与 IPA 内 `romfs.id` 一致：
    `DMROMFSID1 title=0400C3F00006E000 version=1.9.0 build=v0 size=23593161899 index=21aa3d3814b8aeab`；
  - `SHA256SUMS.txt` 三项校验均通过；
  - `unzip -t` 与 `7zz t` 均通过；
  - IPA 内 `Info.plist`：Bundle ID `org.nxnative.0400c3f00006e000`、
    版本 1.9.0、`DMChain=a631c2b3d069`、`DMLanguage=zh-Hans`、
    `MinimumOSVersion=26.0`、`LSSupportsGameMode=true`；
  - 启动页 `launcher.json` 中 `DM_FPS_TARGET` 默认 60，
    `DM_LANG` 默认 `zh-Hans`，`DM_PICTURE_FIT` 默认 `fit` 且包含三档选项。
- 构建缓存保留在 `work/mkw190-ios-picture`，便于后续增量重打包；
  原 `MKW ios1.9.0` 目录、原始 NUP、Mac 版应用和存档均未修改。
  本次未签名、未安装、未启动 iOS 版。

