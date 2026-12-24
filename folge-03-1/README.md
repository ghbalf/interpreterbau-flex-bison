# Folge 3.1: QuasiC ohne globale Variablen

*Begleitdokument zu Folge 3.1: [Video auf YouTube](https://youtu.be/QKEdbs4nOoI). Fertige Programme für Windows, macOS und Linux (auch ARM): [Release folge-03-1-v1](https://github.com/ghbalf/interpreterbau-flex-bison/releases/tag/folge-03-1-v1), Anleitung in [`INSTALLATION.md`](../INSTALLATION.md). Der Code liegt in diesem Ordner. Alles hier Gezeigte ist gebaut und getestet (`make test`).*

## Die Frage dieser Folge

**Warum stören sich zwei QuasiC gegenseitig?**

Zwei Skripte benutzen dieselben Namen, aber andere Werte:

```c
// beispiele/rechteck_a.qc          // beispiele/rechteck_b.qc
int64 breite = 6;                   int64 breite = 100;
int64 hoehe  = 7;                   int64 hoehe  = 3;
```

Lässt man QuasiC aus Folge 3 beide gleichzeitig in zwei Threads ausführen, geht das schief: In fünf von fünf Versuchen brach das Programm ab, dreimal mit einem Speicherzugriffsfehler, zweimal mit einer Fehlermeldung aus dem Inneren von Flex. Es könnte auch durchlaufen und falsche Werte liefern. Das wäre schlimmer, weil man es nicht merkt.

Auch ohne Threads gab es ein Problem: Ruft man den alten QuasiC im selben Programm zweimal auf, rechnet er nur beim ersten Mal.

**Die Antwort:** Schuld sind globale Variablen. Es gibt sie nur einmal im ganzen Programm, und alle teilen sie sich.

## Neue Namen

- QuasiC-Quelltexte (`.qc`) heißen ab jetzt **Skripte**, weil sie interpretiert werden. „Programm“ meint das C-Programm, das QuasiC benutzt.
- Die Namen im C-Code und in der Grammatik sind ab jetzt **englisch**, weil Flex und Bison ohnehin englische Namen erzeugen. Kommentare, Fehlermeldungen und Beispielskripte bleiben deutsch.

## Wo steckte der globale Zustand?

| Wo | Was | Jetzt |
|---|---|---|
| Flex | Eingabepuffer, `yytext`, `yyin` | im Scanner-Objekt (`yyscan_t`) |
| Bison | `yylval`, `yylloc` (Wert und Position des Tokens) | lokale Variablen in `yyparse` |
| eigener Code | Symboltabelle, Liste der Anweisungen, Schalter, Dateiname, Fehlerzähler, Zeile und Spalte | in `struct QuasiC` |

## Das Interpreter-Objekt

Alles, was sich ein Interpreter merken muss, steht in einer Struktur (`internal.h`):

```c
struct QuasiC {
    SymbolTable symbols;           /* die Variablen; bleiben über mehrere Läufe erhalten */
    Node *first, *last;            /* das Skript, das der Parser gerade liest */
    unsigned options;              /* QUASIC_SHOW_… */
    const char *filename;          /* für Fehlermeldungen; NULL = ohne Namen */
    int error_count;               /* Fehler im laufenden Lauf */
    int line, column;              /* Position des Lexers */
};
```

Jede Funktion, die etwas davon braucht, bekommt einen Zeiger darauf, so wie `this` in C++. Zwei Objekte sind zwei Interpreter, die nichts voneinander wissen.

## Werkstatt: Flex und Bison umstellen

### Flex: `reentrant`

```
%option reentrant bison-bridge bison-locations
%option extra-type="QuasiC *"
```

| Option | Wirkung |
|---|---|
| `reentrant` | Flex legt seinen Zustand in ein Objekt vom Typ `yyscan_t` |
| `bison-bridge` | `yylval` kommt als Zeiger vom Parser: `yylval->name` statt `yylval.name` |
| `bison-locations` | dasselbe für die Position: `yylloc->first_line` |
| `extra-type` | hängt eigene Daten an den Scanner, hier unseren Interpreter; in den Regeln heißt er `yyextra` |

Aus `zeile++` wird damit `yyextra->line++`.

### Bison: `pure`

```
%define api.pure full
%param {yyscan_t scanner}
%parse-param {QuasiC *q}
```

- `api.pure full`: Wert und Position des Tokens sind keine globalen Variablen mehr.
- `%param`: `yyparse` bekommt den Scanner und reicht ihn an `yylex` weiter.
- `%parse-param`: In jeder Regel steht unser Interpreter als `q` bereit.

In den Regeln ändert sich dadurch wenig:

```
programm: programm anweisung  { anhaengen($2); }     /* Folge 3 */
script:   script statement    { append(q, $2); }     /* Folge 3.1 */
```

### Ein Lauf

Vereinfacht, ohne Fehlerbehandlung:

```c
yyscan_t scanner;
yylex_init_extra(q, &scanner);     /* neuer Scanner, q hängt daran */
yyset_in(in, scanner);             /* aus dieser Datei lesen */
yyparse(scanner, q);               /* Bäume bauen */
yylex_destroy(scanner);            /* Scanner wieder freigeben */
```

Soll der Text aus einer Zeichenkette kommen, steht statt `yyset_in` die Zeile `yy_scan_string(code, scanner);`.

**Eine Ausnahme bleibt:** `yydebug`, der Schalter für Bisons Protokoll, ist auch bei `pure` global. Nur das Kommandozeilenprogramm setzt ihn (`-s`).

## Lesen und Ausführen getrennt

Ein Skript wird einmal gelesen und kann dann beliebig oft laufen:

- **`quasic_parse_…`** liest das Skript und prüft den Satzbau. Bei einem Syntaxfehler kommt `NULL` zurück.
- **`quasic_execute`** prüft die Variablen und rechnet dann.

Warum werden die Variablen erst beim Ausführen geprüft? Ob `x` bekannt ist, hängt vom Interpreter ab, in dem das Skript läuft. Beim Ausführen wird das Skript nur gelesen, nie verändert. Deshalb dürfen es mehrere Interpreter gleichzeitig benutzen, auch in verschiedenen Threads.

Zu beachten: Ein Skript mit `int64 x = 1;` läuft im selben Interpreter nur einmal. Beim zweiten Mal heißt es `x ist schon angemeldet`. Ein Skript wie `x = x + 1;` läuft beliebig oft.

## QuasiC im eigenen C-Programm

Die Schnittstelle steht in `quasic.h`. Ein vollständiges Beispiel:

```c
/* einbinden.c */
#include <inttypes.h>
#include <stdio.h>
#include "quasic.h"

int main(void)
{
    QuasiC *q = quasic_new();
    if (!q) return 1;
    quasic_run_string(q, "int64 x = 40;", NULL);          /* lesen und ausführen */

    QuasiCScript *script = quasic_parse_string(q, "x = x + 1;", "plus_eins");
    if (script) {
        quasic_execute(q, script);                        /* einmal gelesen … */
        quasic_execute(q, script);                        /* … zweimal ausgeführt */
        quasic_script_free(script);
    }

    int64_t x;
    if (quasic_get_variable(q, "x", &x))
        printf("x = %" PRId64 "\n", x);
    quasic_free(q);
    return 0;
}
```

```
$ make
$ gcc -o einbinden einbinden.c quasic.tab.c lex.yy.c ast.c symbols.c
$ ./einbinden
x = 42
```

| Funktion | Aufgabe |
|---|---|
| `quasic_new`, `quasic_free` | Interpreter anlegen und freigeben |
| `quasic_set_options` | Ausgaben einschalten (Tokens, Baum, Variablen …) |
| `quasic_parse_file`, `_string`, `_stream` | Skript lesen |
| `quasic_execute` | gelesenes Skript ausführen |
| `quasic_script_free` | Skript freigeben |
| `quasic_run_file`, `_string`, `_stream` | Abkürzung: lesen und einmal ausführen |
| `quasic_get_variable` | Wert einer Variablen abfragen |

**Die Regel für Threads:** Verschiedene Interpreter dürfen gleichzeitig laufen. Ein einzelner Interpreter gehört immer nur einem Thread zur selben Zeit.

## Der Beweis

```
$ ./threads 4 1000 > /dev/null
4 Threads, je 1000 Durchläufe, falsch: 0
```

- **`test.sh`**: Die 39 Tests aus Folge 3 laufen weiter. Von außen ist es derselbe QuasiC.
- **`threads.c`**: Vier Threads führen je tausendmal ein Skript aus, jedes Mal mit einem frischen Interpreter.
- **`api_test.c`**: prüft die C-Schnittstelle, auch ein einziges Skript in vier Threads mit je 500 Interpretern.

Das alles läuft auf GitHub unter Windows, macOS und Linux (x86 und ARM).

Dass ein Thread-Test durchläuft, beweist allein noch nicht viel: Solche Fehler zeigen sich manchmal nur selten. Deshalb gibt es den **ThreadSanitizer**. Er beobachtet die Speicherzugriffe und meldet, wenn zwei Threads ungeschützt auf dieselbe Stelle zugreifen und mindestens einer davon schreibt:

```
$ gcc -g -O1 -fsanitize=thread -o api_tsan api_test.c quasic.tab.c lex.yy.c ast.c symbols.c -lpthread
$ ./api_tsan
```

Er meldet hier nichts. (Bricht er mit `unexpected memory mapping` ab, hilft `setarch $(uname -m) -R ./api_tsan`.)

## Befehle zum Nachmachen

Voraussetzung wie bisher: Linux (oder WSL unter Windows) mit Flex, Bison, GCC und Make. Unter Debian/Ubuntu: `sudo apt install flex bison gcc make`. Für Windows und macOS siehe [`INSTALLATION.md`](../INSTALLATION.md).

```
cd folge-03-1
make                                   # baut ./quasic
make test                              # alle Tests
./quasic beispiele/rechteck_a.qc       # 42
./quasic beispiele/rechteck_b.qc       # 300
make threads && ./threads 4 1000 > /dev/null
make api_test && ./api_test
```

`api_test` zeigt auch drei Fehlermeldungen von QuasiC. Die sind gewollt; am Ende steht `Alles gut.`

## Dateien

- `quasic.h`: die C-Schnittstelle, mehr braucht ein fremdes Programm nicht
- `internal.h`: das Interpreter-Objekt, Baum und Symboltabelle
- `quasic.l`, `quasic.y`: Lexer und Parser; in `quasic.y` steht auch die Schnittstelle
- `ast.c`, `symbols.c`: Prüfdurchgang, Tree-Walker, Anzeigen und Symboltabelle
- `main.c`: das Kommandozeilenprogramm, benutzt nur `quasic.h` (und `yydebug`)
- `threads.c`, `api_test.c`, `test.sh`: die Tests
- `beispiele/`: Skripte

## Ausblick

In **Folge 4** kommen `if` und `while` dazu. Geplant ist für später außerdem:

- einzelne Ausdrücke mit Ergebnis: `z = eval("(x + y * 23) / 100");`
- vorkompilierte Skripte und Bibliotheken speichern und laden, sobald QuasiC Funktionen hat

## Wer hat das gemacht?

- **Idee, Stimme und Entscheidungen:** Alfred
- **Umsetzung, Animation und Code:** mit Niklaus (KI-Assistent, Claude)
- **Gebaut mit** Flex 2.6.4, Bison 3.8.2 und GCC
