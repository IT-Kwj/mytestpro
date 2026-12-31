# Game LAN and Eglantine development

This directory holds the host-side control plane for running local play over
the Macs' LAN. Mario Kart World, Splatoon Raiders, Super Smash Bros. Ultimate,
Monster Hunter Rise, Splatoon 3 and Mario Kart 8 Deluxe use it; each game keeps its own build, title ID,
authorization grant and release identity. It is development code for `--lan`
builds and is not used by ordinary offline builds.

Long-standing default for new LAN builds: follow Splatoon Raiders' LAN logic.
Use only Direct LAN, Eglantine public rooms and direct IP/port; do not add a
Nextendo entry. Give each game its own Title-ID-derived Eglantine ID, build
family, Release ID, `.lan` Bundle ID, D1 game-catalog row and per-device grant.
Keep the normal offline build separate and default to `zh-Hans`. Include
compatible host-side cheats in LAN builds whenever they are available;
`--lan` and `--cheats` may be used together.

The host implements the `nn::ldn` membership layer and two transports:

- open access point / station
- create a network and publish one `NetworkInfo`
- scan and connect over the Macs' LAN on UDP/TCP port 11452
- scan, connect and synchronise over Eglantine Room LDN packets
- keep node addresses, node counts and the state-change event in sync
- carry advertise data, security material and network configuration
- a real UDP/TCP/ICMP socket backend for local LAN
- an Eglantine virtual socket backend for UDP, raw ICMP and broadcasts

Pia's traffic goes through the selected backend. The local-LAN path is unchanged
when no Eglantine room is configured.

In Eglantine mode Pia keeps real sockets, but every non-loopback UDP socket is
mirrored through the room. Packets addressed to the room's virtual subnet or
broadcast are sent through Eglantine and room replies are delivered back to the
same socket using Lichii's matching rules: protocol, bound port and broadcast
flag. The guest-visible endpoint keeps the room's virtual IP and requested or
assigned guest port, while the helper host socket binds `INADDR_ANY`; macOS has
no interface address in the Eglantine `192.168.0.0/16` room subnet. Making the
sockets fully virtual breaks Pia initialization; leaving them physical connects
the room but hides LAN groups from other Eglantine clients.

## Room modes

The LAN app's start window has four modes:

- `局域网`: two Macs on the same local network use port 11452 directly.
- `公共房间`: reads Eglantine's public lobby and joins the selected room.
- `直接连接`: joins an Eglantine Room by IP/domain, port and password.
- `Nextendo`: a separate account and `nextendo-v1` grant. It does not start an
  LDN network. Account/session preparation is implemented; the NPLN/TLS
  transport has an isolated Network.framework TLS bridge and still needs
  in-game path verification.

See [`docs/nextendo-integration.md`](../../../docs/nextendo-integration.md).
The Splatoon Raiders build and verification notes are in
[`docs/splatoon-raiders-lan-development.md`](../../../docs/splatoon-raiders-lan-development.md).
The Splatoon 3 build notes are in
[`docs/splatoon-3-lan-development.md`](../../../docs/splatoon-3-lan-development.md).
The Mario Kart 8 Deluxe build notes are in
[`docs/mario-kart-8-deluxe-lan-development.md`](../../../docs/mario-kart-8-deluxe-lan-development.md).
The Super Smash Bros. Ultimate build and verification notes are in
[`docs/super-smash-bros-ultimate-lan-development.md`](../../../docs/super-smash-bros-ultimate-lan-development.md).

The window writes `lan-room.env` under the app's
`Application Support/nxnative/<title ID>/` folder. `dmhost` reads the same file
when it starts with `DM_LAUNCHER=0`. Environment variables override the file:

```text
DM_LAN_MODE=eglantine
DM_EGLANTINE_HOST=203.0.113.10
DM_EGLANTINE_PORT=24872
DM_EGLANTINE_PASSWORD=
DM_EGLANTINE_NICKNAME=IT_K
DM_EGLANTINE_TOKEN=
```

The public lobby is read-only. This project does not publish rooms to Eglantine's
list; that endpoint requires Eglantine's own authentication. The Cloudflare
read-through cache is in `cloudflare/`.

The antenna button next to an Eglantine public or direct room runs the real ENet
join handshake before the game starts. It reports wrong password, full room,
version mismatch and timeout, then disconnects from the probe. The game's key-1
overlay shows the live `Eglantine 已连接` state and virtual IP. If the host exits
with a recorded room error, the Mac launcher shows that error after the game
window closes.

Run the host-only checks with:

```bash
make -C tools/engine/lan check
```

The suite covers the direct-LAN transport, socket mapping, Eglantine join/LDN
packets/proxy packets, two virtual clients creating and joining a room, UDP and
raw ICMP round trips. It uses loopback only and does not start the game, touch a
dump, or open a firewall port on an external interface.

Production LAN builds add `DM_LAN_RELEASE=1`, `NDEBUG`, and `-g0`. This compiles
out the single-Mac test-instance mapping and trace environment switches. Release
packaging then strips local symbols and debug tables from both Mach-O
executables.

## One-Mac dual-instance test

`DM_LAN_INSTANCE=0` and `DM_LAN_INSTANCE=1` put the two processes on the test
network `10.77.0.0/24`. Pia ports are mapped to adjacent host ports, broadcast
packets are copied to both instances, and received addresses are translated
back to virtual IPs. The normal two-Mac path is unchanged when this variable is
absent.

Launch two isolated app instances with:

```bash
./tools/engine/lan/run_single_mac.py
```

Each instance gets its own `DM_ROOT`, save, temporary folder and audio setting.
The second launcher rotates the current game log to `.prev.log`, so the two
processes continue writing to separate log files.

Direct LAN's single-Mac path is test-build-only: release builds define
`DM_LAN_RELEASE=1` and compile `DM_LAN_INSTANCE` out. In a non-release host,
instances 0 and 1 advertise `10.77.0.2` / `10.77.0.3` to the guest and bind
their LDN UDP/TCP sockets to `127.0.0.1:11452` / `127.0.0.1:11453`; scan
requests use the other instance as a unicast peer. Pia sockets keep their
test-network mapping on loopback with per-instance ports, including UDP
`12345`, `35000`, `49152` and `11452`. Do not use the single-Mac path as a
replacement for the two-Mac validation of the release build.

Keep both game windows visible side by side while testing. When a game window
is fully covered, macOS Metal `nextDrawable` can stall for about one second on
the first frames after the window becomes occluded (observed as 977-1012 ms
whole frames in the Splatoon Raiders test); Pia's heartbeat can time out during
that stall and the match reports a connection error. This is a window present
path issue, not an LDN discovery or port mapping failure.

## Licensing hook

Eglantine compatibility does not remove online authorization. The launcher
registers a per-Mac P-256 identity in Keychain, requests a grant for the current
stable game ID, and obtains a 45-minute Session Grant from
`https://auth.gamex.de5.net`. `dm_lan_enabled()` accepts only a valid signed
Session Grant for the current game and build family; `dm_lan_create()` is not
reached otherwise. `dm_lan_auth.m` verifies the signature and starts the
heartbeat that picks up revocation. Heartbeats run every 30 minutes, and the
host caches the Keychain `SecKeyRef` in memory so normal renewal does not query
Keychain again. The host also verifies the enclosing app's code signature
before enabling LAN. Release builds carry an `S2M_RELEASE_ID` watermark, and the
packager copies `LAN_EULA.md` and `AI_USAGE_POLICY.md` into
`Contents/Resources`; the start-window menu that opened them has been removed.
See `docs/mario-kart-world-lan-authorization.md` and
`docs/mario-kart-world-lan-rebuild-runbook.md`.
