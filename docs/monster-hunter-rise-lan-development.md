# Monster Hunter Rise LAN 开发记录

状态：已完成 `nxnative-lan` Mac 联机版构建（含金手指）并安装到
`/Applications/怪物猎人：崛起 联机版.app`；已完成单 Mac 双实例
局域网与 IP 直链测试，并生成 16.0.2 联机版金手指正式分包。

## 固定信息

| 项目 | 当前值 |
|---|---|
| 游戏 | Monster Hunter Rise / 怪物猎人：崛起 |
| 本机 Title ID | `0100559011740000` |
| 正式登记 Title ID | `0100B04011742000` |
| 游戏版本 | 16.0.2 / update `v2228224` |
| 普通构建 | `nxnative` |
| 联机构建 | `nxnative-lan` |
| 引擎 | nxnative `5aac12194ecc27109f5dc67f0c3b1c899862ffe2` |
| LAN 引擎目录 | `engines/nxnative-5aac12194ecc-lan/` |
| 构建族 | `nxnative-v2228224-lan` |
| 当前 Release ID | `lan-8f88e2fe3daa` |
| App | `work/怪物猎人：崛起 联机版.app` |
| Bundle ID | `org.nxnative.0100559011740000.lan` |
| Eglantine game ID | `72151671294394368` |
| 授权能力 | `direct-lan`、`eglantine-room-v1` |
| Nextendo | 不启用 |

`72151671294394368` 等于 `0x0100559011740000`，与 Eglantine 公共大厅中
MONSTER HUNTER RISE 的 `preferredGameId` 一致。正式登记版本
`0100B04011742000` 对应的 Eglantine ID 为 `72251383255146496`。

## LAN 配置

```text
DM_LAN_GAME_NAME=Monster Hunter Rise
DM_LAN_GAME_SSID=Monster Hunter Rise LAN
DM_LAN_GAME_MATCH_NAMES=monster hunter rise,mhr,怪物猎人：崛起,怪物猎人崛起,崛起
DM_LAN_BUILD_FAMILY=nxnative-v2228224-lan
DM_EGLANTINE_GAME_ID=72151671294394368
```

运行环境写入 `Contents/Resources/dm/env.txt`：

```text
S2M_ENGINE=nxnative-5aac12194ecc
S2M_BUILD=nxnative 联机版
DM_FOCUS_KEEP=1
DM_NETWORK=off
DM_LANG=zh-Hans
DM_LDN=1
S2M_RELEASE_ID=lan-8f88e2fe3daa
```

## 构建

```bash
S2M_RELEASE_ID=lan-8f88e2fe3daa \
S2M_LAN_EGLANTINE_GAME_ID=72151671294394368 \
.venv/bin/python \
  engines/nxnative-5aac12194ecc-lan/scripts/build_ipa_from_nsp.py \
  "/Users/amid031799/Downloads/Mac编译/GWLR" \
  --platform mac-app --gpu none --no-prebake \
  --keys "/Users/amid031799/Downloads/Mac编译/prod.keys" \
  --icon "/Users/amid031799/Downloads/Mac编译/GWLR/logo.png" \
  --env-file work/mhr-lan.env \
  --cheats "/Users/amid031799/Downloads/Mac编译/GWLR/D2FD97779381FB9A.txt" \
  --language zh-Hans --app-name "怪物猎人：崛起 联机版" \
  --bundle-id org.nxnative.0100559011740000.lan \
  -o "work/怪物猎人：崛起 联机版.app" --progress lines
```

联机构建现在支持并默认加入兼容的金手指；本机打包
`D2FD97779381FB9A.txt`，首次启动会复制到
`~/Library/Application Support/nxnative/0100559011740000/cheats/`，可从
游戏内 Cheats（金手指）菜单开关。该 App 使用临时 provisional profile，
实机兼容性仍需实际测试；启动页只显示局域网、公共房间和直接连接，不提供
Nextendo。

## 授权

D1 `game_catalog` 已加入两个怪物猎人 Title ID：

- `0100559011740000`：本机 GWLR 版本
- `0100B04011742000`：项目正式登记版本

迁移文件：
`tools/engine/lan/cloudflare/auth/migrations/0007-monster-hunter-rise-lan.sql`；
已应用到远程 `hermit-lan-auth` D1。

当前设备已提交 `0100559011740000` 的授权申请，申请码 `92EXA6`，状态为
`pending`。在 `https://auth.gamex.de5.net/admin` 批准一次即可；审批按
`device_id + game_id` 隔离，不会自动获批。

## 测试

```bash
python3 tools/engine/lan/test_monster_hunter_lan_config.py
make -C tools/engine/lan check
node --test tools/engine/lan/cloudflare/auth/test/worker.test.mjs
```

单 Mac 测试脚本已加入 `0100559011740000`，但当前工作副本是
`DM_LAN_RELEASE=1` 正式路径，`DM_LAN_INSTANCE` 与 `DM_LDN_TRACE` 已编译
排除；单 Mac 双实例测试需要另建不带 `DM_LAN_RELEASE=1` 的临时 App。

## 验收记录

- App 约 30.3 GB，ad-hoc 签名严格验证通过；
- `dmhost --check-tables` 返回 0；
- Info.plist 身份字段、Build Family、Release ID、Eglantine ID 均正确；
- 启动页设置共 31 项，新增“局域网联机”中文开关，默认语言简体中文、
  默认 60 帧；
- App 内包含 `Contents/Resources/cheats/D2FD97779381FB9A.txt`、
  `AI_USAGE_POLICY.md` 和 `LAN_EULA.md`；金手指与源文件逐字节一致，
  SHA-256
  `2eca077cd3b75997fd5e1dd2be3496b8327e6511321169808b677c744c487c47`；
- 已安装为 `/Applications/怪物猎人：崛起 联机版.app`，安装后签名验证通过；
- 已完成局域网与直接连接测试；正式分包位于
  `Downloads/Mac编译/怪物猎人：崛起 16.0.2 联机版 金手指版 macOS upload`
  （`.z01` 至 `.z07` 加 `.zip`，约 24 GiB）。
