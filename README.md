# Sistema di Gestione delle Spese Personali e del Budget

Applicazione a console in C++17 con database SQLite.

## Funzioni
- Gestione delle categorie di spesa
- Inserimento delle spese
- Budget mensile per categoria
- Report: totale per categoria, spese mensili vs budget, elenco per data

## Requisiti
- Compilatore C++17 (g++ o clang++)
- Libreria SQLite 3 (versione 3.24 o successiva) con header di sviluppo
- Librerie standard usate: iostream, fstream, sstream, iomanip, string, cctype, cstdlib

### Installazione
- Ubuntu/Debian: `sudo apt install g++ libsqlite3-dev`
- macOS: `xcode-select --install`
- Windows: installare MSYS2 (https://www.msys2.org), aprire il terminale "MSYS2 UCRT64" ed eseguire
  `pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-sqlite3`

## Compilazione
Dalla cartella principale del progetto:

    g++ -std=c++17 -Wall -Wextra src/main.cpp -o spese -lsqlite3

## Avvio
Il comando va eseguito dalla cartella principale del progetto:

- Linux e macOS: `./spese`
- Windows (terminale MSYS2 UCRT64): `./spese.exe`

Al primo avvio il programma crea `expenses.db` eseguendo `sql/database.sql`
(tabelle e dati di esempio). Per ripartire da zero, eliminare `expenses.db`.

## Struttura
    src/main.cpp       codice sorgente
    sql/database.sql   schema e dati di esempio
    demo/              video dimostrativo
    README.md

## Sicurezza
- Query con parametri (prepared statements) per l'input dell'utente, contro la SQL injection.
- Validazione di date, importi e lunghezza dei testi.
- Vincoli nel database (CHECK, UNIQUE, FOREIGN KEY) come secondo livello di controllo.
- Importi salvati in centesimi per evitare errori di arrotondamento.

Limiti: il database non è cifrato e non c'è autenticazione (applicazione per un singolo utente locale).
Il confronto senza distinzione tra maiuscole e minuscole vale solo per i caratteri ASCII.
Su Windows è preferibile non usare lettere accentate nei testi inseriti.
