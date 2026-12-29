ALTER TABLE app_settings ADD COLUMN corporation_id TEXT REFERENCES corporations(id) ON DELETE CASCADE;
ALTER TABLE app_settings ADD COLUMN branch_id TEXT REFERENCES branches(id) ON DELETE CASCADE;

CREATE INDEX IF NOT EXISTS idx_app_settings_corp_branch ON app_settings(corporation_id, branch_id);
CREATE INDEX IF NOT EXISTS idx_perm_role_corp_branch ON accounts_permissions_role(corporation_id, branch_id);
CREATE INDEX IF NOT EXISTS idx_acc_role_corp_branch ON accounts_role(corporation_id, branch_id);
CREATE INDEX IF NOT EXISTS idx_perm_lists_corp_branch ON accounts_permissions_lists(corporation_id, branch_id);
CREATE INDEX IF NOT EXISTS idx_role_perm_corp_branch ON accounts_role_permissions(corporation_id, branch_id);
CREATE INDEX IF NOT EXISTS idx_sessions_corp_branch ON accounts_sessions(corporation_id, branch_id);
CREATE INDEX IF NOT EXISTS idx_inv_sal_items_corp_branch ON invoices_salaries_items(corporation_id, branch_id);
CREATE INDEX IF NOT EXISTS idx_inv_sal_comp_corp_branch ON invoices_salaries_item_components(corporation_id, branch_id);
CREATE INDEX IF NOT EXISTS idx_inv_sal_tax_corp_branch ON invoices_salaries_item_taxes(corporation_id, branch_id);
