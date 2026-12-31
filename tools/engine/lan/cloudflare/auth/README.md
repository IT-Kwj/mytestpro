# Hermit LAN authorization Worker

This Worker is the control plane for per-device, per-game LAN grants. Device
identity is shared, but every game has its own `game_grants` row. A Mario Kart
World grant cannot authorize Splatoon Raiders, Super Smash Bros. Ultimate or
any other game.

## First deployment

1. Create a D1 database:

   ```bash
   cd tools/engine/lan/cloudflare/auth
   npx wrangler d1 create hermit-lan-auth
   ```

2. Put the returned `database_id` into `wrangler.toml`.

3. Apply the schema:

   ```bash
   npx wrangler d1 execute hermit-lan-auth --remote --file=schema.sql
   ```

   For a database created before the security-hardening release, apply the
   additive migration instead:

   ```bash
   npx wrangler d1 execute hermit-lan-auth --remote \
     --file=migrations/0002-security-hardening.sql
   ```

4. Generate the ECDSA P-256 signing key:

   ```bash
   node scripts/generate-signing-key.mjs
   ```

   Keep `SIGNING_PRIVATE_JWK` only in a Worker secret:

   ```bash
   npx wrangler secret put SIGNING_PRIVATE_JWK
   ```

   The printed public JWK is compiled into the Mac client later. Never put the
   private JWK, a Cloudflare API token, or the generated key files in the repo.

5. Protect `https://auth.example.com/admin*` with Cloudflare Access. Put the
   team domain and Access application audience in `wrangler.toml`.

6. Deploy and add the custom domain in Cloudflare:

   ```bash
   npx wrangler deploy
   ```

The current deployment uses `auth.gamex.de5.net`. Cloudflare Access protects
only `https://auth.gamex.de5.net/admin`; the `/v1/*` player API stays outside
Access and is protected by request signatures and game-scoped grants.

`ADMIN_API_TOKEN` is optional for local diagnostics. When configured, it only
works through the `X-Admin-Token` request header; do not put it in a browser, a
URL, or the app bundle. Production admin requests use Cloudflare Access.

## Authorization rule

The signing scope is always:

```text
device_id + game_id + edition
```

The two capabilities map to the launcher modes as follows:

| Launcher mode | Capability |
|---|---|
| 局域网 | `direct-lan` |
| 公共房间 | `eglantine-room-v1` |
| 直接连接 | `eglantine-room-v1` |
| Nextendo | `nextendo-v1` |

Public rooms and direct IP connections both use the Eglantine Room virtual
network, so they intentionally share one capability.

The device cannot choose `game_name`; it only sends a catalog `game_id`.
`game_name` is copied from `game_catalog` for admin display and audit. Every
session request repeats the game ID, and the Worker rejects the request unless
that exact game grant is active.

Only `game_catalog.enabled = 1` games can request authorization. Mario Kart
World, Splatoon Raiders, Super Smash Bros. Ultimate, Monster Hunter Rise,
Splatoon 3 and Mario Kart 8 Deluxe are enabled by default with their own independent grants. Other
games stay disabled until they have a LAN build to attach to.

To add another game, insert its stable title ID and display name:

```sql
INSERT INTO game_catalog
    (game_id, game_name, edition, default_capabilities, enabled, created_at)
VALUES
    ('0100XXXXXXXXXXXX', 'Game name', 'lan-v1',
     '["direct-lan","eglantine-room-v1"]', 0, unixepoch());
```

Set `enabled = 1` only when the matching LAN build is ready. Enabling a catalog
entry does not grant access to any device; every `device_id + game_id` still
needs its own approval.

## Endpoints

Player endpoints:

```text
POST /v1/device/challenge
POST /v1/device/register
POST /v1/game/request
POST /v1/game/status
POST /v1/session/start
POST /v1/session/heartbeat
```

Admin endpoints are under `/admin/api/*` and require Cloudflare Access:

```text
GET  /admin
GET  /admin/api/games
GET  /admin/api/grants?game_id=...&status=pending
GET  /admin/api/devices?status=active|blocked
GET  /admin/api/releases?status=active|blocked
GET  /admin/api/audit?q=...&action=...&severity=...&since=...&until=...&limit=...&offset=...
POST /admin/api/devices/:id/block
POST /admin/api/devices/:id/unblock
POST /admin/api/releases/:id/block
POST /admin/api/releases/:id/unblock
POST /admin/api/grants/:id/approve
POST /admin/api/grants/:id/reject
POST /admin/api/grants/:id/revoke
POST /admin/api/grants/:id/delete
```

`delete` removes the selected grant together with its sessions and activation
requests, freeing the per-device/game slot for another build family. The device,
releases and grants for other games are kept, and a `grant.deleted` audit event
is written.

All player requests are signed by the device's P-256 key. The Worker checks
the signature over a canonical JSON object with fixed property order. Timestamps
must be within five minutes. Normal heartbeats do not update `last_seen_at`; the
Worker performs a conditional one-row update at most once per hour.

New devices must pass a stateless proof-of-work registration challenge. Existing
devices only send the normal signed registration request. Challenge issuance
does not write D1, so repeated challenge requests cannot consume the free daily
write allowance. The default difficulty is 18 leading zero bits and can be
changed with the non-secret `REGISTRATION_DIFFICULTY` Worker variable.

Registration, game requests and session starts record a hash of
`device_id + op + nonce` in `request_nonces`. Reusing the same nonce for the same
operation is rejected. Heartbeats and status reads intentionally do not write a
nonce row, keeping the 30-minute heartbeat read-only.

The client signs the UTF-8 bytes of `JSON.stringify(canonical)` with ECDSA
P-256/SHA-256 and sends the raw signature as unpadded base64url. Canonical
property order is:

```text
device.register.v1:
op, device_id, release_id, timestamp, nonce, display_name, public_key_hash,
challenge, solution

game.request.v1:
op, device_id, release_id, timestamp, nonce, game_id, build_family

game.status.v1:
op, device_id, release_id, timestamp, nonce, game_id

session.start.v1:
op, device_id, release_id, timestamp, nonce, game_id, build_family, capabilities

session.heartbeat.v1:
op, device_id, release_id, timestamp, nonce, session_id, game_id
```

Session Grants are ES256 JWS tokens with a 45-minute lifetime. The Mac client
refreshes every 30 minutes and caches its Keychain key reference in memory, so a
normal heartbeat does not re-read Keychain. The token embeds
`device_id`, `release_id`, `game_id`, `grant_id`, capabilities, build family, and
a unique session ID. The Mac client must verify the signature with the compiled
public JWK and require both the current game ID and current Release ID to equal
the token's values.

`devices.status` and `releases.status` can be changed from the admin page.
Blocking a device immediately rejects new signed requests; an active game
disconnects on the next heartbeat. Blocking a Release ID rejects every request
and heartbeat carrying that release. Unblocking restores existing grants rather
than deleting them.

A daily Cron Trigger runs `scheduled()` and removes at most:

- 500 sessions expired for more than 7 days;
- 2,000 request nonces past their 10-minute lifetime;
- 500 closed or long-expired activation requests after 30 days;
- 500 ordinary audit rows after 90 days;
- 500 security audit rows after 365 days.

The daily trigger is configured in `wrangler.toml` and does not delete active
grants, devices, releases or live sessions.

## Audit viewer

The admin page includes a paginated audit viewer with device/name/action/detail
search, exact action filtering, warning/info severity, a time range and a
24-hour warning summary. `GET /admin/api/audit` uses prepared filters and returns
the matching total plus action and severity counts.

Security-relevant rejected requests are recorded as `request.*` audit actions:

- invalid device signature
- reused signed-request nonce
- rate limit
- blocked device
- blocked release

To protect the free D1 write allowance, these rows are sampled at most once per
10 minutes for the same client, path, action and device inside a Worker isolate.
Other malformed or unknown-device traffic is not written to D1. Request security
events are retained for up to 365 days; ordinary audit events are cleaned after
90 days.

## Local checks

```bash
node --check src/index.js
node --test test/worker.test.mjs
npx wrangler deploy --dry-run --outdir /tmp/hermit-lan-auth-dryrun
```

The test creates two game grants for one device. It verifies that a Mario Kart
World session cannot start from another game's grant, that Splatoon Raiders stays
unauthorized until separately approved, and that revoking Mario Kart World does
not revoke Splatoon Raiders.
