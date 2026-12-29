CREATE TABLE IF NOT EXISTS sync_outbox (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    table_name TEXT NOT NULL,
    record_id TEXT NOT NULL,
    op TEXT NOT NULL CHECK(op IN ('UPSERT', 'DELETE')),
    payload_json TEXT NOT NULL DEFAULT '{}',
    status TEXT NOT NULL DEFAULT 'PENDING' CHECK(status IN ('PENDING', 'SYNCED', 'FAILED')),
    retry_count INTEGER NOT NULL DEFAULT 0,
    last_error TEXT NOT NULL DEFAULT '',
    created_at TEXT NOT NULL DEFAULT (datetime('now')),
    synced_at TEXT
);
CREATE INDEX IF NOT EXISTS idx_sync_outbox_status_id ON sync_outbox(status, id);

CREATE TRIGGER IF NOT EXISTS trg_sync_del_corporations AFTER DELETE ON corporations BEGIN
    INSERT INTO sync_outbox(table_name, record_id, op, payload_json) VALUES('corporations', OLD.id, 'DELETE', '{}');
END;
CREATE TRIGGER IF NOT EXISTS trg_sync_del_branches AFTER DELETE ON branches BEGIN
    INSERT INTO sync_outbox(table_name, record_id, op, payload_json) VALUES('branches', OLD.id, 'DELETE', '{}');
END;
CREATE TRIGGER IF NOT EXISTS trg_sync_del_accounts_departments AFTER DELETE ON accounts_departments BEGIN
    INSERT INTO sync_outbox(table_name, record_id, op, payload_json) VALUES('accounts_departments', OLD.id, 'DELETE', '{}');
END;
CREATE TRIGGER IF NOT EXISTS trg_sync_del_accounts_divisions AFTER DELETE ON accounts_divisions BEGIN
    INSERT INTO sync_outbox(table_name, record_id, op, payload_json) VALUES('accounts_divisions', OLD.id, 'DELETE', '{}');
END;
CREATE TRIGGER IF NOT EXISTS trg_sync_del_accounts_job_titles AFTER DELETE ON accounts_job_titles BEGIN
    INSERT INTO sync_outbox(table_name, record_id, op, payload_json) VALUES('accounts_job_titles', OLD.id, 'DELETE', '{}');
END;
CREATE TRIGGER IF NOT EXISTS trg_sync_del_accounts AFTER DELETE ON accounts BEGIN
    INSERT INTO sync_outbox(table_name, record_id, op, payload_json) VALUES('accounts', OLD.id, 'DELETE', '{}');
END;
CREATE TRIGGER IF NOT EXISTS trg_sync_del_accounts_permissions_role AFTER DELETE ON accounts_permissions_role BEGIN
    INSERT INTO sync_outbox(table_name, record_id, op, payload_json) VALUES('accounts_permissions_role', OLD.id, 'DELETE', '{}');
END;
CREATE TRIGGER IF NOT EXISTS trg_sync_del_accounts_role AFTER DELETE ON accounts_role BEGIN
    INSERT INTO sync_outbox(table_name, record_id, op, payload_json) VALUES('accounts_role', OLD.account_id || '_' || OLD.role_id, 'DELETE', '{}');
END;
CREATE TRIGGER IF NOT EXISTS trg_sync_del_accounts_role_permissions AFTER DELETE ON accounts_role_permissions BEGIN
    INSERT INTO sync_outbox(table_name, record_id, op, payload_json) VALUES('accounts_role_permissions', OLD.role_id || '_' || OLD.permission_id, 'DELETE', '{}');
END;
CREATE TRIGGER IF NOT EXISTS trg_sync_del_accounts_permissions_lists AFTER DELETE ON accounts_permissions_lists BEGIN
    INSERT INTO sync_outbox(table_name, record_id, op, payload_json) VALUES('accounts_permissions_lists', OLD.id, 'DELETE', '{}');
END;
CREATE TRIGGER IF NOT EXISTS trg_sync_del_accounts_sessions AFTER DELETE ON accounts_sessions BEGIN
    INSERT INTO sync_outbox(table_name, record_id, op, payload_json) VALUES('accounts_sessions', OLD.id, 'DELETE', '{}');
END;
CREATE TRIGGER IF NOT EXISTS trg_sync_del_salary_components AFTER DELETE ON salary_components BEGIN
    INSERT INTO sync_outbox(table_name, record_id, op, payload_json) VALUES('salary_components', OLD.id, 'DELETE', '{}');
END;
CREATE TRIGGER IF NOT EXISTS trg_sync_del_tax_configs AFTER DELETE ON tax_configs BEGIN
    INSERT INTO sync_outbox(table_name, record_id, op, payload_json) VALUES('tax_configs', OLD.id, 'DELETE', '{}');
END;
CREATE TRIGGER IF NOT EXISTS trg_sync_del_csv_column_mappings AFTER DELETE ON csv_column_mappings BEGIN
    INSERT INTO sync_outbox(table_name, record_id, op, payload_json) VALUES('csv_column_mappings', OLD.id, 'DELETE', '{}');
END;
CREATE TRIGGER IF NOT EXISTS trg_sync_del_invoices_salaries AFTER DELETE ON invoices_salaries BEGIN
    INSERT INTO sync_outbox(table_name, record_id, op, payload_json) VALUES('invoices_salaries', OLD.id, 'DELETE', '{}');
END;
CREATE TRIGGER IF NOT EXISTS trg_sync_del_invoices_salaries_items AFTER DELETE ON invoices_salaries_items BEGIN
    INSERT INTO sync_outbox(table_name, record_id, op, payload_json) VALUES('invoices_salaries_items', OLD.id, 'DELETE', '{}');
END;
CREATE TRIGGER IF NOT EXISTS trg_sync_del_invoices_salaries_item_components AFTER DELETE ON invoices_salaries_item_components BEGIN
    INSERT INTO sync_outbox(table_name, record_id, op, payload_json) VALUES('invoices_salaries_item_components', OLD.id, 'DELETE', '{}');
END;
CREATE TRIGGER IF NOT EXISTS trg_sync_del_invoices_salaries_item_taxes AFTER DELETE ON invoices_salaries_item_taxes BEGIN
    INSERT INTO sync_outbox(table_name, record_id, op, payload_json) VALUES('invoices_salaries_item_taxes', OLD.id, 'DELETE', '{}');
END;
CREATE TRIGGER IF NOT EXISTS trg_sync_del_smtp_configs AFTER DELETE ON smtp_configs BEGIN
    INSERT INTO sync_outbox(table_name, record_id, op, payload_json) VALUES('smtp_configs', OLD.id, 'DELETE', '{}');
END;
CREATE TRIGGER IF NOT EXISTS trg_sync_del_app_settings AFTER DELETE ON app_settings BEGIN
    INSERT INTO sync_outbox(table_name, record_id, op, payload_json) VALUES('app_settings', OLD.key, 'DELETE', '{}');
END;
