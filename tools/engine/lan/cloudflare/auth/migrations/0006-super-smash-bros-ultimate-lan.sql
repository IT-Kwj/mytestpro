INSERT OR IGNORE INTO game_catalog
    (game_id, game_name, edition, default_capabilities, enabled, created_at)
VALUES
    ('01006A800016E000', 'Super Smash Bros. Ultimate', 'lan-v1',
     '["direct-lan","eglantine-room-v1"]', 1, unixepoch());
