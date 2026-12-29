CREATE TABLE IF NOT EXISTS csv_column_mappings (
    id TEXT PRIMARY KEY,
    corporation_id TEXT NOT NULL REFERENCES corporations(id) ON DELETE CASCADE,
    branch_id TEXT NOT NULL REFERENCES branches(id) ON DELETE CASCADE,
    profile_name TEXT NOT NULL DEFAULT 'Default',
    excel_column_header TEXT NOT NULL,
    target_type TEXT NOT NULL CHECK(target_type IN ('IDENTITY', 'COMPONENT', 'TAX', 'SUMMARY')),
    target_key TEXT NOT NULL,
    is_required INTEGER NOT NULL DEFAULT 0,
    is_active INTEGER NOT NULL DEFAULT 1,
    sort_order INTEGER NOT NULL DEFAULT 0,
    created_at TEXT NOT NULL DEFAULT (datetime('now')),
    updated_at TEXT NOT NULL DEFAULT (datetime('now')),
    UNIQUE(corporation_id, branch_id, profile_name, excel_column_header)
);

CREATE INDEX IF NOT EXISTS idx_csv_map_corp_branch ON csv_column_mappings(corporation_id, branch_id);
