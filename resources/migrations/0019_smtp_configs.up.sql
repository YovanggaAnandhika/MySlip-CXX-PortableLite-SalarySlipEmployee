CREATE TABLE IF NOT EXISTS smtp_configs (
    id TEXT PRIMARY KEY,
    corporation_id TEXT NOT NULL REFERENCES corporations(id) ON DELETE CASCADE,
    branch_id TEXT NOT NULL REFERENCES branches(id) ON DELETE CASCADE,
    name TEXT NOT NULL,
    host TEXT NOT NULL,
    port INTEGER NOT NULL DEFAULT 587,
    encryption TEXT NOT NULL DEFAULT 'STARTTLS' CHECK(encryption IN ('STARTTLS', 'SSL_TLS', 'NONE')),
    username TEXT DEFAULT '',
    password_encrypted TEXT DEFAULT '',
    from_name TEXT DEFAULT '',
    from_email TEXT NOT NULL,
    reply_to TEXT DEFAULT '',
    email_subject_template TEXT DEFAULT '',
    email_body_template TEXT DEFAULT '',
    is_default INTEGER NOT NULL DEFAULT 0,
    is_active INTEGER NOT NULL DEFAULT 1,
    created_at TEXT NOT NULL DEFAULT (datetime('now')),
    updated_at TEXT NOT NULL DEFAULT (datetime('now'))
);

CREATE INDEX IF NOT EXISTS idx_smtp_corp_branch ON smtp_configs(corporation_id, branch_id);
