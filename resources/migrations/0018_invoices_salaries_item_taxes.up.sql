CREATE TABLE IF NOT EXISTS invoices_salaries_item_taxes (
    id TEXT PRIMARY KEY,
    corporation_id TEXT NOT NULL REFERENCES corporations(id) ON DELETE CASCADE,
    branch_id TEXT NOT NULL REFERENCES branches(id) ON DELETE CASCADE,
    salary_item_id TEXT NOT NULL REFERENCES invoices_salaries_items(id) ON DELETE CASCADE,
    tax_config_id TEXT REFERENCES tax_configs(id) ON DELETE SET NULL,
    tax_code TEXT NOT NULL,
    tax_name TEXT NOT NULL,
    tax_rate REAL NOT NULL DEFAULT 0.0,
    tax_base_amount REAL NOT NULL DEFAULT 0.0,
    tax_amount REAL NOT NULL DEFAULT 0.0,
    source_column_name TEXT DEFAULT '',
    created_at TEXT NOT NULL DEFAULT (datetime('now'))
);

CREATE INDEX IF NOT EXISTS idx_inv_sal_tax_item ON invoices_salaries_item_taxes(salary_item_id);
CREATE INDEX IF NOT EXISTS idx_inv_sal_tax_corp_branch ON invoices_salaries_item_taxes(corporation_id, branch_id);
