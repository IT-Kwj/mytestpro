INSERT OR IGNORE INTO game_catalog
    (game_id, game_name, edition, default_capabilities, enabled, created_at)
VALUES
    ('0100559011740000', 'Monster Hunter Rise', 'lan-v1',
     '["direct-lan","eglantine-room-v1"]', 1, unixepoch()),
    ('0100B04011742000', 'Monster Hunter Rise', 'lan-v1',
     '["direct-lan","eglantine-room-v1"]', 1, unixepoch());
