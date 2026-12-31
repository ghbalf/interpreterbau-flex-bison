# Folge 4: Wenn und solange: if und while

*Begleitdokument zu Folge 4: [Video auf YouTube](https://youtu.be/ga7tUBfZH3w). Fertige Programme für Windows, macOS und Linux (auch ARM): [Release folge-04-v1](https://github.com/ghbalf/interpreterbau-flex-bison/releases/tag/folge-04-v1), Anleitung in [`INSTALLATION.md`](../INSTALLATION.md). Der Code liegt in diesem Ordner. Alles hier Gezeigte ist gebaut und getestet (`make test`).*

## Die Frage dieser Folge

**Wie läuft ein Skript im Kreis?**

Bisher lief QuasiC von oben nach unten durch, jede Zeile genau einmal. Jetzt kann es Zeilen überspringen (`if`) und wiederholen (`while`):

```c
// beispiele/fibonacci.qc
int64 a = 1;
int64 b = 1;
while (a < 100) {
    print(a);
    int64 summe = a + b;
    a = b;
    b = summe;
}
```

```
$ ./quasic beispiele/fibonacci.qc
1
1
2
3
5
8
13
21
34
55
89
```

## Vergleichen

Ein Vergleich ergibt eine Zahl, wie in C: `1` für wahr, `0` für falsch. Jede Zahl außer `0` gilt als wahr. Einen eigenen Typ `bool` gibt es erst mit den Typen in Folge 5.

| Operator | Bedeutung |
|---|---|
| `<  <=  >  >=  ==  !=` | die sechs Vergleiche aus C |
| `&&  \|\|  !` | und, oder, nicht |
| `<=>` | Raumschiff-Operator (spaceship operator): `-1`, `0` oder `1` |

`&&` und `||` rechnen nur so weit wie nötig, wie in C. Das heißt Kurzschluss (short-circuit evaluation):

```
$ echo 'print(0 && 1/0); print(1 || 1/0); print(3 <=> 7); print(7 <=> 7); print(!5);' | ./quasic
0
1
-1
0
0
```

Die Division durch null fällt nicht auf, weil die rechte Seite gar nicht gerechnet wird. Im Tree-Walker (`ast.c`) sieht das so aus:

```c
case NODE_AND:                        /* links falsch: rechts wird gar nicht gerechnet */
    if (!left) { *result = 0; return 1; }
    if (!evaluate(q, n->right, &right)) return 0;
    *result = right != 0;
    return 1;
```

`<=>` steckt auch in den anderen Vergleichen: `a < b` ist `compare(a, b) < 0`. Das brauchen wir später, wenn eigene Klassen sich vergleichen sollen (wie `IComparable` in C#).

## if und while

```c
// beispiele/gerade.qc: Gerade oder ungerade? Für die Zahlen von 1 bis 6
int64 zahl = 1;
while (zahl <= 6) {
    if (zahl % 2 == 0) {
        print(0);       // gerade
    } else {
        print(1);       // ungerade
    }
    zahl = zahl + 1;
}
```

Ausgabe: `1 0 1 0 1 0`, je eine Zahl pro Zeile.

Im Baum hat ein `if` drei Äste: die Bedingung, den Block für wahr und den Block für falsch (`else`, darf fehlen). Der Tree-Walker rechnet die Bedingung aus und geht dann genau einen der beiden Blöcke entlang. Ein `while` hat zwei Äste. Nach dem Block geht es zurück zur Bedingung:

```c
case NODE_WHILE:
    for (;;) {                        /* Bedingung, Block, zurück zur Bedingung … */
        if (!evaluate(q, a->left, &value)) return 0;
        if (!value) return 1;
        if (!run_block(q, a->right)) return 0;
    }
```

`else if` braucht kein eigenes Schlüsselwort. Hinter `else` darf ein Block oder ein weiteres `if` stehen.

**Die geschweiften Klammern sind Pflicht**, anders als in C:

```
$ echo 'if (1) print(1);' | ./quasic
1:8: Fehler: unerwartet print, erwartet '{'
```

So kann niemand eine Zeile unter ein `if` schreiben und glauben, sie gehöre dazu. Die Grammatik hat damit außerdem keinen Konflikt. Wie der Konflikt ohne Pflichtklammern aussieht, zeigt der Abschnitt [Das hängende else](#das-hängende-else).

## Werkstatt: Flex und Bison

### Flex

Drei neue Schlüsselwörter und die Operatoren aus zwei oder drei Zeichen:

```
"if"        { return TOKEN(IF, "IF"); }
"else"      { return TOKEN(ELSE, "ELSE"); }
"while"     { return TOKEN(WHILE, "WHILE"); }
"<=>"       { return TOKEN(CMP, "OPERATOR"); }
"=="        { return TOKEN(EQ, "OPERATOR"); }
"&&"        { return TOKEN(AND, "OPERATOR"); }
…
```

`<=>` fängt an wie `<=`. Flex nimmt aber immer den längsten Treffer (longest match). Deshalb wird aus `<=>` ein einziges Token und nicht `<=` und `>`.

### Bison: Vorrangregeln

Die Vorrangregeln (precedence) legen fest, wie stark ein Operator bindet. Ein Operator, der stärker bindet (binds more tightly), wird zuerst mit seinen Operanden zusammengefasst. Die Regeln stehen in `quasic.y`, oben steht, was am schwächsten bindet:

```
%left OR
%left AND
%left EQ NE
%left '<' LE '>' GE
%left CMP
%left '+' '-'
%left '*' '/' '%'
%precedence NEG '!'
```

So rechnet QuasiC `1 + 2 < 4` als `(1 + 2) < 4`, genau wie C.

### Bison: die neuen Regeln

```
statement: …
         | block
         | if_statement
         | WHILE '(' expression ')' block
         ;

block: '{' statements '}' ;

if_statement: IF '(' expression ')' block else_part ;

else_part: %empty
         | ELSE block
         | ELSE if_statement       /* else if: ohne neues Schlüsselwort */
         ;
```

(Ohne die Aktionen in geschweiften Klammern; vollständig in `quasic.y`.)

## Das hängende else

Was passiert, wenn die Klammern nicht Pflicht sind? Das haben wir ausprobiert. In `quasic.y` steht hinter `if` und `else` dann `statement` statt `block`:

```
if_statement: IF '(' expression ')' statement else_part ;

else_part: %empty
         | ELSE statement
         ;
```

Bison meldet einen Konflikt und zeigt mit `-Wcounterexamples` gleich ein Beispiel dafür:

```
$ bison -d -Wcounterexamples quasic.y
quasic.y: warning: 1 shift/reduce conflict [-Wconflicts-sr]
quasic.y: warning: shift/reduce conflict on token "else" [-Wcounterexamples]
  Example: "if" '(' expression ')' "if" '(' expression ')' statement • "else" statement
  Shift derivation
    if_statement
    ↳ 13: "if" '(' expression ')' statement                                                              else_part
                                  ↳ 10: if_statement                                                     ↳ 13: ε
                                        ↳ 13: "if" '(' expression ')' statement else_part
                                                                                ↳ 15: • "else" statement
  Reduce derivation
    if_statement
    ↳ 13: "if" '(' expression ')' statement                                               else_part
                                  ↳ 10: if_statement                                      ↳ 15: "else" statement
                                        ↳ 13: "if" '(' expression ')' statement else_part
                                                                                ↳ 14: ε •
```

Bei `if (…) if (…) print(1); else print(2);` steht der Parser an der Stelle `•` vor dem `else` und hat zwei Möglichkeiten:

- **Schieben (shift):** Das `else` gehört zum inneren `if`.
- **Reduzieren (reduce):** Das innere `if` ist fertig, das `else` gehört zum äußeren.

Beides passt zur Grammatik, sie ist also mehrdeutig. Das ist das hängende else (dangling else), ein klassisches Problem. Ohne weitere Angaben entscheidet sich Bison bei so einem Konflikt fürs Schieben. Das `else` landet also beim inneren `if`, wie in C:

```
$ echo 'if (1) if (0) print(1); else print(2);' | ./quasic
2
$ echo 'if (0) if (1) print(1); else print(2);' | ./quasic
$ echo 'if (0) if (1) print(1); else print(2);' | ./quasic --baum
if
├── 0
└── dann: Block
    └── if
        ├── 1
        ├── dann: Block
        │   └── print
        │       └── 1
        └── sonst: Block
            └── print
                └── 2
```

Der zweite Aufruf gibt nichts aus: Das äußere `if` ist falsch, und ein `else` hat es nicht.

Das Ergebnis ist also das übliche, die Warnung bleibt trotzdem. Man kann sie mit Vorrangregeln für `else` abschalten oder mit `%expect 1` als bekannt markieren. In QuasiC tritt das Problem gar nicht erst auf, weil mit Pflichtklammern immer klar ist, wo ein `if` endet.

Zum Nachbauen ändert man in einer Kopie von `quasic.y` die Regeln wie oben. Der Tree-Walker erwartet hinter `if` und `else` allerdings einen Block. Für den Versuch haben wir eine einzelne Anweisung deshalb mit `new_block` in einen Block gepackt.

## Blöcke und Gültigkeitsbereich

Ein Block ist alles zwischen `{` und `}`. Er kann hinter `if` oder `while` stehen oder ganz allein. Was in einem Block angemeldet wird, gilt nur bis zu seiner `}`. Das ist der Gültigkeitsbereich (scope).

```c
// beispiele/block.qc
int64 aussen = 1;
{
    int64 innen = 2;
    print(aussen + innen);   // 3: außen ist auch innen bekannt
}
{
    int64 innen = 20;        // derselbe Name geht wieder: das erste innen gibt es nicht mehr
    print(aussen + innen);   // 21
}
// print(innen);             // wäre ein Fehler: unbekannte Variable innen
```

Gebraucht wird das schon in `fibonacci.qc`: `summe` wird in der Schleife angemeldet. Ohne Blöcke käme in der zweiten Runde `summe ist schon angemeldet`.

Die Symboltabelle ist eine Liste, neue Namen kommen hinten dazu. Am Anfang eines Blocks merkt sich QuasiC das letzte Symbol, am Ende schneidet es alles danach ab. Die Tabelle arbeitet also wie ein Stapel (stack):

```c
static int run_block(QuasiC *q, const Node *block)
{
    Symbol *mark = q->symbols.last;                 /* wo die Tabelle gerade aufhört */
    int ok = run_statements(q, block->statements);
    symbols_truncate(&q->symbols, mark);            /* alles danach weg */
    return ok;
}
```

(Gekürzt, ohne die Ausgabe für `--spur`.) Der Prüfdurchgang vor dem Ausführen macht es genauso.

**Verdecken ist verboten**, wie in C#. Ein Name von außen darf im Block nicht noch einmal angemeldet werden. C würde das erlauben.

```
$ cat verdecken.qc
int64 x = 1;
{
    int64 x = 2;
}
$ ./quasic verdecken.qc
verdecken.qc:3:11: Fehler: x ist schon angemeldet (Zeile 1)
```

So ist nie unklar, welches `x` gemeint ist.

## Die Spur

Mit `--spur` (trace) zeigt QuasiC jede ausgeführte Anweisung mit Zeilennummer und neuem Wert:

```
$ ./quasic --spur beispiele/fibonacci.qc
Zeile 2: int64 a = 1                → a = 1
Zeile 3: int64 b = 1                → b = 1
Zeile 4: while (a < 100)            → wahr
Zeile 5: print(a)
1
Zeile 6: int64 summe = a + b        → summe = 2
Zeile 7: a = b                      → a = 1
Zeile 8: b = summe                  → b = 2
Zeile 9: }                          → weg: summe
Zeile 4: while (a < 100)            → wahr
…
Zeile 8: b = summe                  → b = 233
Zeile 9: }                          → weg: summe
Zeile 4: while (a < 100)            → falsch
```

An jeder `}` steht, welche Variablen weggefallen sind. Im eigenen C-Programm schaltet man die Spur mit `quasic_set_options(q, QUASIC_SHOW_TRACE)` ein.

## Befehle zum Nachmachen

Voraussetzung wie bisher: Linux (oder WSL unter Windows) mit Flex, Bison, GCC und Make. Unter Debian/Ubuntu: `sudo apt install flex bison gcc make`. Für Windows und macOS siehe [`INSTALLATION.md`](../INSTALLATION.md).

```
cd folge-04
make                                   # baut ./quasic
make test                              # 77 Tests, dazu Threads und C-Schnittstelle
./quasic beispiele/fibonacci.qc        # 1 1 2 3 5 … 89
./quasic beispiele/gerade.qc           # 1 0 1 0 1 0
./quasic beispiele/block.qc            # 3 und 21
./quasic --spur beispiele/fibonacci.qc
```

## Dateien

- `quasic.l`, `quasic.y`: Lexer und Parser, neu sind die Schlüsselwörter, Vergleiche und die Regeln für `if`, `while` und Blöcke
- `ast.c`: Prüfdurchgang, Tree-Walker (Kurzschluss, `if`, `while`, Blöcke) und die Spur
- `symbols.c`: Symboltabelle, neu ist `symbols_truncate` für das Blockende
- `internal.h`, `quasic.h`: Interpreter-Objekt und C-Schnittstelle wie in Folge 3.1, dazu `QUASIC_SHOW_TRACE`
- `main.c`: das Kommandozeilenprogramm, neu ist `--spur`
- `test.sh`, `threads.c`, `api_test.c`: die Tests
- `beispiele/`: Skripte, neu sind `fibonacci.qc`, `gerade.qc` und `block.qc`

## Ausblick

In **Folge 4.1** geht es darum, wie man aus einer Schleife wieder herauskommt: `break` und `continue`, dazu `last` und `redo`, die Fans von Perl kennen.

## Wer hat das gemacht?

- **Idee, Stimme und Entscheidungen:** Alfred
- **Umsetzung, Animation und Code:** mit Niklaus (KI-Assistent, Claude)
- **Gebaut mit** Flex 2.6.4, Bison 3.8.2, GCC 13.3 und Manim 0.21 (Animationen im Video)

In den Begleitdokumenten zu Folge 2, 3 und 3.1 fehlt Manim in dieser Zeile, obwohl es im Abspann der Videos steht. Wir haben es dort vergessen. Geändert wird es nicht nachträglich, dafür steht hier klar, dass wir manchmal mit dem Kopf in den Wolken durchs Leben ziehn. :-)
