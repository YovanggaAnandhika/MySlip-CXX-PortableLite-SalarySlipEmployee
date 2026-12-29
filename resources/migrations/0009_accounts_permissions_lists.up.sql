CREATE TABLE IF NOT EXISTS accounts_permissions_lists (
    id TEXT PRIMARY KEY,
    corporation_id TEXT NOT NULL REFERENCES corporations(id) ON DELETE CASCADE,
    branch_id TEXT NOT NULL REFERENCES branches(id) ON DELETE CASCADE,
    group_code TEXT NOT NULL,
    code TEXT NOT NULL,
    name TEXT NOT NULL,
    description TEXT DEFAULT '',
    created_at TEXT NOT NULL DEFAULT (datetime('now')),
    UNIQUE(corporation_id, branch_id, code)
);

CREATE INDEX IF NOT EXISTS idx_perm_lists_corp_branch ON accounts_permissions_lists(corporation_id, branch_id);
