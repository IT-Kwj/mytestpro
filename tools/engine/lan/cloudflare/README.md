# Eglantine 公共房间缓存 Worker

LAN 在线授权的 Worker、D1 schema 和管理页在
[`auth/`](auth/) 子目录，和这个只读公共房间缓存相互独立。

这个 Worker 只读固定地址 `https://api.ynet-fun.xyz/lobby`，不会发布或修改
Eglantine 公共房间。JSON 原样缓存 25 秒，避免免费 Worker 的 10 ms CPU
限制因为解析大响应而触发 1102。

在自己的 Cloudflare 账号部署：

```bash
cd tools/engine/lan/cloudflare
npx wrangler deploy
```

然后在 Cloudflare 控制台给 `eglantine-lobby-cache` 添加自定义域名，例如
`lobby.example.com`。游戏 LAN 版启动窗口的“房间列表”填写：

```text
https://lobby.example.com/lobby
```

Worker 固定上游地址，不能当作任意 URL 代理使用。公共房间发布仍需要
Eglantine 自己的 `/jwt/internal` 授权；本项目目前只读取房间列表。
