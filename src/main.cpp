// Sistema di Gestione delle Spese Personali e del Budget
// C++17 + SQLite

#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <sqlite3.h>

#ifdef _WIN32
#include <windows.h>
#endif

using namespace std;

const char* DB_FILE = "expenses.db";
const char* SQL_FILE = "sql/database.sql";

// ---------- Accesso al database ----------

// Query preparata: i valori dell'utente sono passati come parametri,
// mai concatenati nel testo SQL (protezione da SQL injection).
class Statement {
public:
    Statement(sqlite3* db, const char* sql) {
        if (sqlite3_prepare_v2(db, sql, -1, &stmt_, nullptr) != SQLITE_OK) {
            cerr << "Errore SQL: " << sqlite3_errmsg(db) << endl;
            exit(1);
        }
    }
    ~Statement() { sqlite3_finalize(stmt_); }
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;

    void bind(int i, const string& v) { sqlite3_bind_text(stmt_, i, v.c_str(), -1, SQLITE_TRANSIENT); }
    void bind(int i, long long v) { sqlite3_bind_int64(stmt_, i, v); }
    int step() { return sqlite3_step(stmt_); }
    long long integer(int col) { return sqlite3_column_int64(stmt_, col); }
    bool isNull(int col) { return sqlite3_column_type(stmt_, col) == SQLITE_NULL; }
    string text(int col) {
        const unsigned char* t = sqlite3_column_text(stmt_, col);
        return t ? reinterpret_cast<const char*>(t) : "";
    }

private:
    sqlite3_stmt* stmt_ = nullptr;
};

bool execute(sqlite3* db, const string& sql) {
    char* error = nullptr;
    if (sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &error) != SQLITE_OK) {
        cerr << "Errore SQL: " << (error ? error : "sconosciuto") << endl;
        sqlite3_free(error);
        return false;
    }
    return true;
}

// Al primo avvio crea tabelle e dati di esempio eseguendo lo script SQL.
bool initDatabase(sqlite3* db) {
    if (!execute(db, "PRAGMA foreign_keys = ON;")) return false;

    Statement check(db, "SELECT 1 FROM sqlite_master WHERE type='table' AND name='categories';");
    int rc = check.step();
    if (rc == SQLITE_ROW) return true;
    if (rc != SQLITE_DONE) {
        cerr << "Errore: database non leggibile (" << sqlite3_errmsg(db) << ")." << endl;
        return false;
    }

    ifstream file(SQL_FILE);
    if (!file) {
        cerr << "Errore: file " << SQL_FILE << " non trovato. Avviare il programma dalla cartella del progetto." << endl;
        return false;
    }
    stringstream script;
    script << file.rdbuf();
    return execute(db, script.str());
}

// Restituisce l'id della categoria, -1 se non esiste.
long long findCategory(sqlite3* db, const string& name) {
    Statement s(db, "SELECT id FROM categories WHERE name = ?;");
    s.bind(1, name);
    return s.step() == SQLITE_ROW ? s.integer(0) : -1;
}

// ---------- Input e validazione ----------

string trim(const string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == string::npos) return "";
    return s.substr(start, s.find_last_not_of(" \t\r\n") - start + 1);
}

string readLine(const string& prompt) {
    cout << prompt;
    string line;
    if (!getline(cin, line)) {   // input chiuso: uscita ordinata
        cout << endl;
        exit(0);
    }
    return trim(line);
}

int readChoice() {
    string s = readLine("Inserisci la tua scelta: ");
    if (s.size() == 1 && isdigit(static_cast<unsigned char>(s[0]))) return s[0] - '0';
    return -1;
}

bool allDigits(const string& s) {
    if (s.empty()) return false;
    for (char c : s)
        if (!isdigit(static_cast<unsigned char>(c))) return false;
    return true;
}

// Converte "12", "12.5" o "12,50" in centesimi. false se il formato non e' valido.
bool parseAmount(string s, long long& cents) {
    bool negative = !s.empty() && s[0] == '-';
    if (negative) s.erase(0, 1);
    for (char& c : s)
        if (c == ',') c = '.';

    size_t dot = s.find('.');
    string units = s.substr(0, dot);
    string decimals = dot == string::npos ? "00" : s.substr(dot + 1);
    if (decimals.size() == 1) decimals += "0";
    if (!allDigits(units) || units.size() > 9 || !allDigits(decimals) || decimals.size() != 2) return false;

    cents = stoll(units) * 100 + stoll(decimals);
    if (negative) cents = -cents;
    return true;
}

// Data YYYY-MM-DD realmente esistente (anni bisestili inclusi).
bool isValidDate(const string& d) {
    if (d.size() != 10 || d[4] != '-' || d[7] != '-') return false;
    if (!allDigits(d.substr(0, 4)) || !allDigits(d.substr(5, 2)) || !allDigits(d.substr(8, 2))) return false;

    int year = stoi(d.substr(0, 4));
    int month = stoi(d.substr(5, 2));
    int day = stoi(d.substr(8, 2));
    if (year < 1900 || month < 1 || month > 12 || day < 1) return false;

    int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    if (leap) days[1] = 29;
    return day <= days[month - 1];
}

bool isValidMonth(const string& m) {
    return m.size() == 7 && isValidDate(m + "-01");
}

string money(long long cents) {
    ostringstream out;
    if (cents < 0) {
        out << '-';
        cents = -cents;
    }
    out << cents / 100 << '.' << setw(2) << setfill('0') << cents % 100;
    return out.str();
}

// ---------- Modulo 1: categorie ----------

void manageCategories(sqlite3* db) {
    string name = readLine("Nome della categoria: ");
    if (name.empty()) {
        cout << "Errore: il nome non può essere vuoto." << endl;
        return;
    }
    if (name.size() > 50) {
        cout << "Errore: il nome può avere al massimo 50 caratteri." << endl;
        return;
    }
    if (findCategory(db, name) != -1) {
        cout << "La categoria esiste già." << endl;
        return;
    }
    Statement s(db, "INSERT INTO categories (name) VALUES (?);");
    s.bind(1, name);
    if (s.step() == SQLITE_DONE)
        cout << "Categoria inserita correttamente." << endl;
    else
        cout << "Errore: inserimento non riuscito (" << sqlite3_errmsg(db) << ")." << endl;
}

// ---------- Modulo 2: spese ----------

void addExpense(sqlite3* db) {
    string date = readLine("Data (YYYY-MM-DD): ");
    string amount = readLine("Importo: ");
    string category = readLine("Nome della categoria: ");
    string description = readLine("Descrizione (facoltativa): ");

    long long cents = 0;
    if (!isValidDate(date)) {
        cout << "Errore: data non valida." << endl;
        return;
    }
    if (!parseAmount(amount, cents)) {
        cout << "Errore: importo non valido." << endl;
        return;
    }
    if (cents <= 0) {
        cout << "Errore: l'importo deve essere maggiore di zero." << endl;
        return;
    }
    long long categoryId = findCategory(db, category);
    if (categoryId == -1) {
        cout << "Errore: la categoria non esiste." << endl;
        return;
    }
    if (description.size() > 200) {
        cout << "Errore: la descrizione può avere al massimo 200 caratteri." << endl;
        return;
    }

    Statement s(db, "INSERT INTO expenses (expense_date, amount_cents, category_id, description) VALUES (?, ?, ?, ?);");
    s.bind(1, date);
    s.bind(2, cents);
    s.bind(3, categoryId);
    s.bind(4, description);
    if (s.step() == SQLITE_DONE)
        cout << "Spesa inserita correttamente." << endl;
    else
        cout << "Errore: inserimento non riuscito (" << sqlite3_errmsg(db) << ")." << endl;
}

// ---------- Modulo 3: budget ----------

void setBudget(sqlite3* db) {
    string month = readLine("Mese (YYYY-MM): ");
    string category = readLine("Nome della categoria: ");
    string amount = readLine("Importo del budget: ");

    long long cents = 0;
    if (!isValidMonth(month)) {
        cout << "Errore: mese non valido." << endl;
        return;
    }
    if (!parseAmount(amount, cents)) {
        cout << "Errore: importo non valido." << endl;
        return;
    }
    if (cents <= 0) {
        cout << "Errore: il budget deve essere maggiore di zero." << endl;
        return;
    }
    long long categoryId = findCategory(db, category);
    if (categoryId == -1) {
        cout << "Errore: la categoria non esiste." << endl;
        return;
    }

    // Inserisce o aggiorna il budget della coppia (mese, categoria)
    Statement s(db,
        "INSERT INTO budgets (month, category_id, amount_cents) VALUES (?, ?, ?) "
        "ON CONFLICT (month, category_id) DO UPDATE SET amount_cents = excluded.amount_cents;");
    s.bind(1, month);
    s.bind(2, categoryId);
    s.bind(3, cents);
    if (s.step() == SQLITE_DONE)
        cout << "Budget mensile salvato correttamente." << endl;
    else
        cout << "Errore: salvataggio non riuscito (" << sqlite3_errmsg(db) << ")." << endl;
}

// ---------- Modulo 4: report ----------

void reportByCategory(sqlite3* db) {
    Statement s(db,
        "SELECT c.name, COALESCE(SUM(e.amount_cents), 0) "
        "FROM categories c LEFT JOIN expenses e ON e.category_id = c.id "
        "GROUP BY c.id, c.name ORDER BY c.name;");

    cout << "\nCategoria.............Totale Speso" << endl;
    long long total = 0;
    while (s.step() == SQLITE_ROW) {
        cout << left << setfill('.') << setw(22) << s.text(0) << money(s.integer(1)) << setfill(' ') << endl;
        total += s.integer(1);
    }
    cout << left << setfill('.') << setw(22) << "TOTALE" << money(total) << setfill(' ') << endl;
}

void reportBudget(sqlite3* db) {
    // Tutte le coppie (mese, categoria) che hanno un budget o almeno una spesa
    Statement s(db,
        "WITH spent AS ( "
        "  SELECT substr(expense_date, 1, 7) AS month, category_id, SUM(amount_cents) AS total "
        "  FROM expenses GROUP BY month, category_id), "
        "pairs AS ( "
        "  SELECT month, category_id FROM spent "
        "  UNION SELECT month, category_id FROM budgets) "
        "SELECT p.month, c.name, b.amount_cents, COALESCE(s.total, 0) "
        "FROM pairs p "
        "JOIN categories c ON c.id = p.category_id "
        "LEFT JOIN budgets b ON b.month = p.month AND b.category_id = p.category_id "
        "LEFT JOIN spent s ON s.month = p.month AND s.category_id = p.category_id "
        "ORDER BY p.month, c.name;");

    bool found = false;
    while (s.step() == SQLITE_ROW) {
        found = true;
        long long spent = s.integer(3);
        cout << "\nMese: " << s.text(0) << "\nCategoria: " << s.text(1) << endl;
        if (s.isNull(2)) {
            cout << "Speso: " << money(spent) << "\nStato: NESSUN BUDGET DEFINITO" << endl;
            continue;
        }
        long long budget = s.integer(2);
        cout << "Budget: " << money(budget) << "\nSpeso: " << money(spent) << endl;
        if (spent > budget) {
            cout << "Stato: SUPERAMENTO BUDGET" << endl;
            cout << "Sforamento: " << money(spent - budget) << endl;
        } else {
            cout << "Stato: ENTRO IL BUDGET" << endl;
            cout << "Residuo: " << money(budget - spent) << endl;
        }
        cout << "Budget usato: " << fixed << setprecision(1) << 100.0 * spent / budget << "%" << endl;
    }
    if (!found) cout << "Nessun dato disponibile." << endl;
}

void reportExpenses(sqlite3* db) {
    Statement s(db,
        "SELECT e.expense_date, c.name, e.amount_cents, e.description "
        "FROM expenses e JOIN categories c ON c.id = e.category_id "
        "ORDER BY e.expense_date, e.id;");

    cout << "\n" << left << setw(12) << "Data" << setw(20) << "Categoria" << setw(12) << "Importo" << "Descrizione" << endl;
    cout << string(62, '-') << endl;
    while (s.step() == SQLITE_ROW) {
        cout << left << setw(12) << s.text(0) << setw(19) << s.text(1) << ' '
             << setw(11) << money(s.integer(2)) << ' ' << s.text(3) << endl;
    }
}

void showReports(sqlite3* db) {
    while (true) {
        cout << "\n--- MENU REPORT ---\n"
             << "1. Totale spese per categoria\n"
             << "2. Spese mensili vs budget\n"
             << "3. Elenco completo delle spese ordinate per data\n"
             << "4. Ritorna al menu principale\n";
        switch (readChoice()) {
            case 1: reportByCategory(db); break;
            case 2: reportBudget(db); break;
            case 3: reportExpenses(db); break;
            case 4: return;
            default: cout << "Scelta non valida. Riprovare." << endl;
        }
    }
}

// ---------- Programma principale ----------

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    sqlite3* db = nullptr;
    if (sqlite3_open(DB_FILE, &db) != SQLITE_OK) {
        cerr << "Errore: impossibile aprire il database." << endl;
        sqlite3_close(db);
        return 1;
    }
    if (!initDatabase(db)) {
        sqlite3_close(db);
        return 1;
    }

    cout << "Benvenuto nel sistema di gestione delle spese personali." << endl;

    bool running = true;
    while (running) {
        cout << "\n-------------------------\n"
             << " SISTEMA SPESE PERSONALI\n"
             << "-------------------------\n"
             << "1. Gestione Categorie\n"
             << "2. Inserisci Spesa\n"
             << "3. Definisci Budget Mensile\n"
             << "4. Visualizza Report\n"
             << "5. Esci\n"
             << "-------------------------\n";
        switch (readChoice()) {
            case 1: manageCategories(db); break;
            case 2: addExpense(db); break;
            case 3: setBudget(db); break;
            case 4: showReports(db); break;
            case 5: running = false; break;
            default: cout << "Scelta non valida. Riprovare." << endl;
        }
    }

    sqlite3_close(db);
    cout << "Arrivederci." << endl;
    return 0;
}
