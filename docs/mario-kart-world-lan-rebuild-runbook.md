# 马车世界 LAN 构建与恢复 Runbook

状态：Mario Kart World 1.8.0 LAN 联机版已可构建、测试和分发；
1.9.0 高性能联机版已生成正式测试包。
最后更新：2026-12-14。

2026-12-14 起另有 1.9.0 高性能联机开发构建：

```bash
./hermit.py build "/path/to/Mario Kart World (v1.9.0).nup" \
  --engine no-lag-kart-190 --lan
```

它使用 `engines/nxnative-033cbe594bf8-lan190`、1.9 profile
`tools/engine/lan/profiles/mkw190/` 和
`games/mario-kart-world/shader_list-no-lag-kart-190.tsv`。启动页只保留
局域网、公共房间和直接连接；Nextendo 不提供入口、账号准备或 TLS 桥。

2026-12-14 已按上述方案完成本地正式构建：

| 项目 | 当前值 |
|---|---|
| 构建 ID | `no-lag-kart-190` |
| Release ID | `lan-40608907c6e1` |
| Profile | `tools/engine/lan/profiles/mkw190/` |
| 预热列表 | 12,523 行：12,265 R、241 C、17 M |
| Shader | 11,601 / 11,601，chain `d167000758c5` |
| Pipeline archive | `applegpu_g15s`，约 501.4 MB |
| 正式 App | `work/release/马车世界 1.9.0 联机版.app` |

启动页的“显示模式”不在 `env.txt` 中固定：默认值由 profile 的
`fullscreen on` 提供为“全屏”，玩家可以切换为“窗口”。

这份文档用于在以下情况发生后恢复联机版：

- 合并 `main`、上游仓库或新的引擎 commit；
- 当前 Git 工作区被覆盖、重置或重新 clone；
- 重新生成 `engines/`、`work/` 或正式 App；
- 重新部署 Cloudflare Worker、D1 或 Access；
- 更换 Keychain 标识并重新审批设备；
- 需要从零排查局域网、Eglantine、P2P 或授权问题。

## 0. 快速信息

| 项目 | 当前值 |
|---|---|
| 游戏 | Mario Kart World |
| Title ID | `0400C3F00006E000` |
| 游戏版本 | 1.8.0，update `v917504` |
| 构建 ID | `no-lag-kart` |
| 引擎 | `nxnative`，commit `033cbe594bf8e0553320bc1dc343869921b541d2` |
| LAN 构建目录 | `engines/nxnative-033cbe594bf8-lan/` |
| Release ID 算法 | `lan-` + 引擎 commit、build ID、Title ID、`lan-v1` 的 SHA-256 前 12 位 |
| 当前 Release ID | `lan-e33d7bd43473` |
| 当前 Keychain tag | `org.nxnative.lan-device.v2` |
| 授权服务 | `https://auth.gamex.de5.net` |
| 管理页 | `https://auth.gamex.de5.net/admin` |
| D1 database | `hermit-lan-auth` |
| D1 ID | `29faed8f-729f-4792-8b76-569f80141529` |
| 当前正式包 | `work/release/Mario Kart World LAN 1.8.0.app` |

硬性规则：

- `dev` 只保留在本地，永远不推送，也不设置 upstream。
- 不提交或上传游戏内容、存档、密钥、Shader dump、App、日志或 Cloudflare Token。
- 不启用付费 Cloudflare、Developer ID 或 Apple 公证。
- 正式包使用免费 ad-hoc 签名；其他 Mac 可能需要右键打开。
- 不在未确认的情况下启动游戏。

## 1. 文档索引

- [总体授权方案](mario-kart-world-lan-authorization.md)：权限模型、D1、免费防护、容量。
- [LAN/Eglantine 技术说明](../tools/engine/lan/README.md)：四种联机模式、虚拟网络、测试。
- [Cloudflare Worker 部署说明](../tools/engine/lan/cloudflare/auth/README.md)：API、D1、Access、审计。
- [自定义修改记录](custom-changes.md)：按日期的修改、构建和故障修复历史。
- [AI 使用策略](../AI_USAGE_POLICY.md) 与 [联机条款](../LAN_EULA.md)：随 App 打包。

## 2. 源码与文件地图

| 路径 | 用途 |
|---|---|
| `games/mario-kart-world/game.json` | 固定 1.8.0 构建、引擎仓库和 commit |
| `hermit.py` | 构建入口、Release ID、LAN 构建开关 |
| `tools/engine/patch.py` | 把 Overlay、设置面板、分享和 LAN 补丁应用到引擎 |
| `tools/engine/s2m_launcher.swift` | Mac 启动页、联机模式、授权状态和申请码 |
| `tools/engine/s2m_ui.m` | 游戏内 Overlay 和中文设置 |
| `tools/engine/s2m_share.m` | Shader 贡献文件；正式包使用中性标题 |
| `tools/engine/lan/patch.py` | LAN host、LDN、Eglantine、授权和构建补丁 |
| `tools/engine/lan/dm_lan.c` | LDN 节点、网络状态和 Eglantine transport |
| `tools/engine/lan/dm_nextendo.c` | Nextendo 主机侧授权门禁和会话参数 |
| `tools/engine/lan/dm_nextendo_auth.m` | Nextendo OAuth、Keychain、游戏令牌和网络证书 |
| `tools/engine/lan/dm_eglantine.c` | ENet 房间协议、LDN/Proxy 包和状态机 |
| `tools/engine/lan/dm_lan_socket.c` | Pia socket、虚拟 IP、UDP/TCP/ICMP、Eglantine 下所有非回环 UDP 镜像 |
| `tools/engine/lan/hle_ldn.c` | `nn::ldn` HLE |
| `tools/engine/lan/hle_lan_socket.c` | `nn::socket` HLE |
| `tools/engine/lan/dm_lan_auth.m` | Keychain 设备身份、Worker 请求、JWT 验证、心跳 |
| `tools/engine/lan/cloudflare/auth/src/index.js` | Cloudflare Worker 和静态管理页 |
| `tools/engine/lan/cloudflare/auth/schema.sql` | 新 D1 的完整 schema |
| `tools/engine/lan/cloudflare/auth/migrations/` | 已部署 D1 的增量迁移 |
| `tools/engine/lan/cloudflare/auth/test/worker.test.mjs` | Worker 回归测试 |

## 3. 更新上游前的备份

当前 LAN 实现大部分位于未跟踪目录 `tools/engine/lan/`。普通 `git diff` 不会包含它。

先记录 Git 状态：

```bash
cd /Users/amid031799/Documents/GitHub/switch2mac
git status --short --branch
git rev-parse HEAD
git branch --show-current
```

创建一个只含源码和文档、不含游戏内容/密钥/日志的备份：

```bash
BACKUP="$HOME/Desktop/mkw-lan-source-$(date +%Y%m%d-%H%M%S).tar.gz"
tar -czf "$BACKUP" \
  .gitignore \
  AGENTS.md \
  NOTICE.md \
  README.md \
  tools/engine/lan \
  tools/engine/patch.py \
  tools/engine/s2m_launcher.swift \
  tools/engine/s2m_ui.m \
  tools/engine/s2m_share.m \
  tools/shader_list.py \
  hermit.py \
  docs/mario-kart-world-lan-authorization.md \
  docs/mario-kart-world-lan-rebuild-runbook.md \
  docs/custom-changes.md \
  AI_USAGE_POLICY.md \
  LAN_EULA.md
tar -tzf "$BACKUP" >/dev/null
```

还必须保留以下已跟踪文件的本地修改：

- `.gitignore`
- `AGENTS.md`
- `NOTICE.md`
- `docs/custom-changes.md`
- `hermit.py`
- `tools/engine/patch.py`
- `tools/engine/s2m_launcher.swift`
- `tools/engine/s2m_ui.m`

不要备份或提交：

- `work/` 中的 App、日志和构建产物；
- `engines/` 中的引擎 checkout；
- 游戏 dump、keys、firmware；
- Cloudflare API Token、Worker secret 或私钥。

## 4. 合并上游后的恢复流程

### 4.1 合并前

```bash
git switch dev
git merge main
```

如果项目改为从其他远端更新，按实际分支名替换 `main`。不要在 `dev` 上执行推送。

### 4.2 合并后检查

```bash
git status --short --branch
rg --files tools/engine/lan | head
test -f tools/engine/lan/patch.py
test -f tools/engine/lan/cloudflare/auth/src/index.js
```

如果冲突或覆盖导致文件丢失，从第 3 步的备份恢复；只恢复 LAN 相关路径，不要覆盖
上游其他改动。

### 4.3 引擎 commit 更新

检查：

```bash
rg -n '"id": "no-lag-kart"|"commit"' games/mario-kart-world/game.json
```

新 commit 会生成新的构建目录和新的 Release ID。旧 Release 可在管理页封锁。

如果同一 commit 的引擎目录被补丁改坏，可先把目录改名作为备份：

```bash
mv engines/nxnative-033cbe594bf8-lan \
   engines/nxnative-033cbe594bf8-lan.old
```

下一次 `build --lan` 会重新拉取固定 commit。成功构建后再用 Finder 移走 `.old`。

## 5. 完整构建

### 5.1 前置条件

- Apple Silicon Mac；
- 支持当前引擎的 macOS/Xcode Command Line Tools；
- Python 3.12 或更新版本；
- `.NET`；
- 用户自己的合法 dump 和 1.8.0 update；
- 足够磁盘空间。完整 App 约 24 GB，构建缓存另计。

初始化环境：

```bash
./hermit.py setup
```

识别 dump 和可用构建：

```bash
./hermit.py identify "/path/to/Mario Kart World dump"
./hermit.py builds "Mario Kart World"
```

### 5.2 正式 LAN 构建

```bash
./hermit.py build "/path/to/Mario Kart World dump" \
  --engine no-lag-kart \
  --lan
```

不要用 `--quick` 制作正式包。`--quick` 只适合快速验证代码改动。

`build --lan` 自动完成：

1. 读取 `games/mario-kart-world/game.json` 的固定引擎 commit；
2. 计算确定性的 Release ID；
3. 运行 `tools/engine/patch.py`；
4. 运行 `hermit.launcher_window()`；
5. 以 `S2M_LAN=1` 调用 `tools/engine/lan/patch.py`；
6. 把 `DM_LDN=1` 和 `S2M_RELEASE_ID` 写入 `env.txt`；
7. 编译 host，运行 `pack_app.py` 并生成 App。

预期产物：

```text
work/Mario Kart World LAN.app
```

正式发布时再复制并命名为 `Mario Kart World LAN 1.8.0.app`。

### 5.3 当前 Release ID

算法位于 `hermit.py::engine_build()`：

```text
sha256("<engine commit>:<build id>:<title id>:lan-v1")[:12]
```

当前结果：

```text
lan-e33d7bd43473
```

如果引擎 commit、构建 ID 或 Title ID 改变，Release ID 会变化。新 Release 第一次注册后
为 `active`，确认构建没有问题后可在管理页封锁旧 Release。

## 6. 构建后检查

```bash
APP="work/Mario Kart World LAN.app"

/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' \
  "$APP/Contents/Info.plist"
/usr/libexec/PlistBuddy -c 'Print :LSMinimumSystemVersion' \
  "$APP/Contents/Info.plist"
/usr/libexec/PlistBuddy -c 'Print :DMReleaseID' \
  "$APP/Contents/Info.plist"

sed -n '1,30p' "$APP/Contents/Resources/dm/env.txt"
test -f "$APP/Contents/Resources/romfs.img"
test -f "$APP/Contents/Resources/LAN_EULA.md"
test -f "$APP/Contents/Resources/AI_USAGE_POLICY.md"
```

预期看到：

```text
CFBundleShortVersionString = 1.8.0
DMReleaseID = 当前 Release ID
DM_LDN=1
S2M_RELEASE_ID=当前 Release ID
```

## 7. 正式包硬化

`build --lan` 会通过 `tools/engine/lan/patch.py` 给正式 host 增加：

```text
-g0 -DNDEBUG -DDM_LAN_RELEASE=1
```

这会移除：

- `DM_LAN_INSTANCE` 单机双实例测试路径；
- `DM_LDN_TRACE` 环境变量路径；
- 详细 socket/LDN trace；
- 测试实例相关描述和符号。

打包后仍必须剥离两个 Mach-O：

```bash
strip -x -S "$APP/Contents/MacOS/nxnative"
strip -x -S "$APP/Contents/MacOS/dmhost"
codesign --force --deep --sign - "$APP"
codesign --verify --deep --strict --verbose=2 "$APP"
```

检查调试/项目标识：

```bash
for b in "$APP/Contents/MacOS/nxnative" "$APP/Contents/MacOS/dmhost"; do
  strings -a "$b" | rg -i \
    'hermit|switch2mac|github.com/azmasm|DM_LAN_INSTANCE|DM_LDN_TRACE|/Users/'
done
```

正常结果应没有输出。Keychain 中性标识允许出现：

```text
org.nxnative.lan-device.v2
```

检查包内无个人文件：

```bash
find "$APP" -type f \( \
  -name '*.log' -o -name 'lan-last-error.txt' -o \
  -name '.DS_Store' -o -name '._*' -o -name '*.dSYM' \
  -o -name '*.profraw' -o -name '*.profdata' \)
```

### 7.1 只更新 host 或启动器

当引擎 commit、游戏版本和 Shader 库没有变化，只改了以下内容时，可以增量重编：

- `dm_lan*.c`
- `dm_eglantine.c`
- `hle_ldn.c`
- `hle_lan_socket.c`
- `dm_lan_auth.m`
- `s2m_launcher.swift`
- 启动页文字或授权 UI

如果引擎 commit、Shaders、游戏 update 或 `game.json` 发生变化，回到第 5 节做完整构建。

定义当前目录：

```bash
ROOT=/Users/amid031799/Documents/GitHub/switch2mac
ENGINE="$ROOT/engines/nxnative-033cbe594bf8-lan"
APP="$ROOT/work/release/Mario Kart World LAN 1.8.0.app"
TITLE=0400C3F00006E000
```

重放通用补丁、启动器和 LAN 补丁：

```bash
cd "$ROOT"
python3 tools/engine/patch.py "$ENGINE"
python3 -c "import hermit; hermit.launcher_window('$ENGINE')"
python3 tools/engine/lan/patch.py "$ENGINE"
```

重编 `dmhost`：

```bash
make -C "$ENGINE/dm/host" GAME="$TITLE" dmhost
```

重编启动器：

```bash
cd "$ENGINE/dm/mac"
python3 - <<'PY'
from pathlib import Path
import subprocess
import pack_app

root = Path('/Users/amid031799/Documents/GitHub/switch2mac')
engine = root / 'engines/nxnative-033cbe594bf8-lan'
host = engine / 'dm/host/dmhost'
out = root / 'work/nxnative-release-clean'
clang = Path(subprocess.check_output(['xcrun', '--find', 'clang'], text=True).strip()).resolve()
swiftc = Path(subprocess.check_output(['xcrun', '--find', 'swiftc'], text=True).strip())
sdk = Path(subprocess.check_output(['xcrun', '--sdk', 'macosx', '--show-sdk-path'], text=True).strip()).resolve()
pack_app.build_launcher(out, pack_app.min_os(host), clang, swiftc, sdk)
print(out)
PY
```

替换发布 App 内二进制，剥离并重签：

```bash
ditto "$ENGINE/dm/host/dmhost" "$APP/Contents/MacOS/dmhost"
ditto "$ROOT/work/nxnative-release-clean" "$APP/Contents/MacOS/nxnative"
strip -x -S "$APP/Contents/MacOS/dmhost"
strip -x -S "$APP/Contents/MacOS/nxnative"
codesign --force --deep --sign - "$APP"
codesign --verify --deep --strict --verbose=2 "$APP"
unlink "$ROOT/work/nxnative-release-clean"
```

增量替换后仍必须重跑第 6、7 节的版本、字符串和包内文件检查。

## 8. 生成正式发布目录

不要把测试 App 和正式 App 混用。使用同卷 APFS clone 可避免物理复制 24 GB：

```bash
mkdir -p work/release
DIST="work/release/Mario Kart World LAN 1.8.0.app"
cp -cR "$APP" "$DIST"
```

发布目录应只有：

```text
Mario Kart World LAN 1.8.0.app
首次使用说明.txt
```

发布前重新校验：

```bash
codesign --verify --deep --strict --verbose=2 \
  "work/release/Mario Kart World LAN 1.8.0.app"
```

## 9. Cloudflare 代码与迁移

工作目录：

```bash
cd tools/engine/lan/cloudflare/auth
```

### 9.1 本地测试

从仓库根目录运行：

```bash
cd /Users/amid031799/Documents/GitHub/switch2mac
node --check tools/engine/lan/cloudflare/auth/src/index.js
node --test tools/engine/lan/cloudflare/auth/test/worker.test.mjs
```

Wrangler 干跑：

```bash
cd tools/engine/lan/cloudflare/auth
npx wrangler deploy --dry-run --outdir /tmp/hermit-lan-auth-dryrun
```

### 9.2 D1

- 全新数据库：执行 `schema.sql`。
- 已部署数据库：只执行尚未应用的 `migrations/*.sql`，不要重复执行 `ALTER TABLE`。

当前已有迁移：

```text
migrations/0002-security-hardening.sql
migrations/0003-audit-viewer.sql
```

只改 Worker 代码、不改 schema 时，不需要重新导入 schema。

### 9.3 部署

```bash
npx wrangler d1 execute hermit-lan-auth --remote \
  --file=/path/to/new-migration.sql   # 仅当有新迁移；替换为实际文件名

npx wrangler deploy
```

部署后确认：

- `auth.gamex.de5.net` custom domain 正常；
- `/v1/*` 玩家 API 不经过 Access；
- `/admin*` 由 Cloudflare Access 保护；
- Cron 为每天 `03:00 UTC`；
- 没有新增付费功能或付款方式。

Worker secret `SIGNING_PRIVATE_JWK` 只存在 Cloudflare，不写入仓库或文档。

## 10. 授权设备重置与重新审批

只有确实需要让所有设备重新申请时才执行。

先查询：

```bash
cd tools/engine/lan/cloudflare/auth
npx wrangler d1 execute hermit-lan-auth --remote --command \
  "SELECT COUNT(*) AS devices FROM devices;
   SELECT COUNT(*) AS grants FROM game_grants;
   SELECT COUNT(*) AS requests FROM activation_requests;
   SELECT COUNT(*) AS sessions FROM sessions;"
```

按外键顺序清理：

```bash
npx wrangler d1 execute hermit-lan-auth --remote --command \
  "DELETE FROM sessions;
   DELETE FROM activation_requests;
   DELETE FROM game_grants;
   DELETE FROM request_nonces;
   DELETE FROM audit_log;
   DELETE FROM devices;"
```

保留：

- `game_catalog`
- `releases`

更换 Keychain 标识时：

1. 修改 `tools/engine/lan/dm_lan_auth.m` 的 `kDeviceTag`；
2. 清空设备授权数据；
3. 重新打开 App；
4. 新设备生成新申请码；
5. 在管理页重新批准。

当前中性 tag：

```text
org.nxnative.lan-device.v2
```

不要复用旧设备 Grant；设备公钥已经变化。

## 11. 测试矩阵

### 11.1 本地自动测试

```bash
make -C tools/engine/lan check

xcrun swiftc -swift-version 5 -parse-as-library -typecheck \
  tools/engine/s2m_launcher.swift \
  engines/nxnative-033cbe594bf8-lan/dm/ios/Sources/LauncherSettings.swift \
  engines/nxnative-033cbe594bf8-lan/dm/ios/Sources/LauncherRow.swift
```

### 11.2 联机场景

- 同一物理局域网：两台 Mac 选择“局域网”。
- 单 Mac 双实例：`./tools/engine/lan/run_single_mac.py`。
- Eglantine 公共房间：选择房间并通过天线按钮探测。
- Eglantine 直接连接：IP/端口/密码。
- Nextendo：登录 Nextendo，需要当前游戏单独的 `nextendo-v1` 能力。
- Mac 与 PC Eglantine 客户端：聊天室可见后，游戏内还要能看见对方小组。

### 11.3 正式包在线检查

```bash
"work/release/Mario Kart World LAN 1.8.0.app/Contents/MacOS/dmhost" \
  --lan-auth-refresh https://auth.gamex.de5.net \
  0400C3F00006E000 no-lag-kart-1.8.0-lan IT_K
```

成功条件：

- HTTP 200；
- 已批准设备返回 `active: 1`；
- 新设备返回 `pending` 和申请码；
- Session JWT 的 `release_id` 与当前 Release 一致。

## 12. 已知问题与排障

### 12.1 “发生连接错误”

检查：

```bash
rg -n "Eglantine UDP mirror failed|room information|error|session" \
  "$HOME/Library/Logs/nxnative/0400C3F00006E000.log"
```

重点：

- Eglantine 下所有非回环 UDP 必须保持真实 socket，但虚拟网段流量要镜像进房间；
- 完整 socket 虚拟化会让 Pia 初始化报连接错误；
- `ID_ROOM_INFORMATION` 在已加入后不能把状态降回 `WAITING`；
- 房间回包按 Lichii 的协议、端口和广播规则匹配，不再依赖固定端口白名单。

### 12.2 聊天室能看到，游戏看不到小组

- 确认 `35000` 和 `49152` 都走 hybrid mirror；
- 确认虚拟广播地址为 `192.168.x.255` 或 `255.255.255.255`；
- 确认 Eglantine 状态仍为 `JOINED`；
- 确认 PC 与 Mac 在同一个 Eglantine room；
- 对比 Mac 和 PC 的游戏版本与 LAN 构建。

### 12.3 授权失败

- `unknown device`：设备尚未注册；
- `device blocked`：设备被封锁；
- `release blocked`：Release ID 被封锁；
- `release not registered`：先启动一次新 App 注册 Release；
- `signed request nonce already used`：重试启动；
- `capability not granted`：当前游戏未批准对应联机能力；
- Session 过期：重新启动联机。

### 12.4 D1 免费额度

- 心跳不写 nonce；
- `last_seen_at` 最多每小时更新；
- 失败请求异常审计最多每 10 分钟一条；
- Cron 分批删除旧数据；
- 不要为每次心跳增加无条件 `UPDATE`。

## 13. 修改协议时的同步点

以下字段和顺序必须同时修改 Worker 与客户端：

- `device.register.v1` canonical；
- `game.request.v1` canonical；
- `game.status.v1` canonical；
- `session.start.v1` canonical；
- `session.heartbeat.v1` canonical；
- Session JWT 字段；
- Release ID；
- capability 名称；
- nonce、timestamp、PoW 格式。

关键文件：

- `tools/engine/lan/cloudflare/auth/src/index.js`
- `tools/engine/lan/cloudflare/auth/test/worker.test.mjs`
- `tools/engine/lan/dm_lan_auth.m`

字段不一致通常表现为：

```text
invalid device signature
invalid signed request envelope
授权服务返回的 Session 签名无效
```

## 14. 当前生产状态

截至 2026-12-02：

- 授权控制面已部署到 `auth.gamex.de5.net`；
- 管理页由 Cloudflare Access 保护；
- 当前 Release：`lan-e33d7bd43473`，状态 `active`；
- 旧测试设备、Grant、申请、Session、nonce 和审计数据已清理；
- Keychain tag 已更换为 `org.nxnative.lan-device.v2`；
- 正式包使用免费 ad-hoc 签名，不使用 Developer ID/公证；
- 正式包路径：`work/release/Mario Kart World LAN 1.8.0.app`；
- `dmhost` 和启动器已剥离调试符号；
- 二进制不包含 `Hermit`、`switch2mac`、旧 GitHub 链接或测试实例开关。

2026-12-14 新增：

- `no-lag-kart-190` 1.9.0 联机包已构建，Release ID
  `lan-40608907c6e1`；
- App 已安装到 `/Applications/马车世界 1.9.0 联机版.app`，CDHash
  `4f2620150b9ad7fa7a48934c2a603fb54494d7e7`；
- 已删除 `work/0400C3F00006E000`、工作 App 和 `work/release` 副本；
  保留 `/Applications` App、分包上传目录、原始 NUP、存档和 LAN190 引擎；
- 启动页只提供局域网、公共房间和直接连接；Info.plist 无
  `DMNextendoReady`，构建环境未启用 `S2M_LAN_NEXTENDO`；
- 正式包已剥离两个 Mach-O，并通过严格 ad-hoc 签名校验；
- 用户测试联机与启动流程正常，当前设备的新版 Grant 为 `active`。

Worker 的具体版本会随部署变化。需要时运行：

```bash
cd tools/engine/lan/cloudflare/auth
npx wrangler deployments list
```

## 15. 每次发布后的文档更新

至少更新：

1. 本文第 0 节“快速信息”；
2. 本文第 14 节“当前生产状态”；
3. `docs/custom-changes.md` 当天记录；
4. 如果有协议或 UI 变化，更新
   `docs/mario-kart-world-lan-authorization.md`；
5. 如果改变联机 transport，更新 `tools/engine/lan/README.md`；
6. 如果改变 Worker、D1、Access 或 Cron，更新
   `tools/engine/lan/cloudflare/auth/README.md`。

## 16. 1.9.0 联机版本地修改清单（同步上游时保留）

- `games/mario-kart-world/game.json`
  - `no-lag-kart-190` 使用 12,523 行预热列表
  - App 名 `马车世界 1.9.0 联机版`、默认 `zh-Hans`
  - Bundle ID `org.nxnative.0400c3f00006e000.nolag190`
  - 不再固定 `DM_FULLSCREEN=1`，启动页可切换窗口/全屏，默认仍为全屏
- `tools/engine/lan/dm_lan_auth.m`
  - 授权 HTTP 请求超时 45 秒、等待上限 50 秒
  - 对超时、TLS 握手失败、连接中断等临时网络错误最多重试 2 次
- `tools/engine/s2m_launcher.swift`
  - 点击开始游戏不再重复查询一次状态，直接使用 `--lan-auth-start`
- `tools/engine/lan/cloudflare/auth/src/index.js`
  - 管理页新增“删除授权”
  - `POST /admin/api/grants/:id/delete` 删除 Session、申请和 Grant
  - 保留设备、Release、其他游戏，并写入 `grant.deleted` 安全审计
- `tools/engine/lan/cloudflare/auth/test/worker.test.mjs`
  - 覆盖删除授权后释放同一设备/游戏槽位
  - 显式测试未启用游戏目录项后再启用
- `hermit.py`
  - `engine_dir()` 支持 `.git` 为文件的 Git worktree，并校验固定 HEAD
  - 启动器模板已有 prewarm 钩子时不再重复追加
  - nxnative 构建会把 `game.json` 的构建级 `bundle_id` 传给
    `build_ipa_from_nsp.py --bundle-id`
- `tools/engine/lan/patch.py`
  - 先把 `Contents/Resources` 目录建好，再复制 LAN 政策文件

不要记录：

- Cloudflare API Token；
- Worker secret；
- 游戏 dump 路径；
- 设备私钥；
- 完整 Session JWT；
- 玩家个人路径或日志。
