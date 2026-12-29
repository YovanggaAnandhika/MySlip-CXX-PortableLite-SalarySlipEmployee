CREATE TABLE IF NOT EXISTS branches (
    id TEXT PRIMARY KEY,
    corporation_id TEXT NOT NULL REFERENCES corporations(id) ON DELETE CASCADE,
    code TEXT NOT NULL,
    name TEXT NOT NULL,
    address TEXT DEFAULT '',
    phone TEXT DEFAULT '',
    email TEXT DEFAULT '',
    is_head_office INTEGER NOT NULL DEFAULT 0,
    is_active INTEGER NOT NULL DEFAULT 1,
    created_at TEXT NOT NULL DEFAULT (datetime('now')),
    updated_at TEXT NOT NULL DEFAULT (datetime('now')),
    UNIQUE(corporation_id, code)
);

CREATE INDEX IF NOT EXISTS idx_branches_corp ON branches(corporation_id);
