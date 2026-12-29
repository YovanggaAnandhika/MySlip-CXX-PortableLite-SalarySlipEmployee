CREATE TABLE IF NOT EXISTS invoices_salaries (
    id TEXT PRIMARY KEY,
    corporation_id TEXT NOT NULL REFERENCES corporations(id) ON DELETE CASCADE,
    branch_id TEXT NOT NULL REFERENCES branches(id) ON DELETE CASCADE,
    batch_number TEXT NOT NULL,
    period_month INTEGER NOT NULL CHECK(period_month BETWEEN 1 AND 12),
    period_year INTEGER NOT NULL,
    period_label TEXT NOT NULL,
    source_filename TEXT DEFAULT '',
    total_employees INTEGER NOT NULL DEFAULT 0,
    total_gross REAL NOT NULL DEFAULT 0.0,
    total_deductions REAL NOT NULL DEFAULT 0.0,
    total_tax REAL NOT NULL DEFAULT 0.0,
    total_ppn REAL NOT NULL DEFAULT 0.0,
    total_take_home REAL NOT NULL DEFAULT 0.0,
    status TEXT NOT NULL DEFAULT 'DRAFT',
    created_by TEXT REFERENCES accounts(id) ON DELETE SET NULL,
    created_at TEXT NOT NULL DEFAULT (datetime('now')),
    updated_at TEXT NOT NULL DEFAULT (datetime('now')),
    UNIQUE(corporation_id, branch_id, batch_number)
);

CREATE INDEX IF NOT EXISTS idx_inv_sal_corp_branch ON invoices_salaries(corporation_id, branch_id);
