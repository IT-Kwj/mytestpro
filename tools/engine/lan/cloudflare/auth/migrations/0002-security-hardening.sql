ALTER TABLE devices ADD COLUMN release_id TEXT;
ALTER TABLE sessions ADD COLUMN release_id TEXT;

CREATE TABLE IF NOT EXISTS releases (
    id TEXT PRIMARY KEY,
    status TEXT NOT NULL CHECK (status IN ('active', 'blocked')),
    created_at INTEGER NOT NULL,
    last_seen_at INTEGER
);

CREATE TABLE IF NOT EXISTS request_nonces (
    nonce_hash TEXT PRIMARY KEY,
    device_id TEXT NOT NULL,
    op TEXT NOT NULL,
    created_at INTEGER NOT NULL,
    expires_at INTEGER NOT NULL
);

CREATE INDEX IF NOT EXISTS request_nonces_expiry_idx
    ON request_nonces(expires_at);
CREATE INDEX IF NOT EXISTS devices_release_idx
    ON devices(release_id);
CREATE INDEX IF NOT EXISTS releases_status_idx
    ON releases(status);
