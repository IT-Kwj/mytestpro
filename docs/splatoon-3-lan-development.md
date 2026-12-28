# Splatoon 3 LAN 开发记录

状态：已完成 `nxnative-lan` Mac 联机版实机联机测试，并生成正式包
`work/release/斯普拉遁 3 联机版.app` 及 3 GiB 小体积分卷压缩包。

## 固定信息

| 项目 | 当前值 |
|---|---|
| 游戏 | Splatoon 3 / 斯普拉遁 3 |
| Title ID | `0100C2500FC20000` |
| 游戏版本 | 12.0.1 / update `v2883584`（由 12.0.0 profile 派生） |
| 普通构建 | `nxnative` |
| 联机构建 | `nxnative-lan` |
| 引擎 | nxnative `03ef9bb23b7edd7df32857e5934a6a500ace4be2` |
| LAN 引擎目录 | `engines/nxnative-03ef9bb23b7e-lan/` |
| 构建族 | `nxnative-v2883584-lan` |
| Release ID | `lan-ec2994023ef0` |
| App | `work/斯普拉遁 3 联机版.app` |
| 正式包 | `work/release/斯普拉遁 3 联机版.app` |
| 分卷上传目录 | `~/Downloads/Mac编译/PSZS3/斯普拉遁 3 12.0.1 联机版 macOS upload` |
| Bundle ID | `org.nxnative.0100c2500fc20000.lan` |
| Eglantine game ID | `72271243155472384` |
| 授权能力 | `direct-lan`、`eglantine-room-v1` |
| Nextendo | 不启用 |

`72271243155472384` 等于 `0x0100C2500FC20000`，并与 Eglantine 公共大厅中
`斯普拉顿3` 的 `preferredGameId` 一致。

## 接口覆盖

从 12.0.1 主程序动态符号表检查：

- `nn::ldn` 26 项，全部已有 LAN 实现；
- `nn::nifm` 9 项，全部已有 LAN 实现；
- `nn::socket` 30 项，其中服务调用由 LAN socket 后端覆盖，`InetNtohl`、
  `InetHtonl`、`InetHtons`、`InetNtohs`、`InetPton`、`InetNtop` 六个纯函数
  由 guest SDK 执行；
- `nn::pia` 4 项弱追踪符号，不需要新增 HLE；
- `nn::friends` 的游玩历史键和写入历史在 LAN 模式下放行；好友列表和
  在线好友服务仍保持离线行为；
- `nn::nsd` 只有 2 项，不包含新的局域网房间服务接口。

当前复用 `tools/engine/lan/hle_ldn.c`、`hle_lan_socket.c`、`dm_lan.c`、
`dm_lan_config.c`、`dm_lan_socket.c` 和 `dm_eglantine.c`。

## 游戏身份

`hermit.py` 和 `tools/engine/lan/patch.py` 写入：

```text
DM_LAN_GAME_NAME=Splatoon 3
DM_LAN_GAME_SSID=Splatoon 3 LAN
DM_LAN_GAME_MATCH_NAMES=splatoon 3,splatoon3,斯普拉顿3,斯普拉遁 3,斯普拉遁3
DM_LAN_BUILD_FAMILY=nxnative-v2883584-lan
DM_EGLANTINE_GAME_ID=72271243155472384
```

运行环境写入 `Contents/Resources/dm/env.txt`：

```text
S2M_ENGINE=nxnative-03ef9bb23b7e
S2M_BUILD=nxnative 联机版
DM_FOCUS_KEEP=1
DM_NETWORK=off
DM_LANG=zh-Hans
DM_LDN=1
S2M_RELEASE_ID=lan-ec2994023ef0
```

`Info.plist` 中不包含 `DMNextendoReady`、`DMNextendoClientID` 或
`DMNextendoOrigin`，因此启动页只显示“局域网 / 公共房间 / 直接连接”，
不提供 Nextendo 入口。

## 构建

```bash
.venv/bin/python hermit.py build \
  "/Users/amid031799/Downloads/Mac编译/PSZS3" \
  --engine nxnative-lan --lan \
  --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" \
  --icon "/Users/amid031799/Downloads/Mac编译/PSZS3/logo.png"
```

本次构建复用现有缓存：

- 12.0.1 解包：22,869 个文件、9.4 GB；
- 3 个 DLC；
- 31,231 / 31,231 个 Mac 着色器；
- `applegpu_g15s` 管线归档 4.0 GB；
- 重新编译 LAN `dmhost` 和中文启动页，未重新解包或编译着色器。

## 成品核验

- 成品约 23 GB，`codesign --verify --deep --strict` 通过；
- 应用名与 `CFBundleDisplayName`：
  `斯普拉遁 3 联机版`；
- 版本：`12.0.1`；
- Bundle ID：`org.nxnative.0100c2500fc20000.lan`；
- `DMBuildFamily=nxnative-v2883584-lan`；
- `DMReleaseID=lan-ec2994023ef0`；
- `DMEGlantineGameID=72271243155472384`；
- `DMLanguage=zh-Hans`，启动页 `DM_LANG` 默认 `zh-Hans`；
- 启动页共 29 项设置，所有标签、说明和选项均为中文，仅保留
  `HDR`、`MetalFX`、`Switch 2` 等产品或技术名称；
- 图标来自 `PSZS3/logo.png`，生成 `AppIcon.icns` 为 1024×1024；
- `AI_USAGE_POLICY.md` 与 `LAN_EULA.md` 已放入 App；
- `DM_LAN_INSTANCE`、`DM_LDN_TRACE` 调试开关已从正式 `dmhost` 编译排除；
- App 内未见 `.DS_Store`、日志或临时文件。

## 授权

`game_catalog` 已加入：

```sql
('0100C2500FC20000', 'Splatoon 3', 'lan-v1',
 '["direct-lan","eglantine-room-v1"]', 1, unixepoch())
```

迁移文件：
`tools/engine/lan/cloudflare/auth/migrations/0008-splatoon-3-lan.sql`。
该迁移已应用到远程 `hermit-lan-auth` D1，并确认目录项为启用状态。
不会因此自动授权任何设备；仍需要在当前 Mac 的启动页点击“申请联机授权”，
再在 `https://auth.gamex.de5.net/admin` 按 `device_id + game_id` 单独批准。

## 测试流程

不启动游戏的检查：

```bash
python3 tools/engine/lan/test_splatoon3_lan_config.py
make -C tools/engine/lan check
node --test tools/engine/lan/cloudflare/auth/test/worker.test.mjs
```

实机验证建议：

1. 启动 `work/斯普拉遁 3 联机版.app`，确认启动页显示
   “局域网 / 公共房间 / 直接连接”，没有 Nextendo。
2. 申请并批准当前设备的《斯普拉遁 3》授权。
3. 两台 Mac 连接同一 Wi-Fi/局域网，均使用同一版本、同一构建族的联机版。
4. 按游戏内本地联机入口建房和加入，验证 LDN 建房、扫描、加入和 Pia
   数据通道。
5. 使用 Eglantine 公共房间或 IP 直连验证 Mac 与 PC 互通。
6. 检查 `~/Library/Logs/nxnative/0100C2500FC20000.log` 中的
   `ldn Initialize`、`CreateNetwork` / `Scan`、`dm_lan_create_network`
   和 Pia socket 记录。

当前构建复用普通版保存路径：
`~/Library/Application Support/nxnative/0100C2500FC20000/save/`。
LAN 补丁保留本地用户 UID，不会因为切换到联机版而换存档。

## 房间自定义闪退修复

首次实机测试在进入“房间自定义”时游戏自动退出，日志为：

```text
[dm] [RED] hid: unimplemented command 400
[dm] sf: hid object 0 command 400 (8 data words in): fails
[dm] game called nn::diag abort: Result 0xf601, call site sdk+0x518818
[dm] FATAL game aborted
launcher: the host exited with 134
```

根因不是 LAN/LDN 或授权错误，而是 statically linked HID 客户端调用了
`IHidServer` 的 400 号命令 `IsUsbFullKeyControllerEnabled`，宿主
`dm/host/hle_hid_sv.c` 没有实现该命令，返回 `0xf601` 后 SDK 触发
`nn::diag abort`。

修复：

- `tools/engine/patch.py` 新增幂等的 `hid_service()`；
- 在 `hle_hid_sv.c` 增加 `HID_CMD_IS_USB_FULL_KEY_CONTROLLER_ENABLED = 400`；
- 该命令按无输入、返回一个输出 bool 的协议返回 `false`（本机不启用以
  USB Full Key Controller 方式接管）；
- `tools/engine/lan/test_splatoon3_lan_config.py` 增加补丁变换及幂等性
  断言。

修复后重新执行同一 LAN 构建命令，增量重建 `dmhost`、重新打包并
ad-hoc 签名 `work/斯普拉遁 3 联机版.app`；没有重编着色器或管线。
`codesign --verify --deep --strict` 通过。未自动启动游戏，等待用户再次
进入房间自定义界面确认。

## 已知限制

- 当前 nxnative profile 正式适配的是 12.0.0，本项目使用其派生的
  12.0.1 profile；规则地址修复可能不会全部应用，需要实机验证。
- `PSZS3` 中没有发现可作为当前构建输入的兼容金手指文件，本次未打包金手指。
- 在线服务仍然关闭；局域网、公共房间、直接连接不依赖 Nintendo 在线服务。

## 正式包与分卷压缩

- 用户已完成《斯普拉遁 3 联机版》实机联机测试并确认可正常联机。
- 从已验证的工作副本生成正式包：
  `work/release/斯普拉遁 3 联机版.app`。
- 正式 `dmhost` 在 LAN 引擎目录中以
  `-O2 -g0 -DNDEBUG -DDM_LAN_RELEASE=1` 重新编译并通过
  `--check-tables`；`DM_LAN_INSTANCE`、`DM_LDN_TRACE` 编译排除；
  `dmhost` 与 `nxnative` 均执行 `strip -x -S` 后重新 ad-hoc 签名。
- 正式包信息：
  - Release ID：`lan-ec2994023ef0`
  - Build family：`nxnative-v2883584-lan`
  - Bundle ID：`org.nxnative.0100c2500fc20000.lan`
  - App：`斯普拉遁 3 联机版.app`，版本 `12.0.1`
  - 默认语言：`zh-Hans`
  - `dmhost` SHA-256：`ea5f84340ac30d5a0e1dbbcf7764344baec52d8aa6d65f2c05e19e4d93a3c82b`
  - `nxnative` SHA-256：`0fef04eff305f5f19cb5779d574e4ab8b8538edd613285a1772c3e8b5ad4b32b`
  - codesign CDHash：`a7267afdb481abb9d0e0881ad9b0e52369ba19c5`
  - 无 `.DS_Store`、日志、`lan-last-error.txt`、dSYM、Nextendo 配置或项目路径字符串。
- 在线授权检查：`dmhost --lan-auth-start https://auth.gamex.de5.net
  0100C2500FC20000 nxnative-v2883584-lan` 返回 `active: true`，
  `release_id: lan-ec2994023ef0`，能力为 `direct-lan` 与
  `eglantine-room-v1`。
- 分卷压缩：
  - 使用当前小体积无损 3 GiB 分卷规则，未加 `-n .img`：
    `zip -q -y -fz -s 3g -r`；
  - 基名：`斯普拉遁 3 12.0.1 联机版 macOS`；
  - 输出：`.z01` 至 `.z05` 加最终 `.zip`，共 6 个分卷，
    物理总量 `16,883,979,641` 字节（约 15.72 GiB）；
  - `7zz t`：`Everything is Ok`，`Volumes = 6`，39 个目录、119 个文件，
    解压后 `24,737,634,251` 字节；
  - `bsdtar -xOf -` 流式解压检查通过；
  - 实际解压到临时目录后 `codesign --verify --deep --strict` 通过，
    `dmhost` / `nxnative` 哈希与正式包一致，临时目录已清理；
  - 上传目录包含严格按固定模板生成的 `解压说明.txt`、指定群图片和
    `斯普拉遁 3 12.0.1 联机版 macOS.sha256`；`shasum -a 256 -c`
    的 8 项检查全部 `OK`。
