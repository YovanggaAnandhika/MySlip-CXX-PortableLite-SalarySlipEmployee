CREATE TABLE IF NOT EXISTS tax_configs (
    id TEXT PRIMARY KEY,
    corporation_id TEXT NOT NULL REFERENCES corporations(id) ON DELETE CASCADE,
    branch_id TEXT NOT NULL REFERENCES branches(id) ON DELETE CASCADE,
    code TEXT NOT NULL,
    name TEXT NOT NULL,
    tax_type TEXT NOT NULL CHECK(tax_type IN ('PERCENTAGE', 'FIXED', 'PROGRESSIVE')),
    rate REAL NOT NULL DEFAULT 0.0,
    is_deduction_from_thp INTEGER NOT NULL DEFAULT 1,
    is_default_active INTEGER NOT NULL DEFAULT 1,
    description TEXT DEFAULT '',
    created_at TEXT NOT NULL DEFAULT (datetime('now')),
    updated_at TEXT NOT NULL DEFAULT (datetime('now')),
    UNIQUE(corporation_id, branch_id, code)
);

CREATE INDEX IF NOT EXISTS idx_tax_cfg_corp_branch ON tax_configs(corporation_id, branch_id);
