CREATE TABLE IF NOT EXISTS invoices_salaries_items (
    id TEXT PRIMARY KEY,
    corporation_id TEXT NOT NULL REFERENCES corporations(id) ON DELETE CASCADE,
    branch_id TEXT NOT NULL REFERENCES branches(id) ON DELETE CASCADE,
    invoice_salary_id TEXT NOT NULL REFERENCES invoices_salaries(id) ON DELETE CASCADE,
    account_id TEXT REFERENCES accounts(id) ON DELETE SET NULL,
    row_no INTEGER NOT NULL DEFAULT 0,
    employee_code TEXT NOT NULL,
    employee_name TEXT NOT NULL,
    employee_email TEXT DEFAULT '',
    birth_date TEXT DEFAULT '',
    division_name TEXT DEFAULT '',
    attendance_days REAL NOT NULL DEFAULT 0.0,
    gross_total REAL NOT NULL DEFAULT 0.0,
    deduction_total REAL NOT NULL DEFAULT 0.0,
    tax_total REAL NOT NULL DEFAULT 0.0,
    ppn_total REAL NOT NULL DEFAULT 0.0,
    take_home_pay REAL NOT NULL DEFAULT 0.0,
    email_status TEXT NOT NULL DEFAULT 'PENDING',
    email_sent_at TEXT DEFAULT '',
    email_error TEXT DEFAULT '',
    pdf_downloaded_at TEXT DEFAULT '',
    created_at TEXT NOT NULL DEFAULT (datetime('now')),
    updated_at TEXT NOT NULL DEFAULT (datetime('now'))
);

CREATE INDEX IF NOT EXISTS idx_inv_sal_items_batch ON invoices_salaries_items(invoice_salary_id);
CREATE INDEX IF NOT EXISTS idx_inv_sal_items_corp_branch ON invoices_salaries_items(corporation_id, branch_id);
