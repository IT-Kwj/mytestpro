# Splatoon Raiders LAN 开发记录

状态：构建配置已按 Mario Kart World 1.9.0 联机版的结构独立出来；
已完成游戏内本地联机入口、创建房间、UDP/TCP 监听、协议加入和单 Mac
双实例联机实测。2026-12-17 已生成正式包
`work/release/斯普拉遁 涂击队 联机版.app`（Release ID
`lan-2a8904f93105`）。2026-12-15 已为 `/Applications` 中的安装版补上
EasyTier `utun*` 虚拟网卡选择，保留原 Release ID、授权和存档。
两台真实 Mac 的完整双人进关仍建议在正式分发前
实机再确认一次。

## 固定信息

| 项目 | 当前值 |
|---|---|
| 游戏 | Splatoon Raiders / 斯普拉遁 涂击队 |
| Title ID | `0400380020056000` |
| 游戏版本 | update `v65536` |
| 普通构建 | `nxnative` |
| 联机构建 | `nxnative-lan` |
| 引擎 | nxnative `8e92abc30c206c247c2d53b14e30a29cea13e8fa` |
| LAN 源码目录 | `engines/nxnative-8e92abc30c20-lan/` |
| 构建族 | `nxnative-v65536-lan` |
| 当前 Release ID | `lan-2a8904f93105` |
| App | `work/斯普拉遁 涂击队 联机版.app` |
| Bundle ID | `org.nxnative.0400380020056000.lan` |
| 授权能力 | `direct-lan`、`eglantine-room-v1` |
| Nextendo | 不启用 |

## 接口覆盖

使用 nxnative 的 `nso_syms.py` 对比马车世界和涂击队主程序：

- 涂击队导入 `nn::ldn` 26 项，全部已有实现。
- 涂击队导入 `nn::pia` 4 项弱符号，全部已有处理。
- 涂击队导入 `nn::socket` 32 项，没有马车世界未覆盖的新接口。
- `nn::nifm`、`nn::nsd` 接口也与现有 LAN 主机兼容。

当前复用 `hle_ldn.c`、`hle_lan_socket.c`、`dm_lan.c`、`dm_eglantine.c`
和 `dm_lan_socket.c`。涂击队自己提供 `NetworkConfig`、节点上限和房间
advertise data；本地无线支持 2-4 人。

## 游戏身份

LAN 主机不再把马车世界名称和 SSID 写死：

- `DM_LAN_GAME_NAME`
- `DM_LAN_GAME_SSID`
- `DM_LAN_GAME_MATCH_NAMES`
- `DM_EGLANTINE_GAME_ID`

涂击队开发构建使用：

```text
DM_LAN_GAME_NAME=Splatoon Raiders
DM_LAN_GAME_SSID=Splatoon Raiders LAN
DM_LAN_GAME_MATCH_NAMES=splatoon raiders,涂击队
DM_EGLANTINE_GAME_ID=288291949340090368
```

`tools/engine/lan/patch.py` 现在按 `DM_GAME` 选择游戏身份；马车世界的
主程序偏移补丁、gRPC 和 Nextendo 专用改动不会应用到涂击队。

## 构建

普通离线构建保持 `nxnative`：

```bash
./hermit.py build "/path/to/Splatoon Raiders dump"
```

专用联机构建使用独立构建 ID 和独立引擎目录：

```bash
.venv/bin/python ./hermit.py build \
  "/path/to/Splatoon Raiders dump" \
  --engine nxnative-lan --lan \
  --icon "/path/to/logo.png"
```

`game.json` 的 `nxnative-lan` 条目固定：

- `lan_only`，未传 `--lan` 时拒绝构建
- App 名 `斯普拉遁 涂击队 联机版`
- 独立 Bundle ID `org.nxnative.0400380020056000.lan`
- 默认语言 `zh-Hans`
- `DM_FOCUS_KEEP=1`、`DM_NETWORK=off`、`DM_LANG=zh-Hans`
- 与普通版共用 `shader_list.tsv`

`hermit.py` 还会写入：

- 独立的 `engines/nxnative-8e92abc30c20-lan/`
- `DM_LDN=1`
- `S2M_RELEASE_ID=lan-2a8904f93105`
- `S2M_LAN_NEXTENDO=0`

LAN 构建通过 `tools/engine/patch.py` 和 `tools/engine/lan/patch.py`
自动应用联机 host、启动页、授权和打包改动。2026-12-22 起新的长期规则是
联机版兼容的宿主金手指默认一并打包，`--lan` 与 `--cheats` 可同时使用；
此前已经生成的涂击队旧联机包未包含金手指，未来重建时可加上。

新版 nxnative 使用 `DM_UID0`/`DM_UID1` 持久本地用户槽位。LAN 补丁保持
本地用户 UID 不变，所以 `nxnative-lan` 直接读取普通版在
`~/Library/Application Support/nxnative/0400380020056000/save/` 中的同一
存档；只有网络服务账号 ID 按 LAN 主机身份区分。

## 授权

D1 `game_catalog` 中涂击队已启用，默认能力只有：

```json
["direct-lan", "eglantine-room-v1"]
```

申请、批准、Session Grant、心跳和撤销仍按 `device_id + game_id` 隔离。
涂击队授权不能解锁马车世界，反之亦然。当前开发设备的涂击队 Grant 已批准。

迁移文件：`tools/engine/lan/cloudflare/auth/migrations/0005-splatoon-raiders-lan.sql`。

## 测试流程

先做不启动游戏的检查：

```bash
python3 tools/engine/lan/test_splatoon_lan_config.py
make -C tools/engine/lan check
```

完整构建后：

1. 启动 `work/斯普拉遁 涂击队 联机版.app`。
2. 启动页确认涂击队显示“已授权”。
3. 确认启动页只显示“局域网 / 公共房间 / 直接连接”，没有 Nextendo。
4. 选择“局域网”，点击“开始游戏”。
5. 游戏内进入本地无线/在线多人入口，选择 1 人创建小组。
6. 检查 `~/Library/Logs/nxnative/0400380020056000.log` 中是否出现：
   - `ldn Initialize`
   - `CreateNetwork` 或 `Scan`
   - `dm_lan_create_network`
   - Pia 的房间 UDP socket（Splatoon Raiders 实测为 `12345`）

2026-12-16 已修复点击“本地联机”弹出 `2318-0008` 的问题：

- 原因：`nn::ldn::GetNetworkInfo` 在尚未建房/连接时原先返回通用
  `RES_FAIL`（`0x2A2`），但真实 LDN 应返回模块 `0xCB` 的
  `InvalidState`（`0x40CB`，显示格式为 `2203-0032`）。Pia 收到错误的
  模块码后把它转换成自己的 `2318-0008`（`InvalidState`）。
- 修复：`tools/engine/lan/hle_ldn.c` 引入 `RES_LDN_INVALID_STATE`
  （`0x40CB`），LDN 状态相关失败统一返回该结果；`GetNetworkInfo`
  失败时同时清零 `0x480` 字节输出。`dm_lan.c` 在 `CreateNetwork` 时
  保留之前设置的 `accept_policy`，并在无效状态下拒绝 `Scan`。
- 验证：无报错进入“本地联机”页面；按 Y 创建房间后成功执行
  `OpenAccessPoint` → `CreateNetwork`，房间监听
  `172.16.145.2:11452`（UDP/TCP），Pia 成功打开
  `UDP 12345` 游戏 socket；模拟客户端可扫描到房间、连接并收到
  `node_count=2` 同步包。

局域网联机操作：

1. 两台 Mac 连接同一个 Wi-Fi/局域网，使用相同游戏版本的
   `斯普拉遁 涂击队 联机版.app`。
2. 房主进入游戏“本地联机”页，按 `Y` 创建房间，看到“正在募集成員”。
3. 其他玩家进入同一页面，稍等或按 `X` 刷新，选中房间加入。
4. 若 macOS 首次询问“本地网络”权限，需要允许。

## Direct LAN 广播修复

2026-12-17 排查“主机建房后其他设备扫描不到房间”时确认：

- macOS 不会把发往网段广播地址的 UDP 数据投递给只绑定单个本机 IP 的
  socket。`dm_lan.c` 原先将 LDN UDP `11452` 绑定到本机地址，因此
  其他 Mac 和 Lichii 发出的广播 `SCAN` 无法进入主机，房间创建成功但
  不会出现在对方列表中。
- LDN 的 UDP socket 现在绑定 `INADDR_ANY`；`lan->ip`/`lan->mask` 仍用于
  计算定向广播地址和填写 LDN 节点信息，TCP `11452` 仍监听选中的本机
  地址。
- `DM_LAN_MODE=lan` 或 `direct` 现在会覆盖 `lan-room.env` 中残留的
  `mode=eglantine`，避免测试命令误走 Eglantine 房间。
- `test_dm_lan.c` 增加 UDP 绑定通配地址和直连模式覆盖的回归检查。

已完成的验证：

- `make -C tools/engine/lan dm_lan-test`、`test_splatoon_lan_config.py`
  和整套 `make -C tools/engine/lan check` 通过。
- 在工作区实际网段上用 `dm_lan` 主机发送广播 `SCAN`，收到
  `type=1 / 1152字节` 的 `SCAN_RESPONSE`，SSID 为
  `Splatoon Raiders LAN`。
- 以 `DM_LAN_RELEASE=1` 重编 `dmhost` 并替换
  `work/斯普拉遁 涂击队 联机版.app/Contents/MacOS/dmhost`，重新
  ad-hoc 签名，`codesign --verify --deep --strict` 通过。

仍需两台网络端点完成的游戏内验证：

1. 本机联机版 ↔ 另一台设备上的 Lichii：同一 Wi-Fi，Lichii 开启
   `LAN play`，本机选择“局域网”；先由一方建房，另一方刷新扫描。
2. 两个本机联机版：两台 Mac 均连接同一局域网且分别有涂击队授权，
   都选择“局域网”，一方按 `Y` 建房，另一方按 `X` 刷新并加入。

Direct LAN 使用真实 UDP/TCP `11452`，同一 macOS 的两个实例会抢占
同一端口，不能用单机双进程替代上述两台设备测试。macOS 防火墙开启时，
首次运行还需要允许 App 接受入站连接并允许“本地网络”权限。

### 单 Mac 临时测试版

为了在只有一台 Mac 时先验证链路，测试版可以不带
`DM_LAN_RELEASE=1` 编译，保留 `DM_LAN_INSTANCE`：

- 实例 0/1 对游戏分别使用 `10.77.0.2` / `10.77.0.3`；
- LDN UDP/TCP 实际绑定 `127.0.0.1:11452` / `127.0.0.1:11453`，扫描时
  以另一个实例的回环地址作为单播 peer；
- Pia socket 继续使用测试映射，端口按实例加一，包含 Splatoon Raiders
  使用的 UDP `12345`。

临时 App 为 `work/斯普拉遁 涂击队 联机版 单Mac测试.app`，通过独立的
`gen/0400380020056000/dmhost-test` 和 `test-obj` 构建，不会覆盖正式的
`dmhost` 或正式 LAN 引擎。启动两个隔离实例：

```bash
python3 tools/engine/lan/run_single_mac.py \
  --title-id 0400380020056000 \
  --app "work/斯普拉遁 涂击队 联机版 单Mac测试.app" \
  --fresh
```

脚本会复制当前应用程序存档到 `a` / `b` 两套隔离目录，自动通过应用内
`dmhost --lan-auth-start` 获取当前已批准设备的 Session Grant，并把
`DM_LAN_SESSION` 传给两个实例；同时传入 `-window.show NO`，避免图形
启动页阻挡自动启动。

2026-12-17 的单 Mac 实机链路测试已通过：

- 两个实例分别启动到 `dmhost`，两份测试存档均是应用程序存档的独立副本，
  原存档未改变；
- 实例 A 创建房间（游戏内地址 `10.77.0.2`，实际 LDN
  `127.0.0.1:11452`）；
- 实例 B（`10.77.0.3`，实际 `127.0.0.1:11453`）扫描到 1 个房间，收到
  `SCAN_RESPONSE` 并通过 TCP 连接，状态到 `DM_LAN_STA_CONNECTED`；
- 实例 A 收到 `node 1 joined`，两边的 Pia UDP `12345` / `12346` 正在
  经回环测试映射通信，日志未出现 `2318-*` 或主动断线错误。

按 `run_single_mac.py` 启动后，用户保持两个游戏窗口可见并排，已实际
完成建房、扫描、加入和进入对局的联机测试，确认单 Mac 测试版联机成功。

测试期间曾出现“发生连接错误”，排查结论如下：

- 当两个游戏窗口同时被其他窗口/应用遮挡时，加入方实例进入
  `present pacing mode 1 → 0`，随后出现约 `981.1 ms` 的整帧长帧
  （`submit+present` 仅 `14.3 ms`）；紧接着它关闭 Pia UDP socket，
  LDN 状态从 `5 → 4 → 1 → 0`，游戏显示“发生连接错误”。
- 断开后每次该窗口再次被遮挡，都会重复出现约 1 秒长帧
  （`977.6`～`1012.2 ms`），均发生在 `window covered` 后 5～7 帧。
  根因是 macOS Metal `nextDrawable` 在窗口遮挡时的等待超时，不是 LDN
  扫描或 Pia 端口映射失败。两个完整实例在 36 GB Mac 上同时运行还会造成
  明显内存压缩（可用内存低于 1 GB、压缩内存 7～9 GB），会放大卡顿。
- 规避方式：单 Mac 联机测试时两个窗口保持可见并排，不要在联机对局中
  切换到其他应用把游戏窗口盖住、最小化或切换 Space。正式双 Mac 构建没有
  单 Mac 映射，但仍使用相同的窗口 present 路径，对局中也应避免让游戏窗口
  被完全遮挡。

该模式只用于短时协议验证。单实例约 15 GB，两实例在 36 GB Mac 上会明显
内存压缩；正式发布仍使用双 Mac 的真实局域网路径。

## Lichii / Eglantine 兼容

2026-12-16 增加了与 Lichii/Eglantine 的互通支持：

- **Direct LAN（Lichii 的 LAN play）**：Lichii/Eglantine 使用同一套
  `ldn_mitm` 协议（UDP/TCP 11452、magic `0x11451400`），但会对较大的
  `ScanResponse`、`Connect`、`SyncNetwork` 帧做 ldn_mitm 零字节压缩。
  `dm_lan.c` 现在增加 `dm_lan_packet_decode_into` 和
  `decompress_zero_run`，可以不解压到输入缓冲而直接解析压缩帧；本方仍发送
  标准未压缩帧，Lichii/Eglantine 也会接受。
- **Eglantine 房间模式**：协议消息和字段顺序与 Lichii/Eglantine 一致。
  Lichii/Eglantine 的 `ProxySocket::SendTo` 会先用 zstd 压缩 Pia 的 UDP
  和 raw ICMP 载荷，房间服务器只原样转发；接收端遇到无法解压的载荷会
  直接丢弃。switch2mac 的发送端现在也会压缩 `ID_PROXY_PACKET` 载荷，
  接收端同时兼容 zstd 和旧 raw 载荷；ENet 客户端 MTU 也对齐到 1200。
  Eglantine 模式下所有非回环 UDP socket 都进入房间镜像，不再依赖
  `12345`/`35000`/`49152` 白名单。房间 socket 的宿主真实 fd 绑定
  `INADDR_ANY`，游戏看到的本地 IP 和端口仍保留为虚拟地址与请求/分配端口；
  房间回包按 Lichii `ProxySocket::MatchesPacket` 的协议、端口、广播规则
  匹配。Splatoon Raiders 的 Pia 实测绑定 UDP `12345`（通配地址）。
  - 旧实现发送未压缩载荷时，Lichii 能搜到并加入房间，但约 8 秒后因
    Pia 数据收不到而断开并显示 `2318-0533`。
  - 仅加入 `12345` 后，选图进对局仍可能出现“发生连接错误”。修正房间
    socket 绑定与匹配规则后，Mac 原生版和 Lichii 已能双向交换对局 UDP
    数据并正常开始游戏。
- 使用限制：
  - Lichii 需要在设置中打开 `LAN play` 才能使用 Direct LAN；本机
    `~/.config/lichii/qt-config.ini` 现已设置为 `lan_play=true`。
  - Direct LAN 同机试两个实例仍会争用 UDP/TCP `11452`，必须两台机器。
  - Eglantine 房间走 ENet 房间服务器（默认端口 24872），不占用 11452，
    两台不同机器或同机的两个房间客户端都可测试。

短时协议验证可使用单 Mac 双实例：

```bash
python3 tools/engine/lan/run_single_mac.py \
  --title-id 0400380020056000
```

涂击队单实例常驻内存约 15 GB，两台实例在 36 GB Mac 上会进入严重内存压缩；
双实例只用于短时协议验证，不作为正常游玩方式。

## EasyTier / 虚拟网卡选择

已安装的 `/Applications/斯普拉遁 涂击队 联机版.app` 已同步马车世界
联机版的 EasyTier 支持：

- 启动页“局域网”模式列出 `en*`、`utun*` 等 `UP + RUNNING` 的 IPv4
  接口，并保存到 `lan.ip`；
- 选择 `utun6 · 192.168.6.x/24` 时写入 `lan-room.env` 的 `ip=`；
- `dm_lan.c` 对显式选择的 IP 允许 `utun*` 和点到点接口，自动模式仍只
  优先物理网卡；
- 保留原 `nxnative-8e92abc30c20` 引擎、Release ID
  `lan-2a8904f93105` 和原存档，不需要重新授权。

本次仅增量重编并替换启动器和 `dmhost`，未重编游戏资源、着色器或管线。
修改前二进制和源码保存在
`work/restorepoints/splatoon-easytier-20261223-135904/`。

## 当前边界

- 完整重建前需要约 40 GiB 可用空间。当前正式包：
  `work/release/斯普拉遁 涂击队 联机版.app`，约 23 GB；
  工作副本 `work/斯普拉遁 涂击队 联机版.app` 与正式包为同卷 APFS 克隆。
  正式包 Release ID `lan-2a8904f93105`，Build family
  `nxnative-v65536-lan`，Bundle ID
  `org.nxnative.0400380020056000.lan`；两个 Mach-O 均已
  `strip -x -S` 并通过严格 ad-hoc 签名校验。
- 正式包重建方式：在
  `engines/nxnative-8e92abc30c20-lan/` 重新应用补丁后，以
  `-O2 -g0 -DNDEBUG -DDM_LAN_RELEASE=1` 重编 `dmhost`，用
  `pack_app.build_launcher` 重建 `nxnative`，替换到 App 后剥离并重新
  签名。本次 `dmhost` SHA-256 为
  `4106dd4f630e9c038d617e0cf083470ee06bf4b91a88bb1d0ba805df000fa060`，
  `nxnative` SHA-256 为
  `0e5e86fa39c98849b7bcf0e1b748810e6b93e0c1e2275161a29428a10b834387`，
  `codesign` CDHash 为
  `e5aa2730f3c7666610a65844d121c6e5f695ddd8`。
- 已从 `/Applications/斯普拉遁 涂击队 联机版.app`（包含 EasyTier
  虚拟网卡选择更新）生成 3 GiB 分卷上传目录：
  `Downloads/Mac编译/TJD/斯普拉遁 涂击队 1.0 联机版 macOS upload`
  （`.z01` 至 `.z06` 加 `.zip`，共 7 个数据文件，分割总物理大小
  `22,111,513,551` 字节，`du -sh` 约 21 GiB）；其中包含
  固定模板生成的中文 `解压说明.txt`、指定微信图片、
  `斯普拉遁 涂击队 1.0 联机版 macOS.sha256`。`7zz t` 完整校验通过，
  `shasum -a 256 -c` 全部 `OK`。
- 正式包不包含 `Contents/Resources/cheats`，没有 Nextendo 入口；
  `AI_USAGE_POLICY.md`、`LAN_EULA.md` 已随包存在。正式包内无日志、
  `.DS_Store`、dSYM 或 profiling 文件；二进制已去除项目名和本机路径标识。
- 单 Mac 测试 App（`work/斯普拉遁 涂击队 联机版 单Mac测试.app`）和
  `work/lan-single-mac-raiders/` 测试存档副本仅供诊断，不可对外分发。
- 启动页的“公共房间”和“直接连接”写入的最终配置都是
  `mode=eglantine`，只是房间地址分别来自公共列表选择或手动输入，因此共用
  同一套房间连接、LDN 和 Pia UDP 代理逻辑。公共列表目前没有涂击队专用房
  间时，可用 `ALL GAME`/0 号通用房间或 IP/端口直连。
- 涂击队不显示 Nextendo 方式；D1 和能力列表均没有 `nextendo-v1`。
- 涂击队离线宿主金手指不进入联机版；联机版不使用任何在线金手指。
- 已实机验证本地联机入口、建房和广播/监听；Mac 原生版与 Lichii 通过同一
  Eglantine 房间完成选图并进入对局的流程已跑通。未分别遍历公共列表中的
  不同第三方房间，但它们与直接连接共用同一套实现。
