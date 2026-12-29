CREATE TABLE IF NOT EXISTS accounts_role (
    account_id TEXT NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
    role_id TEXT NOT NULL REFERENCES accounts_permissions_role(id) ON DELETE CASCADE,
    corporation_id TEXT NOT NULL REFERENCES corporations(id) ON DELETE CASCADE,
    branch_id TEXT NOT NULL REFERENCES branches(id) ON DELETE CASCADE,
    created_at TEXT NOT NULL DEFAULT (datetime('now')),
    PRIMARY KEY (account_id, role_id)
);

CREATE INDEX IF NOT EXISTS idx_acc_role_corp_branch ON accounts_role(corporation_id, branch_id);
