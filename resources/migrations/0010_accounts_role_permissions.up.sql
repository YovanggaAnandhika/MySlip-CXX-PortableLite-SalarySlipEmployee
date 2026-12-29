CREATE TABLE IF NOT EXISTS accounts_role_permissions (
    role_id TEXT NOT NULL REFERENCES accounts_permissions_role(id) ON DELETE CASCADE,
    permission_id TEXT NOT NULL REFERENCES accounts_permissions_lists(id) ON DELETE CASCADE,
    corporation_id TEXT NOT NULL REFERENCES corporations(id) ON DELETE CASCADE,
    branch_id TEXT NOT NULL REFERENCES branches(id) ON DELETE CASCADE,
    created_at TEXT NOT NULL DEFAULT (datetime('now')),
    PRIMARY KEY (role_id, permission_id)
);

CREATE INDEX IF NOT EXISTS idx_role_perm_corp_branch ON accounts_role_permissions(corporation_id, branch_id);
