CREATE INDEX IF NOT EXISTS audit_time_idx
    ON audit_log(created_at);
CREATE INDEX IF NOT EXISTS audit_action_time_idx
    ON audit_log(action, created_at);
