-- Sistema di Gestione delle Spese Personali e del Budget (SQLite)
-- Gli importi sono salvati in centesimi (INTEGER) per evitare errori di arrotondamento.

PRAGMA foreign_keys = ON;

BEGIN TRANSACTION;

-- ===== Creazione tabelle =====

CREATE TABLE categories (
    id    INTEGER PRIMARY KEY,
    name  TEXT NOT NULL COLLATE NOCASE UNIQUE
          CHECK (length(trim(name)) > 0 AND length(name) <= 50)
);

CREATE TABLE expenses (
    id            INTEGER PRIMARY KEY,
    expense_date  TEXT    NOT NULL
                  CHECK (expense_date IS date(expense_date, '+0 days')),
    amount_cents  INTEGER NOT NULL CHECK (amount_cents > 0),
    category_id   INTEGER NOT NULL,
    description   TEXT    NOT NULL DEFAULT '' CHECK (length(description) <= 200),
    FOREIGN KEY (category_id) REFERENCES categories (id) ON DELETE RESTRICT
);

CREATE TABLE budgets (
    id            INTEGER PRIMARY KEY,
    month         TEXT    NOT NULL
                  CHECK (month IS strftime('%Y-%m', month || '-01')),
    category_id   INTEGER NOT NULL,
    amount_cents  INTEGER NOT NULL CHECK (amount_cents > 0),
    UNIQUE (month, category_id),
    FOREIGN KEY (category_id) REFERENCES categories (id) ON DELETE RESTRICT
);

-- ===== Dati di esempio =====

INSERT INTO categories (id, name) VALUES
    (1, 'Alimentari'),
    (2, 'Trasporti'),
    (3, 'Svago');

INSERT INTO expenses (expense_date, amount_cents, category_id, description) VALUES
    ('2025-01-15',  2500, 1, 'Pranzo'),
    ('2025-01-18', 29500, 1, 'Spesa al supermercato'),
    ('2025-01-20',  7000, 2, 'Abbonamento treno'),
    ('2025-02-03',  5000, 2, 'Carburante'),
    ('2025-02-10',  3000, 3, 'Cinema');

INSERT INTO budgets (month, category_id, amount_cents) VALUES
    ('2025-01', 1, 30000),
    ('2025-01', 2, 10000),
    ('2025-02', 3,  5000);

COMMIT;
