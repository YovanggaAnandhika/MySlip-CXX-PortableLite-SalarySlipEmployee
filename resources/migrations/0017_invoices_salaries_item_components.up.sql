CREATE TABLE IF NOT EXISTS invoices_salaries_item_components (
    id TEXT PRIMARY KEY,
    corporation_id TEXT NOT NULL REFERENCES corporations(id) ON DELETE CASCADE,
    branch_id TEXT NOT NULL REFERENCES branches(id) ON DELETE CASCADE,
    salary_item_id TEXT NOT NULL REFERENCES invoices_salaries_items(id) ON DELETE CASCADE,
    component_id TEXT REFERENCES salary_components(id) ON DELETE SET NULL,
    component_code TEXT NOT NULL,
    component_name TEXT NOT NULL,
    category TEXT NOT NULL CHECK(category IN ('EARNING', 'DEDUCTION', 'ATTENDANCE')),
    amount REAL NOT NULL DEFAULT 0.0,
    source_column_name TEXT DEFAULT '',
    created_at TEXT NOT NULL DEFAULT (datetime('now'))
);

CREATE INDEX IF NOT EXISTS idx_inv_sal_comp_item ON invoices_salaries_item_components(salary_item_id);
CREATE INDEX IF NOT EXISTS idx_inv_sal_comp_corp_branch ON invoices_salaries_item_components(corporation_id, branch_id);
