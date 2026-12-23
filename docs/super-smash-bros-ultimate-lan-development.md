# Super Smash Bros. Ultimate LAN 开发记录

状态：已完成重构后的 `nxnative-lan` 构建并生成工作副本
`/Users/amid031799/Documents/GitHub/switch2mac/work/任天堂明星大乱斗 特别版 联机版.app`。
已在单 Mac 上验证局域网建房、IP 直连；EasyTier 虚拟网卡选择已按马车世界
联机版逻辑并入但尚待实机验证。尚未安装、压缩或发布正式包。

## 固定信息

| 项目 | 当前值 |
|---|---|
| 游戏 | Super Smash Bros. Ultimate / 任天堂明星大乱斗 特别版 |
| Title ID | `01006A800016E000` |
| 游戏版本 | update `v2031616` / 13.0.5 |
| 普通构建 | `nxnative` |
| 联机构建 | `nxnative-lan` |
| 引擎 | nxnative `5aac12194ecc27109f5dc67f0c3b1c899862ffe2` |
| LAN 源码目录 | `tools/engine/lan/` |
| LAN 引擎目录 | `engines/nxnative-5aac12194ecc-lan/` |
| 构建族 | `nxnative-v2031616-lan` |
| Release ID | `lan-c18435638bb4` |
| App | `work/任天堂明星大乱斗 特别版 联机版.app` |
| Bundle ID | `org.nxnative.01006a800016e000.lan` |
| Eglantine game ID | `72174692027785216` |
| 授权能力 | `direct-lan`、`eglantine-room-v1` |
| Nextendo | 不启用 |

## 接口覆盖

从 13.0.5 主程序动态符号表检查：

- `nn::ldn` 27 项；
- `nn::socket` 37 项；
- `nn::nifm` 10 项。

大乱斗依赖的 `ConnectPrivate`、`SetWirelessControllerRestriction` 和
Pia 的 socket 路径均已覆盖。`tools/engine/lan/hle_ldn.c` 在原有 LAN
LDN 实现上补回：

- `SetWirelessControllerRestriction`：仅在 `LDN_INIT` 接受 0/1，其他值返回
  `LDN_RES_INVALID_ARG`，其他状态返回 `LDN_RES_INVALID_STATE`；
- `GetNetworkInfo(NetworkInfo, NodeLatestUpdate, int)` 兼容入口；
- `ClearAcceptFilter`。

`tools/engine/lan/hle_lan_socket.c` 另外补齐 Smash 使用的旧版
`GetAddrInfo`、`FreeAddrInfo` 和 `GAIStrError` 符号。`MakeIpv4Address`
与 `Inet*` 是 SDK 内的纯函数，和上游 nxnative 一样由 guest SDK 执行。

## 游戏身份

`hermit.py` 和 `tools/engine/lan/patch.py` 写入：

```text
DM_LAN_GAME_NAME=Super Smash Bros. Ultimate
DM_LAN_GAME_SSID=Super Smash Bros. Ultimate LAN
DM_LAN_GAME_MATCH_NAMES=super smash bros ultimate,super smash bros.,ssbu,大乱斗,任天堂明星大乱斗
DM_LAN_BUILD_FAMILY=nxnative-v2031616-lan
DM_EGLANTINE_GAME_ID=72174692027785216
```

`72174692027785216` 等于 `0x01006A800016E000`，与 Eglantine 公共大厅中
Super Smash Bros. Ultimate 的 `preferredGameId` 一致，因此公共房间筛选和
Lichii/Eglantine 房间互通使用同一个游戏 ID。

## 构建

```bash
.venv/bin/python hermit.py build \
  "/Users/amid031799/Downloads/Mac编译/MXDLD" \
  --engine nxnative-lan --lan \
  --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" \
  --icon "/Users/amid031799/Downloads/Mac编译/MXDLD/logo.png" \
  --title-id 01006A800016E000
```

2026-12-22 起按新的长期规则，联机版兼容的金手指默认一并打包，
`--lan` 与 `--cheats` 可同时使用；此前已生成的旧联机包未包含金手指。
`nxnative-lan` 与普通 `nxnative` 共用
`games/super-smash-bros-ultimate/shader_list-nxnative.tsv`。

本次构建复用现有的 13.0.5 提取、99 个 DLC、98 个 NRO 和 Mac 着色器库，
重新校验了 35,012 条 Mac 着色器，并生成：

- Mac LAN host：`Contents/MacOS/dmhost`；
- 21,368 条唯一管线、0 条遗漏的 `applegpu_g15s` 管线归档，3.3 GB；
- 99 个 DLC；
- 25.8 GB App。

## 授权

D1 `game_catalog` 已加入：

```sql
('01006A800016E000', 'Super Smash Bros. Ultimate', 'lan-v1',
 '["direct-lan","eglantine-room-v1"]', 1, unixepoch())
```

迁移文件：
`tools/engine/lan/cloudflare/auth/migrations/0006-super-smash-bros-ultimate-lan.sql`。
该迁移已应用到远程 `hermit-lan-auth` D1。每个 Mac 仍需按
`device_id + game_id` 单独申请并批准 Grant；启用目录不会自动批准设备。

## 测试

不启动游戏的检查：

```bash
python3 tools/engine/lan/test_smash_lan_config.py
make -C tools/engine/lan check
node --test tools/engine/lan/cloudflare/auth/test/worker.test.mjs
```

后续实机验证建议：

1. 启动 `work/任天堂明星大乱斗 特别版 联机版.app`，在启动页申请并批准
   Smash 专属 Grant。
2. 确认启动页只出现“局域网 / 公共房间 / 直接连接”，没有 Nextendo。
3. 两台 Mac 在同一局域网分别进入“本地联机 / Local Wireless”，一方建房，
   另一方刷新并加入，验证最多 8 人房间。
4. 用 Lichii/Eglantine 公共房间或 IP 直连验证 Mac 与 PC 互通。
5. 检查 `~/Library/Logs/nxnative/01006A800016E000.log` 中的
   `ldn Initialize`、`CreateNetwork` / `Scan`、`dm_lan_create_network`
   和 Pia socket 日志。

单 Mac 双实例脚本已加入 `01006A800016E000`：

```bash
python3 tools/engine/lan/run_single_mac.py \
  --title-id 01006A800016E000 \
  --fresh
```

本次构建采用 `DM_LAN_RELEASE=1` 的双 Mac 正式路径，`DM_LAN_INSTANCE` 与
`DM_LDN_TRACE` 已编译排除；单 Mac 双实例测试需要另建一份不带
`DM_LAN_RELEASE=1` 的临时测试 App，不能直接对该工作副本使用上述脚本。

## 读完条闪退修复

首次运行在读完启动进度条后退出，日志显示：

```text
[RED] sf: the game connects to service friend:u itself, which the host does not serve
Break#1 reason=0 Result=0xe15
launcher: the host exited with 42
```

根因不是授权失败，也不是游戏数据损坏，而是
`tools/engine/lan/patch.py` 的 `remove_call()` 在删除新版 `nifm` 网络配置
函数时只检查了首行是否以 `}` 结尾。SDK 21 的 `nifm` 函数在下一行才闭合，
旧解析器因此把后面的 `friends::GetFriendList` 空列表钩子和 `ngc` 钩子
一起误删，导致大乱斗调用好友列表时直接进入 SDK 的 `friend:u` 服务路径。

修复内容：

- `remove_call()` 改为按花括号层级、字符串和注释识别完整函数体；
- `test_smash_lan_config.py` 增加回归检查，确保只删除目标函数、不吞掉后续
  的 `friends` 钩子；
- 从主引擎恢复 `hle_offline.c` 和 `hle_net.c`，重新应用固定后的 LAN
  补丁；
- 重新编译 LAN `dmhost`，通过 `--check-tables`；
- 把新 `dmhost` 替换进工作副本 App，分别重签内部 host 和整个 App，
  `codesign --verify --deep --strict` 通过。

这次只增量替换了 `dmhost` 并重新签名，没有重编着色器、没有重新生成
管线归档，也没有启动游戏。

## 创建房间连接错误修复

点击“创建房间”时游戏提示“发生连接错误”。正式包把联机日志编译掉了，
因此先用一份不带 `DM_LAN_RELEASE=1` 的诊断 `dmhost` 复现，并在工作副本
的 `Contents/Resources/dm/env.txt` 临时加入 `DM_LDN_TRACE=1`。

诊断日志确认 LDN 流程已成功：

```text
[ldn] state 1 -> 2
[ldn] state 2 -> 3
[ldn] created network on 172.16.145.2:11452
[dm] [lan] socket: Bind(fd=128, address=0.0.0.0:12345) -> 0
```

修复内容：

- `hle_ldn.c` 增加 `ldn_resolve_lcid()`：游戏传入
  `UINT64_MAX`（AutoLocalCommunicationId）时读取 `control.nacp`
  偏移 `0x30B0` 的 local communication id，否则回退
  `DM_GAME_PROGRAM_ID`；
- `NetworkConfig` 的 LCID 和 `lc_version`（偏移 +20）以及
  `ScanFilter` 的 LCID 在 `Scan` / `ScanPrivate` / `CreateNetwork` /
  `CreateNetworkPrivate` / `ConnectPrivate` 中统一归一化；
- LDN 失败结果改为返回 `RES_LDN_INVALID_STATE` /
  `RES_LDN_INVALID_ARG`，读接口失败时清零输出；
- 补齐 `SetWirelessControllerRestriction`、`ClearAcceptFilter` 和
  `GetNetworkInfo(NetworkInfo, NodeLatestUpdate, int)`；
- `patch.py` 新增 `patch_friends_lan()`，在 LAN 构建中放行
  `friends::GetPlayHistoryRegistrationKey` 和 `AddPlayHistory`。

验证：诊断复现中成功创建网络并绑定 Pia 的 UDP socket，用户确认建房正常；
`test_smash_lan_config.py` 和 `make -C tools/engine/lan check` 通过。

当前工作副本为继续测试加入房间、公共房间和 IP 直连而保留了诊断
`dmhost` 与 `DM_LDN_TRACE=1`；正式发布前需要重新编译
`DM_LAN_RELEASE=1` 版本并移除该环境变量。

## 迁移到 MKW 分支并重构（2026-12-22）

- 规则：不涉及 Nextendo 的 LAN 联机版（局域网 / 公共房间 / 直接连接）直接在
  `MKW` 分支的 `switch2mac` 工作树里开发、构建和测试，不再创建
  `switch2mac-dev` 工作树或 `dev` 分支。
- 迁移：
  - `work/任天堂明星大乱斗 特别版 联机版.app`、`work/01006A800016E000`
    构建缓存和元数据已合并到 `switch2mac/work/`；
  - LAN 引擎移到 `switch2mac/engines/nxnative-5aac12194ecc-lan/`；
  - 联机源码、构建入口、启动器和文档从 `dev` 合入 `MKW`；
  - 删除 `switch2mac-dev` 目录和本地 `dev` 分支。
- 按马车世界联机版逻辑补齐的 EasyTier 支持：
  - `tools/engine/s2m_launcher.swift` 增加“本机网络”下拉框，枚举 `en*`、
    `utun*` 等 IPv4 接口并保存到 `lan.ip`；局域网模式写入 `lan-room.env`
    的 `ip=` 字段，同时修正昵称写入；
  - `dm_lan_config.h/.c` 增加 `local_ip` 并读取 `ip=`，环境变量
    `DM_LAN_IP` 优先；
  - `dm_lan.c` 在显式选择本机 IP 时允许匹配 `utun*` 和点对点接口，按所选
    地址和前缀掩码绑定并广播；自动模式仍只选择物理网卡；
  - `test_dm_lan.c` 增加 `ip=` / `DM_LAN_IP` / 显式网卡选择的回归测试。
- 重构构建：
  - 命令：
    ```bash
    .venv/bin/python hermit.py build \
      "/Users/amid031799/Downloads/Mac编译/MXDLD" \
      --engine nxnative-lan --lan \
      --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" \
      --icon "/Users/amid031799/Downloads/Mac编译/MXDLD/logo.png" \
      --title-id 01006A800016E000
    ```
  - 引擎 nxnative `5aac12194ecc`，35,012 个 Mac 着色器复用成功，
    21,368 条管线归档复用；成品 App 25.8 GB；
  - `codesign --verify --deep --strict` 通过；
  - 为了继续测试联机日志，工作副本保留不带 `DM_LAN_RELEASE=1` 的诊断
    `dmhost` 和 `DM_LDN_TRACE=1`；正式发布前需按前述方式切回 Release。
