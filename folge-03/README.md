# Folge 3: Variablen und Symboltabelle — QuasiC

*Begleitdokument zur dritten Folge: [Video auf YouTube](https://youtu.be/Dn4rQ7Muj2A). Fertige Programme für Windows, macOS und Linux (auch ARM): [Release folge-03-v1](https://github.com/ghbalf/interpreterbau-flex-bison/releases/tag/folge-03-v1), Anleitung in [`INSTALLATION.md`](../INSTALLATION.md). Der Code liegt in diesem Ordner. Alles hier Gezeigte ist gebaut und getestet (`make test`: 39 von 39 ok).*

## Die Frage dieser Folge

**Wie merkt sich ein Programm etwas?**

Bis Folge 2 hat der Rechner einen Ausdruck gelesen, ausgerechnet und alles wieder vergessen. Jetzt soll in Zeile 2 stehen, dass `breite` 6 ist, und in Zeile 4 wird die 6 gebraucht. Dafür braucht der Interpreter ein Gedächtnis: die **Symboltabelle**.

Aus dem Rechner wird damit eine kleine Sprache. Sie heißt **QuasiC**: Sie sieht aus wie C, ist es aber nicht ganz. Das Programm heißt `quasic`, die Dateien enden auf `.qc`.

```c
// Rechteck: Fläche und Umfang
int64 breite = 6;
int64 hoehe  = 7;
int64 flaeche = breite * hoehe;
int64 umfang;                       // ohne Startwert: 0
umfang = 2 * breite + 2 * hoehe;
print(flaeche);
print(umfang);
```

```
$ ./quasic beispiele/flaeche.qc
42
26
```

## Was QuasiC jetzt kann

| Anweisung | Beispiel | Bedeutung |
|---|---|---|
| anmelden mit Startwert | `int64 breite = 6;` | legt `breite` an, Wert 6 |
| anmelden ohne Startwert | `int64 umfang;` | legt `umfang` an, Wert **0** |
| zuweisen | `umfang = 2 * breite + 2 * hoehe;` | neuer Wert für eine angemeldete Variable |
| ausgeben | `print(flaeche);` | schreibt den Wert in eine Zeile |

Dazu:

- `int` ist ein anderer Name für `int64` (ganze Zahl mit 64 Bit, siehe [Folge 1.1](../folge-01-1/)).
- Jede Anweisung endet mit `;`, wie in C. Wo die Zeile aufhört, ist egal. Auch mit `echo` gilt deshalb: `echo "print(2*(3+4));" | ./quasic`.
- `//` beginnt einen Kommentar bis zum Zeilenende.
- `%` rechnet den Rest beim Teilen (Modulo), siehe unten.
- Das Programm kommt aus einer Datei (`./quasic datei.qc`) oder von der Standardeingabe (`./quasic < datei.qc`).
- Namen beginnen mit einem Buchstaben oder `_`, danach auch Ziffern. Groß und klein werden unterschieden. Umlaute gehen nicht, wie in C.

## Die Symboltabelle

Die Symboltabelle ordnet jedem Namen einen Wert zu. In `symbole.h`:

```c
typedef struct Symbol {
    char *name;
    int64_t wert;
    int zeile;                 /* wo angemeldet */
    struct Symbol *naechstes;
} Symbol;
```

Sie ist bewusst einfach, eine verkettete Liste: Bei einer Handvoll Variablen ist Suchen in der Liste schnell genug. Eine Hashtabelle lohnt sich erst bei vielen Namen.

- **Anmelden** legt einen Eintrag an (`symbol_anlegen`, Startwert 0).
- **Zuweisen** sucht den Eintrag und ändert den Wert.
- **Lesen**: Steht ein Name in einer Rechnung, holt der Tree-Walker aus Folge 2 seinen Wert. Im Code sind das zwei Zeilen in `ast.c`:

```c
case VARIABLE:                        /* den Wert aus der Symboltabelle holen */
    *ergebnis = symbol_suchen(k->name)->wert;   /* gibt es sicher: der Prüfdurchgang hat es geprüft */
```

Am Ende zeigt `--variablen` die ganze Tabelle:

```
$ ./quasic --variablen beispiele/flaeche.qc
42
26
Name         Wert
breite       6
hoehe        7
flaeche      42
umfang       26
```

## Erst prüfen, dann rechnen

Was passiert bei einem Tippfehler?

```c
int64 breite = 6;
int64 hoehe  = 7;
int64 flaeche = breite * hoehe;
print(flaeche);
print(hohe);          // hohe statt hoehe
```

```
$ ./quasic beispiele/tippfehler.qc
beispiele/tippfehler.qc:7:7: Fehler: unbekannte Variable hohe
```

Die 42 erscheint **nicht**. QuasiC rechnet nicht los und stolpert in der letzten Zeile, sondern geht vorher in einem **Prüfdurchgang** (`pruefen` in `ast.c`) einmal über alle Bäume. Erst wenn alles stimmt, wird gerechnet. Der Prüfdurchgang meldet **alle** Fehler auf einmal, nicht nur den ersten.

Die Meldung hat die Form `Datei:Zeile:Spalte: Fehler: …`, wie beim C-Compiler GCC. Viele Editoren springen damit direkt an die Stelle.

Geprüft wird:

| Fehler | Beispiel | Meldung |
|---|---|---|
| Name nicht angemeldet | `print(hohe);` | `unbekannte Variable hohe` |
| zweimal angemeldet | `int64 x = 1; int x = 2;` | `x ist schon angemeldet (Zeile 1)` |
| Zuweisung ohne Anmeldung | `x = 3;` | `unbekannte Variable x` |
| sich selbst als Startwert | `int64 x = x;` | `unbekannte Variable x` |

Zum letzten Fall: Rechts vom `=` gibt es `x` noch nicht. Der Prüfdurchgang trägt eine Anmeldung erst **nach** ihrem Ausdruck in die Tabelle ein. (In C ist `int x = x;` erlaubt und liefert einen zufälligen Wert.)

Das ist ein weiterer Grund für den Baum aus Folge 2: Wir lesen den Text einmal und machen mit demselben Baum jetzt **drei** Dinge: anzeigen (`--baum`), prüfen und ausrechnen.

Zahlen mit Nachkommastellen bekommen eine eigene Meldung, damit man nicht rätselt:

```
$ echo 'print(3.5);' | ./quasic
1:7: Fehler: Zahlen mit Nachkommastellen kennt QuasiC noch nicht: 3.5
```

## Werkstatt: was in Flex und Bison neu ist

Ab dieser Folge gibt es im Video einen festen Teil **Werkstatt**: Er zeigt die Zeilen in `quasic.l` und `quasic.y`, die neu sind. Hier stehen sie vollständig.

### Aufbau einer Flex- oder Bison-Datei

Beide haben drei Teile, getrennt durch `%%`:

```
%{
  C-Code, den wir vorweg brauchen (#include, Hilfsfunktionen)
%}
  Optionen und Deklarationen
%%
  die Regeln: das Herzstück
%%
  eigener C-Code (wenn nötig; bei QuasiC: main in quasic.y)
```

### Neu im Lexer (`quasic.l`)

```
"//".*                 ;                                      /* Kommentar: überspringen */
"int"|"int64"          { return token(TYP, "TYP"); }          /* beides dasselbe Token */
"print"                { return token(PRINT, "PRINT"); }      /* Schlüsselwort */
[a-zA-Z_][a-zA-Z0-9_]* { … yylval.name = strdup(yytext); return NAME; }
[-+*/%()=;]            { return token(yytext[0], "ZEICHEN"); } /* neu: % = ; */
\n                     { zeile++; spalte = 1; }               /* Zeilenende ist nur noch Leerraum */
```

Die Reihenfolge zählt: `"int"` und `"print"` stehen **vor** der Regel für Namen. Flex nimmt bei gleich langen Treffern die erste Regel. Sonst wäre `print` ein Name.

`strdup` ist nötig, weil Flex `yytext` beim nächsten Token überschreibt. Den Namen gibt später `baum_freigeben` wieder frei.

### Neu im Parser (`quasic.y`)

```
programm: %empty
        | programm anweisung       { anhaengen($2); }
        | programm error ';'       { yyerrok; }    /* nach einem Syntaxfehler beim nächsten ; weiterlesen */
        ;

anweisung: TYP NAME ';'
         | TYP NAME '=' ausdruck ';'
         | NAME '=' ausdruck ';'
         | PRINT '(' ausdruck ')' ';'
         ;

ausdruck: …
        | NAME                     /* neuer Knoten: VARIABLE */
        | ausdruck '%' ausdruck    /* bei %left '*' '/' '%' */
        ;
```

- Ein Programm ist eine Folge von Anweisungen und darf leer sein (`%empty`).
- Es gibt vier Sorten von Anweisungen: anmelden ohne und mit Startwert, zuweisen, ausgeben.
- Linksrekursion (`programm anweisung`) statt Rechtsrekursion: Bison braucht dann keinen wachsenden Stapel, egal wie lang das Programm ist.
- Mit `error ';'` liest der Parser nach einem Syntaxfehler bei der nächsten Anweisung weiter und meldet so mehrere Fehler in einem Durchgang.
- Bison meldet für diese Grammatik **keine Konflikte**.

Die Anweisungen werden zu Knoten mit eigenen Arten (`ast.h`):

```c
typedef enum {
    ZAHL_KNOTEN, VARIABLE, PLUS, MINUS, MAL, GETEILT, MODULO, VORZEICHEN,   /* Ausdrücke */
    ANMELDUNG, ZUWEISUNG, AUSGABE                                          /* Anweisungen */
} Knotenart;
```

Jede Anweisung hat ihren Ausdruck links und zeigt mit `naechste` auf die nächste Anweisung. Das ganze Programm ist eine Liste von Bäumen:

```
$ ./quasic --baum beispiele/flaeche.qc
int64 breite =
└── 6
…
umfang =
└── +
    ├── *
    │   ├── 2
    │   └── breite
    └── *
        ├── 2
        └── hoehe
…
```

## Deklaration und Definition

Im Video sage ich „anmelden“. Fachleute sagen **Deklaration** oder **Definition**. In C ist das nicht dasselbe:

- **Deklaration**: „Es gibt irgendwo eine Variable `zaehler` vom Typ `long`.“ Es wird kein Speicher angelegt.
- **Definition**: Hier wird der Speicher angelegt. Jede Definition ist auch eine Deklaration.

Wichtig wird das, sobald ein Programm aus mehreren Dateien besteht:

```c
/* zaehler.h */
extern long zaehler;          /* Deklaration: "es gibt irgendwo eine Variable zaehler" */
void weiter(void);

/* zaehler.c */
#include "zaehler.h"
long zaehler = 0;             /* Definition: hier wird der Speicher angelegt */
void weiter(void) { zaehler++; }

/* haupt.c */
#include <stdio.h>
#include "zaehler.h"
int main(void)
{
    weiter();
    weiter();
    printf("zaehler = %ld\n", zaehler);
    return 0;
}
```

```
$ gcc -Wall -Wextra -o haupt haupt.c zaehler.c && ./haupt
zaehler = 2
```

Lässt man `zaehler.c` weg, übersetzt `haupt.c` trotzdem: Die Deklaration genügt dem Compiler. Erst der Linker merkt, dass der Speicher fehlt: `undefined reference to 'zaehler'`.

QuasiC kennt noch keine Module. Bei uns ist jede Anmeldung beides, Deklaration und Definition. (C# spricht übrigens nur von *declaration*, auch wenn Speicher angelegt wird.)

### Warum Startwert 0?

In C hat eine lokale Variable ohne Startwert irgendeinen Wert, der gerade im Speicher steht:

```c
static void vorher(void)  { volatile long muell = 21845; (void)muell; }
static void nachher(void) { long umfang; printf("umfang = %ld\n", umfang); }
int main(void) { vorher(); nachher(); return 0; }
```

```
$ gcc -O0 -o zufall zufall.c && ./zufall
umfang = 21845
```

`nachher` bekommt den Platz auf dem Stapel, den `vorher` gerade benutzt hat, und `umfang` „erbt“ die 21845. (GCC warnt mit `-Wall` davor. Mit Optimierung kann etwas ganz anderes herauskommen: Das Verhalten ist undefiniert.) QuasiC setzt jede Variable ohne Startwert auf 0. Keine Überraschungen.

## Modulo

`%` rechnet den Rest beim Teilen mit ganzen Zahlen, wie in C (siehe [Folge 1.1](../folge-01-1/) und den Nachtrag am Anfang von Folge 2):

```
$ echo 'print(7 % 2);' | ./quasic
1
```

Die Randfälle verhalten sich wie in C (C99 und später), nur ohne undefiniertes Verhalten:

| Ausdruck | Ergebnis | Warum |
|---|---|---|
| `-7 % 2` | `-1` | Der Rest hat das Vorzeichen des **linken** Werts (Teilen schneidet zur Null hin ab: `-7 / 2` ist `-3`). |
| `7 % -2` | `1` | ebenso |
| `7 % 0` | Fehler: `Modulo durch null` | wie `7 / 0` |
| `m % -1` mit `m` = kleinste `int64`-Zahl | Fehler: `Überlauf bei %` | In C ist das undefiniertes Verhalten, auf x86 stürzt das Programm ab. QuasiC meldet es lieber. |

## Neue Befehle

| Befehl | Was er tut |
|---|---|
| `./quasic datei.qc` | Programm aus einer Datei |
| `--variablen` | zeigt am Ende die Symboltabelle |
| `--baum` | zeigt für jede Anweisung ihren Baum |

Weiter gibt es aus Folge 1 und 2 `-t` (Tokens), `-r` (Reduktionen), `-d` (Graphviz) und `-s` (Bisons Protokoll). `make baum PROGRAMM=beispiele/flaeche.qc` macht aus `-d` ein Bild (`ast.svg`, `ast.png`; braucht Graphviz).

## Tests

`test.sh` enthält 39 Tests: Rechnen wie bisher, anmelden, zuweisen, `print`, Kommentare, Modulo mit Randfällen, alle Fehlermeldungen aus den Tabellen oben, mehrere Fehler auf einmal und den Rückgabewert bei Fehlern. Gebaut wird ohne eine einzige Warnung und ohne Grammatik-Konflikte; der AddressSanitizer findet keine Speicherfehler.

```
$ make test
…
ok    beispiele/tippfehler.qc
ok    Rückgabewert bei Fehler
39 Tests
```

## Befehle zum Nachmachen

Voraussetzung wie bisher: Linux (oder WSL unter Windows) mit Flex, Bison, GCC und Make. Unter Debian/Ubuntu: `sudo apt install flex bison gcc make graphviz`. Für Windows und macOS siehe [`INSTALLATION.md`](../INSTALLATION.md); die Schritte sind für `folge-03` dieselben, nur heißt das Programm `quasic`.

```
cd folge-03
make                                   # baut ./quasic
make test                              # 39 Tests
./quasic beispiele/flaeche.qc          # 42 und 26
./quasic --variablen beispiele/flaeche.qc
./quasic beispiele/tippfehler.qc       # Fehler, keine 42
./quasic --baum beispiele/flaeche.qc
echo "print(7 % 2);" | ./quasic        # 1
```

## Dateien

- `quasic.l`: Lexer (60 Zeilen)
- `quasic.y`: Parser, Fehlermeldungen, `main` (190 Zeilen)
- `ast.h`, `ast.c`: Knoten, Prüfdurchgang, Tree-Walker, Anzeigen (39 + 246 Zeilen)
- `symbole.h`, `symbole.c`: Symboltabelle (20 + 43 Zeilen)
- `ausgabe.h`: Schalter und `melde`
- `beispiele/`: `flaeche.qc`, `tippfehler.qc`
- `test.sh`, `Makefile`

## Ausblick

Noch läuft ein QuasiC-Programm brav von oben nach unten, jede Zeile genau einmal. In **Folge 4** kommen `if` und `while`, und eine Schleife ändert denselben Wert in der Symboltabelle immer wieder (Fibonacci-Zahlen).

Vorher räumen wir in **Folge 3.1** innen auf: QuasiC hat noch globale Variablen (im Lexer, im Parser, in der Symboltabelle). Danach soll man mehrere Interpreter gleichzeitig laufen lassen können, auch in mehreren Threads. Das ist die Grundlage dafür, QuasiC später über eine C-Schnittstelle in andere Programme einzubauen und Code aus Zeichenketten auszuführen.

## Wer hat das gemacht?

- **Idee, Stimme und Entscheidungen:** Alfred
- **Umsetzung, Animation und Code:** mit Niklaus (KI-Assistent, Claude)
- **Gebaut mit** Flex 2.6.4, Bison 3.8.2 und GCC
