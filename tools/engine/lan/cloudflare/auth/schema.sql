PRAGMA foreign_keys = ON;

CREATE TABLE IF NOT EXISTS game_catalog (
    game_id TEXT PRIMARY KEY,
    game_name TEXT NOT NULL,
    edition TEXT NOT NULL,
    default_capabilities TEXT NOT NULL,
    enabled INTEGER NOT NULL DEFAULT 0,
    created_at INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS releases (
    id TEXT PRIMARY KEY,
    status TEXT NOT NULL CHECK (status IN ('active', 'blocked')),
    created_at INTEGER NOT NULL,
    last_seen_at INTEGER
);

CREATE TABLE IF NOT EXISTS devices (
    id TEXT PRIMARY KEY,
    display_name TEXT NOT NULL,
    public_key TEXT NOT NULL UNIQUE,
    public_key_hash TEXT NOT NULL UNIQUE,
    status TEXT NOT NULL CHECK (status IN ('active', 'blocked')),
    created_at INTEGER NOT NULL,
    last_seen_at INTEGER,
    release_id TEXT REFERENCES releases(id)
);

CREATE TABLE IF NOT EXISTS game_grants (
    id TEXT PRIMARY KEY,
    device_id TEXT NOT NULL REFERENCES devices(id),
    game_id TEXT NOT NULL REFERENCES game_catalog(game_id),
    game_name TEXT NOT NULL,
    edition TEXT NOT NULL,
    build_family TEXT NOT NULL,
    capabilities TEXT NOT NULL,
    status TEXT NOT NULL
        CHECK (status IN ('pending', 'active', 'rejected', 'revoked')),
    requested_at INTEGER NOT NULL,
    approved_at INTEGER,
    rejected_at INTEGER,
    revoked_at INTEGER,
    UNIQUE (device_id, game_id, edition)
);

CREATE TABLE IF NOT EXISTS activation_requests (
    id TEXT PRIMARY KEY,
    grant_id TEXT NOT NULL REFERENCES game_grants(id),
    device_id TEXT NOT NULL REFERENCES devices(id),
    game_id TEXT NOT NULL REFERENCES game_catalog(game_id),
    game_name TEXT NOT NULL,
    edition TEXT NOT NULL,
    build_family TEXT NOT NULL,
    capabilities TEXT NOT NULL,
    request_code TEXT NOT NULL UNIQUE,
    signature TEXT NOT NULL,
    created_at INTEGER NOT NULL,
    expires_at INTEGER NOT NULL,
    status TEXT NOT NULL
        CHECK (status IN ('pending', 'approved', 'rejected', 'expired'))
);

CREATE TABLE IF NOT EXISTS sessions (
    id TEXT PRIMARY KEY,
    grant_id TEXT NOT NULL REFERENCES game_grants(id),
    device_id TEXT NOT NULL REFERENCES devices(id),
    game_id TEXT NOT NULL REFERENCES game_catalog(game_id),
    nonce TEXT NOT NULL UNIQUE,
    issued_at INTEGER NOT NULL,
    expires_at INTEGER NOT NULL,
    revoked_at INTEGER,
    release_id TEXT REFERENCES releases(id)
);

CREATE TABLE IF NOT EXISTS request_nonces (
    nonce_hash TEXT PRIMARY KEY,
    device_id TEXT NOT NULL,
    op TEXT NOT NULL,
    created_at INTEGER NOT NULL,
    expires_at INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS audit_log (
    id TEXT PRIMARY KEY,
    device_id TEXT,
    game_id TEXT,
    action TEXT NOT NULL,
    detail TEXT,
    created_at INTEGER NOT NULL
);

CREATE INDEX IF NOT EXISTS game_grants_device_game_idx
    ON game_grants(device_id, game_id);
CREATE INDEX IF NOT EXISTS game_grants_status_idx
    ON game_grants(game_id, status);
CREATE INDEX IF NOT EXISTS requests_status_idx
    ON activation_requests(game_id, status, expires_at);
CREATE INDEX IF NOT EXISTS sessions_expiry_idx
    ON sessions(game_id, expires_at);
CREATE INDEX IF NOT EXISTS audit_game_time_idx
    ON audit_log(game_id, created_at);
CREATE INDEX IF NOT EXISTS audit_device_action_time_idx
    ON audit_log(device_id, action, created_at);
CREATE INDEX IF NOT EXISTS audit_time_idx
    ON audit_log(created_at);
CREATE INDEX IF NOT EXISTS audit_action_time_idx
    ON audit_log(action, created_at);
CREATE INDEX IF NOT EXISTS request_nonces_expiry_idx
    ON request_nonces(expires_at);
CREATE INDEX IF NOT EXISTS devices_release_idx
    ON devices(release_id);
CREATE INDEX IF NOT EXISTS releases_status_idx
    ON releases(status);

INSERT OR IGNORE INTO game_catalog
    (game_id, game_name, edition, default_capabilities, enabled, created_at)
VALUES
    ('0400C3F00006E000', 'Mario Kart World', 'lan-v1',
     '["direct-lan","eglantine-room-v1","nextendo-v1"]', 1, unixepoch()),
    ('0400380020056000', 'Splatoon Raiders', 'lan-v1',
     '["direct-lan","eglantine-room-v1"]', 1, unixepoch()),
    ('01006A800016E000', 'Super Smash Bros. Ultimate', 'lan-v1',
     '["direct-lan","eglantine-room-v1"]', 1, unixepoch()),
    ('0100559011740000', 'Monster Hunter Rise', 'lan-v1',
     '["direct-lan","eglantine-room-v1"]', 1, unixepoch()),
    ('0100B04011742000', 'Monster Hunter Rise', 'lan-v1',
     '["direct-lan","eglantine-room-v1"]', 1, unixepoch()),
    ('0100C2500FC20000', 'Splatoon 3', 'lan-v1',
     '["direct-lan","eglantine-room-v1"]', 1, unixepoch()),
    ('0100152000022000', 'Mario Kart 8 Deluxe', 'lan-v1',
     '["direct-lan","eglantine-room-v1"]', 1, unixepoch());
