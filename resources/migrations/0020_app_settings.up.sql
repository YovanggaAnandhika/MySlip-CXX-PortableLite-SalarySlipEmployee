CREATE TABLE IF NOT EXISTS app_settings (
    key TEXT PRIMARY KEY,
    corporation_id TEXT REFERENCES corporations(id) ON DELETE CASCADE,
    branch_id TEXT REFERENCES branches(id) ON DELETE CASCADE,
    value TEXT NOT NULL DEFAULT '',
    updated_at TEXT NOT NULL DEFAULT (datetime('now'))
);

CREATE INDEX IF NOT EXISTS idx_app_settings_corp_branch ON app_settings(corporation_id, branch_id);
