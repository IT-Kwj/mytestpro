# Nextendo 联机接入

状态：账号、授权、socket/DNS、TLS、NPLN gRPC 和 Pia 对局已打通。
开发构建已能创建或加入小组、与线上玩家完成比赛。比赛结束后退出小组
仍出现 gRPC 销毁竞态，本轮已按 Lichii 的 socket 生命周期语义加固，
需要在开发包中重复验证。
nxnative `dmhost` 已在固定 LAN 引擎 commit 上完整编译通过。
最后更新：2026-12-05。

## 1. 目标

在 Mario Kart World LAN 构建中加入独立的 `Nextendo` 联机方式：

- 放在启动页“联机房间”的第四个标签，与局域网、公共房间、直接连接同级。
- 使用当前游戏自己的 `nextendo-v1` 能力，不继承 `direct-lan` 或
  `eglantine-room-v1`。
- 未获授权时标签不可选，开始游戏按钮不可用。
- Nextendo 登录和令牌不经过 Hermit 的 Cloudflare 授权服务。
- Nextendo 不替代局域网；三种本机联机方式继续保留。

## 2. 已实现

启动页：

- `Nextendo` 标签。
- 浏览器 OAuth 2.0 PKCE 登录。
- 显示 Nextendo 用户名、好友代码和连接状态。
- 登录、重新检查、退出登录。
- 未配置客户端 ID 或传输层未完成时显示中文状态，不伪装成已连接。

账号与令牌：

- 刷新令牌保存在 macOS Keychain，服务名
  `org.nxnative.nextendo.v2`，按 Title ID 分开。
- 访问令牌、Nextendo 游戏令牌只保留在进程内存或传给游戏进程的短期会话中。
- 每次准备会话时获取 `nex-token`、`network-config` 和 `online-status`。
- Nextendo CA 写入当前游戏的 Application Support 目录，文件权限 `0600`。
- 日志和界面不输出访问令牌、刷新令牌或游戏令牌。

主机门禁：

- `DM_NEXTENDO=1`。
- `DM_LAN_MODE=nextendo`。
- Hermit Session Grant 必须包含 `nextendo-v1`。
- `dm_nextendo_enabled()` 同时检查发布版本、设备授权和当前游戏能力。
- Nextendo 模式不会创建 `nn::ldn` 网络。
- `nn::account` 只在 Nextendo 模式返回 Nextendo 账户 ID、用户名和带 `nnex`
  的 ID Token；LAN/Eglantine 分支保持原逻辑。
- ID Token 使用进程内 RSA-2048 私钥真实执行 RS256 签名，补齐 `kid`、
  `jku` 和 `nintendo` 设备声明。私钥只存在内存，不写入 Keychain 或磁盘。
- `nifm` 在 Nextendo 模式报告真实网卡可用，socket 服务进入独立的真实网络
  分支；LAN/Eglantine 仍按原选择运行。
- `nn::nsd` 在 Nextendo 模式调用 Nintendo 域名路由；其他模式仍返回原来的失败。
- Nintendo 域名路由、IPv4 解析和 `GetAddrInfo` 已有独立实现：
  `dm_nextendo_route.c`、`dm_nextendo_dns.c`。
- 路由覆盖 Nintendo Account 的 BAAS 重写、`nncs2-*` NAT 检查主机、
  Nintendo/Nintendo Wi-Fi/Demonware 域名。IPv4 字面量走
  `AI_NUMERICHOST`，不再为已知地址重复查询 DNS。
- Nextendo 启动准备阶段会提前解析 `server_host` 和 `nat_host` 为 IPv4，
  避免游戏内首次 DNS 占满 NPLN 的 1 秒请求期限。
- gRPC 的 `pthread_cond_clockwait` 使用 Switch ABI 的单调时钟号；
  `gRPC timed wait` 不再因错误的宿主时钟号直接返回 `95`。
- `nnsslConnection*` 和 `nn::ssl::Connection` 的 Nextendo 分支已用
  Network.framework 实现真实 TLS、Nextendo CA 固定验证和 ALPN 设置；
  LAN/Eglantine 仍返回原来的 TLS 失败桩。
- NPLN 和 `gs.nintendo.net` 的 ALPN 只保留 `h2`、`http/1.1`，避免网关
  因无关协议项拒绝握手。
- Nextendo 的 gRPC 分配器默认继续使用游戏堆，并与 NPLN 全局小对象分配器
  共用串行锁。实测宿主 malloc 地址会被游戏的 `MapMemory` 以 `0xd401`
  拒绝，因此不能把 Lichii 原生 gRPC 的宿主堆模型直接搬到游戏内 ABI。
  宿主堆只保留为 `DM_NEXTENDO_GRPC_HOST_ALLOC=1` 的显式实验路径。
- Nextendo 的 TCP guest fd 带 generation。关闭时先 `shutdown` 唤醒旧
  poll，再进入默认 2 秒隔离期，期间不复用 guest fd 或宿主 fd；poll 返回
  时还会核对 generation，避免把旧连接事件写到新 socket。
- `DuplicateSocket` 已实现 Switch 的共享关闭语义：关闭任一共享描述符后，
  同一 socket 的其他副本也立即失效。
- Nextendo 模式关闭 core preemption，避免 gRPC worker 清理与同核抢占
  交错后破坏游戏的 `StandardAllocator` 释放链表。
- gRPC channel shutdown 的重复完成回调已改为幂等：重复回调不再销毁
  同一个对象，但仍会发布调用完成结果。
- Nextendo typed `AddrInfo` 使用 live 生命周期，`FreeAddrInfo` 不回收
  NPLN 仍可能读取的结果；raw ICMP ping socket 返回 `EPROTONOSUPPORT`，
  走 Pia 认可的可选路径，避免选车阶段 `abort`。

正式路径固定使用游戏堆。只有显式设置
`DM_NEXTENDO_GRPC_HOST_ALLOC=1` 才会试验宿主堆；该模式已知会在 NPLN
启动时触发 `MapMemory refused (0xd401)`，不能用于发布。

Cloudflare：

- 能力集合增加 `nextendo-v1`。
- 管理员页显示“Nextendo 联机”复选框。
- D1 迁移 `0004-nextendo-capability.sql` 将该能力加入现有游戏目录的默认能力。
- 已签发的旧 Grant 需要管理员重新允许并勾选 Nextendo；旧 Grant 不会自动获得能力。

## 3. 构建配置

Nextendo 需要自己的公开 OAuth 客户端 ID。不要复用 MKWMP、ACNHRecomp 或其他
项目的客户端 ID。到 `https://nextendo.network/developers` 创建公开客户端，
配置回环回调，并启用以下权限：

- `identity`：账户身份。
- `game.matchmaking`：`nex-token`、NPLN 和在线匹配。
- `friends`：为后续游戏内好友列表预留。
- `presence`：为后续好友在线/正在游戏状态预留。

然后：

```bash
./hermit.py build "/path/to/Mario Kart World dump" \
  --engine no-lag-kart --lan \
  --nextendo-client-id 'nxc_...'
```

正式构建当前仍写入 `DMNextendoReady=0`。只有 NPLN/TLS/Pia 传输完成端到端验证后，
才可设置 `S2M_NEXTENDO_READY=1` 并发布。

运行时传给主机的不含刷新令牌：

```text
DM_NEXTENDO=1
DM_LAN_MODE=nextendo
DM_NEXTENDO_SERVER_HOST=...
DM_NEXTENDO_NAT_HOST=...
DM_NEXTENDO_NEX_TOKEN=nx2...
DM_NEXTENDO_CA_FILE=...
DM_NEXTENDO_USERNAME=...
DM_NEXTENDO_PID=...
DM_NEXTENDO_ACCOUNT_ID=...
DM_NEXTENDO_GAME_VERSION=1.8.0
```

## 4. 发布前验证

开发构建已经完成以下路径：

1. OAuth 登录并取得 Nextendo 游戏令牌。
2. 互联网模式的 NPLN 登录、匹配、创建小组和加入小组。
3. Pia 对局 transport。
4. 退出小组后重新进入互联网模式。

正式包发布前仍需重复执行：

1. 至少连续三次进入小组、退出小组、再次进入互联网模式。
2. 与线上玩家连续完成至少三场比赛，每场结束后退出小组；确认没有闪退、
   卡加载、旧 socket 泄漏或 `Poll(timeout=-1)` 残留。
3. 检查 `~/Library/Logs/nxnative/0400C3F00006E000.log` 没有
   `CRASH sig`、`FATAL` 或 `game called nn::diag`。
4. 再设置 `S2M_NEXTENDO_READY=1` 并生成候选发布包；构建过程不能绕过
   `nextendo-v1` 授权。

## 5. gRPC 退出崩溃定位

退出小组时的旧崩溃是重复 gRPC shutdown 回调销毁已经释放的对象：

```text
CRASH sig=11
bt: main+0x108c1f0
nextendo_grpc_free_serialized
main+0x10d6de8
main+0x10f5cb8
```

当前运行时补丁需要同时满足下面几点，不能只改其中一项：

- 启动日志包含 `Nextendo kept its serialized gRPC allocator table`。
- 启动日志包含 `Nextendo kept its serialized global allocator table`。
- socket 初始化后包含 `gRPC allocator isolated on the game heap`。
- 包含 `Nextendo: core preemption off for gRPC worker cleanup`。
- 包含 `duplicate gRPC channel shutdown returns without double finalization`。

这些补丁由 `tools/engine/lan/patch.py` 在构建和新引擎副本中重新应用。
更换 nxnative commit 后必须重新运行 LAN patch 和完整构建，不能只替换
`dmhost`；确认上述五行都出现后再测退出小组。

重复 shutdown 必须直接走函数正常返回，不能再继续执行一遍引用计数递减和
`on_consumed`。后者虽然能暂时回到菜单，但会留下已经释放的 event-engine
control block，下一次 transport 析构时会以 `pc=0x1` 崩溃。

本轮崩溃是另一个窗口：`sub_108BFE0` 对已经释放的 refcounted transport
再次调用虚析构，`x8` 读到损坏的虚表指针。除关闭隔离和 generation 校验外，
`crash.c` 仅在 Nextendo 模式、且返回点精确为 `main+0x108c1f0` 时跳过这次
重复析构作最后兜底。成功命中时日志输出：

```text
[lan] ignored a duplicate gRPC refcounted destructor during Nextendo teardown
```

该兜底不匹配其他崩溃，不能当作通用崩溃忽略器。

## 6. 隔离验证层

`tools/engine/lan/nextendo/` 提供不启动游戏的开发验证：

- `fake_server.py`：本地 Nextendo API 契约服务。
- `probe.py`：真实 TCP/TLS、CA 链和主机名验证。
- `test_fake_server.py`、`test_probe.py`：只走回环地址的自动测试。

```bash
cd tools/engine/lan/nextendo
python3 -m unittest -v test_fake_server.py test_probe.py
python3 probe.py --host nex.nextendo.network --ca /path/to/nextendo-ca.pem
```

`dm_nextendo_route.c` 已接入 `nn::nsd`，`dm_nextendo_dns.c` 已接入
`nn::socket::GetAddrInfo` 的 Nextendo 分支；`hle_nextendo_ssl.m` 已实现
TLS 桥接。游戏内 NPLN/TLS/Pia 路径已经实际进入小组和比赛；当前剩余验证
集中在比赛结束、退组、再次匹配和多局循环。

开发构建可设置 `DM_NEXTENDO_TRACE=1`，只输出 Nextendo 的域名路由、DNS、
socket 和 TLS 连接事件；三个现有联机模式不使用该开关。

开发启动器会缓存短期授权和 Nextendo 会话，并在接口超时时重试。缓存只在
未过期时复用，文件权限为 `0600`；准备失败时不会再启动一个缺少 Nextendo
会话的无效测试实例。

### 错误码

- `2321-4992`：Nextendo/Nintendo 的“搜索已接受，但没有组成房间”，不是
  DNS、TLS 或本机 NAT 连接错误。单人反复搜索同一公开模式通常会得到这个
  结果；应改用私密房间、邀请，或等待更多 Nextendo 玩家。
- `2321-2304`：令牌或账户被拒绝。
- `2321-3072`：游戏版本被拒绝，或加入房间所需的会话字段不完整。

2026-12-08 的马车世界复现中，点击在线 `1 人 → Race` 后约几秒返回菜单，
`ErrorResultVariant` 的 word 1 可解码为 `2321-3072`。trace 显示：

- NPLN TCP/TLS 已连接 Nextendo 并正常收发。
- Pia 已向 `51.178.29.194:3478` 发送 UDP 探测并收到服务器回复。
- 随后客户端关闭/停放 Pia UDP，服务端结束会话，游戏打开错误提示并返回菜单。
- 进程没有 panic 或 SIGSEGV。

Lichii 当前也有相同现象和错误码：
<https://github.com/zortos293/Lichii/issues/2920>。因此该现象不是 Hermit
独有的客户端崩溃，至少部分是 Nextendo MKW 匹配/Pia 服务端状态问题。排障时
应同时记录当前开放大厅数量、类别和状态，并尝试 Knockout Tour、私密小组或
不同时间段；若所有模式都返回 3072，应等待 Nextendo 侧修复。

同日的 MKWMP 复盘补充了版本条件：Nextendo 已接受马车世界 1.9.0，但 1.8.0
仍被 matchmaking 以 `FAILED_PRECONDITION "game version mismatch"` 拒绝。
这正对应 `0x180141`，也就是 `2321-3072`：

- <https://github.com/InfinityMP/mkwmp/issues/36>
- <https://github.com/InfinityMP/mkwmp/issues/41>

当前 `no-lag-kart` 固定 commit 只支持 1.8.0（`v917504`），所以不能只改
`tv` 或版本字符串来恢复 Nextendo；那会伪装版本并留下协议不兼容。只有在
1.9.0 的引擎 profile、代码补丁和 shader 列表完成移植并验证后，才应重新开启
Nextendo 公共匹配。

## 7. 代码边界

- `tools/engine/lan/dm_nextendo_auth.m`：Nextendo 账号与网络配置。
- `tools/engine/lan/dm_nextendo.c`：主机侧授权门禁和会话参数。
- `tools/engine/lan/hle_nextendo_ssl.m`：只在 Nextendo 模式启用的 TLS 桥。
- `tools/engine/s2m_launcher.swift`：第四个标签和账号界面。
- `tools/engine/s2m_ui.m`：游戏内按 `1` 的性能浮层和 Nextendo 人数显示。
- `tools/engine/lan/cloudflare/auth/`：`nextendo-v1` 能力与审批。

MKWMP 和 Lichii 只作为公开协议与行为的参考。Lichii 是 GPL-3.0，不能直接
复制进 Hermit。本轮按其 socket descriptor generation、关闭通知、共享
DuplicateSocket 语义、ALPN 过滤、BAAS ID Token 声明和 gRPC 宿主分配模型
独立重写；Nextendo 客户端代码保持 clean-room。

没有直接移植的 Lichii 逻辑：

- 模拟器速度锁和 `GameConnection` 计数：Hermit 运行原生游戏代码，游戏时钟
  本身就是真实时间，不需要模拟器降速。
- Atmosphere `hosts/default.txt` 与其它游戏专属域名表：当前发布的游戏只有
  Mario Kart World，保留最小路由面，后续新增游戏时再按标题扩展。
- Pokémon Scarlet/Violet 的 7575→8463 Gamesync 重定向：不属于马车世界
  路径，未加入当前构建，避免扩大行为面。
- Lichii 的模拟器房间聊天：不是 Nextendo 游戏内聊天协议。

## 8. 启动首帧与加载遮罩

macOS 的游戏窗口会比游戏第一帧更早出现。首帧前要完成游戏模块初始化、
RomFS 和存档挂载、Metal 设备建立、约 501 MB pipeline archive 打开以及
pipeline 预准备；这些阶段游戏还没有提交 NVN 帧，所以看到的是窗口白底，
帧率显示为 0，不是运行中掉帧。

当前开发包在窗口创建后先显示深色“正在进入游戏”遮罩，并在第一个 present
取得 drawable 后移除。`DM_BOOT_COVER=0` 可关闭该遮罩、恢复原始窗口行为。
该改动由 `tools/engine/patch.py` 的 `startup_cover()` 为后续引擎副本重新应用。

## 9. 启动页登录状态

启动页不要求每次重新登录。它从 Keychain 读取该游戏的 refresh token，
在启动页出现、切换回 Nextendo 或用户手动重新检查时静默调用
`--nextendo-status`。只有明确未登录、refresh token 失效或服务端拒绝时才
要求重新登录。

网络暂时不可用时保留上次用户名和好友码，状态显示“无法检查”，不把账号
误报为失效，也不允许直接开始 Nextendo 联机。点击开始游戏时仍会执行
`--nextendo-prepare` 刷新短期 `nex-token`，因此启动页停留时间不会直接
变成使用过期令牌。

## 10. 游戏内 Nextendo 在线人数

按 `1` 打开的透明性能浮层在 Nextendo 模式下增加：

```text
Nextendo 在线 6 人 · 1 个大厅
大厅：竞速 · 开放 · 3/24
Nextendo Ping 48 ms · 丢包 0.8% · 重连 0
```

数据来自 Lichii 使用的公开接口
`GET https://nextendo.network/api/online-counts`，不携带账号令牌。解析兼容：

- `jeux[].titres` + `jeux[].joueurs`：共享服务器的 title 组优先取该组人数。
- `counts["<16 位 title id>"]`：没有分组条目时按当前游戏 title ID 取值。
- title ID 按十六进制数值比较，因此接口当前返回的小写 ID 和本地大写 ID
  能正确对应。

登录态有效且当前授权包含 `friends` scope 时，还请求：

```text
GET https://nextendo.network/api/status/live
```

大厅详情按 title 组取值，并读取 Nextendo 当前返回的：

- `lobbies[]`：大厅数量。
- `mode` / `kind`：大厅类别，如 `Race` / `mkw-race`，显示为“竞速”。
- `state`：`open` 显示“开放”，比赛中显示“比赛中”。
- `count` / `max`：大厅当前人数和上限。
- `players[]`：该游戏当前可识别的在线人数。

浮层首次显示时立即读取，之后每 60 秒刷新一次；请求在后台队列执行，不阻塞
游戏线程。access token 在游戏进程内缓存到过期前一分钟，正常情况下不会
每分钟读取 Keychain；refresh token 被拒绝时只显示公开人数。读取中显示
“Nextendo 人数读取中…”，公开人数失败时显示“Nextendo 人数不可用”，下一
分钟自动重试。非 Nextendo 模式不增加这些行。

浮层不显示大厅玩家名，也不输出令牌或账号隐私字段。如果 `/api/status/live`
不可用、授权缺少 `friends`，或某游戏没有详细条目，则退回到只显示公开总人数。

Ping/丢包来自 Nextendo 服务器 IPv4 的后台 ICMP 探测：每 5 秒发 5 个样本，
保留最近 100 个样本计算丢包率，Ping 显示当前回复的平均 RTT。探测在独立
后台队列执行，不占用游戏匹配线程。如果服务器屏蔽 ICMP，则 Ping 显示
`--`；这不会影响总人数和大厅信息。重连计数统计 Nextendo 网络在至少一次
成功连接之后发生的连接失败/重试事件。

解析函数是
`dm_nextendo_online_players_body()`，真实请求函数是
`dm_nextendo_online_players_json()`。开发契约服务器
`nextendo/fake_server.py` 同时提供 `/api/online-counts` 的固定响应供自动测试。

大厅解析函数是 `dm_nextendo_live_status_body()`，认证请求函数是
`dm_nextendo_live_status_json()`。`nextendo/live_probe.m` 提供不启动游戏的
本地探针；`DM_NEXTENDO_LIVE_DEBUG=1` 只打印大厅字段名和
`count/kind/max/mode/state`，不打印玩家名或令牌。
