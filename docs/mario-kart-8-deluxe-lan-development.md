# Mario Kart 8 Deluxe LAN 开发记录

状态：已生成 Mac 联机版工作副本 `work/马里奥赛车8 联机版.app`，约 14.3 GB，
签名与静态检查通过；尚未安装或启动，等待设备授权和实机联机验证。

## 固定信息

| 项目 | 当前值 |
|---|---|
| 游戏 | Mario Kart 8 Deluxe / 马里奥赛车 8 豪华版 |
| Title ID | `0100152000022000` |
| 游戏版本 | 4.0.1 / update `v1507328` |
| DLC | `0100152000023001` 2.12.0 |
| 普通构建 | `nxnative` |
| 联机构建 | `nxnative-lan` |
| 引擎 | nxnative `6623313eb32427dfa79a636a158aca5632f87f87` |
| LAN 引擎目录 | `engines/nxnative-6623313eb324-lan/` |
| 构建族 | `nxnative-v1507328-lan` |
| Release ID | `lan-51570d11f6b3` |
| App | `work/马里奥赛车8 联机版.app` |
| Bundle ID | `org.nxnative.0100152000022000.lan` |
| Eglantine game ID | `72080821221203968` |
| 授权能力 | `direct-lan`、`eglantine-room-v1` |
| Nextendo | 不启用 |

`72080821221203968` 等于 `0x0100152000022000`。

## 游戏身份

`hermit.py` 和 `tools/engine/lan/patch.py` 写入：

```text
DM_LAN_GAME_NAME=Mario Kart 8 Deluxe
DM_LAN_GAME_SSID=Mario Kart 8 Deluxe LAN
DM_LAN_GAME_MATCH_NAMES=mario kart 8 deluxe,mario kart 8,mk8dx,mk8,马里奥赛车8,马里奥赛车8 豪华版,马车8
DM_LAN_BUILD_FAMILY=nxnative-v1507328-lan
DM_EGLANTINE_GAME_ID=72080821221203968
```

## 构建

输入目录只放一个基础组合，避免 `MLASC8` 中同时存在的 3.0.5 整合 XCI 和旧更新
被自动选中：

```text
[APP][0100152000022000][1.0.0][US][1.0.0].nsp
[UPD][0100152000022800][4.0.1][US][22.5.0].nsp
[DLC][0100152000023001][US][2.12.0].nsp
```

构建命令：

```bash
.venv/bin/python ./hermit.py build "<the folder with those three files>" \
  --engine nxnative-lan --lan \
  --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" \
  --icon "/Users/amid031799/Downloads/Mac编译/MLASC8/logo.png"
```

默认语言为简体中文；启动页没有 Nextendo，只保留局域网、公共房间和直接连接。
游戏内进入原生 LAN Play：主菜单按住 `L + R`，再按下左摇杆。

## 授权

迁移文件：
`tools/engine/lan/cloudflare/auth/migrations/0009-mario-kart-8-deluxe-lan.sql`。
`game_catalog` 使用独立游戏目录项，默认能力为
`direct-lan` 与 `eglantine-room-v1`，不包含 Nextendo。启用目录不会自动授权任何
设备，仍需按 `device_id + game_id` 单独批准。

该迁移已应用到远程 `hermit-lan-auth` D1，并确认目录项为启用状态。

## 成品核验

- 输入：本体 1.0.0 + 更新 4.0.1（`v1507328`）+ DLC 2.12.0
- 解包与改写复用缓存：6,602 个文件、11.3 GB；1 个 DLC；3 个模块
- 着色器：29,651 / 29,651 全部复用；Mac 管线归档 810.2 MB
- App：约 14.3 GB，`codesign --verify --deep --strict` 通过
- App 名和显示名：`马里奥赛车8 联机版`
- Bundle ID：`org.nxnative.0100152000022000.lan`
- 构建族：`nxnative-v1507328-lan`
- Release ID：`lan-51570d11f6b3`
- Eglantine game ID：`72080821221203968`
- 默认语言：`zh-Hans`；启动页 29 项设置均已中文化
- 图标来自 `MLASC8/logo.png`，生成 1024×1024 `AppIcon.icns`
- `Info.plist` 中没有 Nextendo 字段；启动页无 Nextendo 入口
- 正式 `dmhost` 未包含 `DM_LAN_INSTANCE`、`DM_LDN_TRACE` 调试开关
- `AI_USAGE_POLICY.md`、`LAN_EULA.md` 已随 App 打包

## 本地检查

```bash
python3 tools/engine/lan/test_mk8_lan_config.py
make -C tools/engine/lan check
node --check tools/engine/lan/cloudflare/auth/src/index.js
node --test tools/engine/lan/cloudflare/auth/test/worker.test.mjs
```

## 待验证

- 两台 Mac 在同一网段的原生 LAN Play 建房、扫描和加入。
- 与 PC 版 Eglantine 或直连房间互通。
