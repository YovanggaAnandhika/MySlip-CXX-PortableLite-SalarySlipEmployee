CREATE TABLE IF NOT EXISTS accounts_sessions (
    id TEXT PRIMARY KEY,
    corporation_id TEXT NOT NULL REFERENCES corporations(id) ON DELETE CASCADE,
    branch_id TEXT NOT NULL REFERENCES branches(id) ON DELETE CASCADE,
    account_id TEXT NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
    token_hash TEXT NOT NULL UNIQUE,
    terminal_id TEXT NOT NULL,
    device_label TEXT DEFAULT '',
    expires_at TEXT NOT NULL,
    last_verified_at TEXT,
    logout_at TEXT,
    revoked_at TEXT,
    created_at TEXT NOT NULL DEFAULT (datetime('now'))
);

CREATE INDEX IF NOT EXISTS idx_sessions_account ON accounts_sessions(account_id);
CREATE INDEX IF NOT EXISTS idx_sessions_corp_branch ON accounts_sessions(corporation_id, branch_id);
