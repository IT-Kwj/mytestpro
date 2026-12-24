INSERT OR IGNORE INTO game_catalog
    (game_id, game_name, edition, default_capabilities, enabled, created_at)
VALUES
    ('0100C2500FC20000', 'Splatoon 3', 'lan-v1',
     '["direct-lan","eglantine-room-v1"]', 1, unixepoch());
