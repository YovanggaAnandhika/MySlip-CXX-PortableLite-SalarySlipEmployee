CREATE TABLE IF NOT EXISTS accounts (
    id TEXT PRIMARY KEY,
    corporation_id TEXT NOT NULL REFERENCES corporations(id) ON DELETE CASCADE,
    branch_id TEXT NOT NULL REFERENCES branches(id) ON DELETE CASCADE,
    department_id TEXT REFERENCES accounts_departments(id) ON DELETE SET NULL,
    division_id TEXT REFERENCES accounts_divisions(id) ON DELETE SET NULL,
    job_title_id TEXT REFERENCES accounts_job_titles(id) ON DELETE SET NULL,
    employee_code TEXT NOT NULL,
    username TEXT NOT NULL UNIQUE,
    full_name TEXT NOT NULL,
    email TEXT DEFAULT '',
    birth_date TEXT DEFAULT '',
    password_hash TEXT NOT NULL,
    is_active INTEGER NOT NULL DEFAULT 1,
    created_at TEXT NOT NULL DEFAULT (datetime('now')),
    updated_at TEXT NOT NULL DEFAULT (datetime('now')),
    UNIQUE(corporation_id, employee_code)
);

CREATE INDEX IF NOT EXISTS idx_accounts_corp_branch ON accounts(corporation_id, branch_id);
CREATE INDEX IF NOT EXISTS idx_accounts_emp_code ON accounts(employee_code);
