INSERT OR IGNORE INTO game_catalog
    (game_id, game_name, edition, default_capabilities, enabled, created_at)
VALUES
    ('0100152000022000', 'Mario Kart 8 Deluxe', 'lan-v1',
     '["direct-lan","eglantine-room-v1"]', 1, unixepoch());
