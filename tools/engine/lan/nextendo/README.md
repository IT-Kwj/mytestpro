# Nextendo development harness

This directory is isolated from the three existing LAN modes.

## Contract server

`fake_server.py` implements the Nextendo account routes used by
`dm_nextendo_auth.m`, plus the network and online-status routes:

- `/api/oauth/authorize`
- `/api/oauth/token`
- `/api/oauth/userinfo`
- `/api/nex-token`
- `/api/developers/network-config`
- `/api/online-status`
- `/api/oauth/revoke`

Run it on loopback:

```bash
python3 fake_server.py --print-port
```

The fake tokens and certificate are development data only. They are not
accepted by Nextendo Network.

## TCP/TLS probe

After obtaining or generating a CA file:

```bash
python3 probe.py --host nex.nextendo.network --ca nextendo-ca.pem
```

The probe checks TCP, TLS, the CA chain and the host name. It does not send a
game account token and does not start Mario Kart World.
Without `--ca`, it uses the macOS/system trust store, which is useful for a
public endpoint check before Nextendo supplies its pinned CA.

## Tests

```bash
python3 -m unittest -v test_fake_server.py test_probe.py
```

## Development app

The Nextendo development app is kept outside `/Applications`. Launch it with
an isolated save and `DM_NEXTENDO_TRACE=1`:

```bash
python3 tools/engine/lan/nextendo/run_dev.py
```

The first run clones the formal app's save into
`work/nextendo-dev/root/save`. The formal save and app are not modified.
Pass `--fresh-save` for a new save.
