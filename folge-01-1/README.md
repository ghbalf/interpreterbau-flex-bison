# Folge 1.1: Ganzzahlen im Computer

Begleitdokument zum Extra-Video „Ganzzahlen im Computer“: [Video auf YouTube](https://youtu.be/9wCfmPVAbU4). Es gibt keinen neuen Code: Alle Beispiele laufen mit dem Rechner aus [`folge-01/`](../folge-01/).

**Die Frage dieser Folge:** Warum meldet unser Rechner bei `9223372036854775807+1` einen Fehler, und warum kann man `-9223372036854775808` nicht direkt hinschreiben?

## 1. Bits statt Ziffern

Ein Computer kennt keine Ziffern von 0 bis 9, nur Schalter: aus = 0, an = 1. Ein Schalter ist ein Bit.

Mit 4 Bit gibt es 2⁴ = 16 Muster. Jede Stelle hat einen Wert: 8, 4, 2, 1. Bei unseren Zahlen ist jede Stelle zehnmal so viel wert wie die rechts daneben (1, 10, 100), bei Bits nur doppelt so viel (1, 2, 4, 8). Was „an“ ist, wird zusammengezählt: `0101` = 4 + 1 = 5. Ohne Vorzeichen reichen die Muster von `0000` = 0 bis `1111` = 15.

## 2. Das Zahlenrad

Was passiert bei 15 + 1? Die Rechnung `1111 + 1` ergäbe `10000`, aber für die fünfte 1 gibt es keinen Schalter mehr. Sie fällt einfach weg, übrig bleibt `0000`. Man ist wieder am Anfang, genau wie bei einer Uhr nach 12.

Deshalb legt man die 16 Muster im Kreis aus, als **Zahlenrad**: „plus 1“ heißt ein Feld weiter, und das Rad hat kein Ende.

## 3. Minuszahlen: das Zweierkomplement

Der Trick: Das vorderste Bit zählt nicht plus 8, sondern **minus 8**. Alles andere bleibt gleich.

| Muster | Rechnung | Wert |
|---|---|---|
| `0111` | 0 + 4 + 2 + 1 | 7 |
| `1000` | −8 + 0 + 0 + 0 | −8 |
| `1101` | −8 + 4 + 0 + 1 | −3 |
| `1111` | −8 + 4 + 2 + 1 | −1 |

Damit reichen 4 Bit von −8 bis 7. Es gibt keine „−0“, und Addieren funktioniert für Plus- und Minuszahlen auf dieselbe Weise. Auf dem Rad von eben liegen jetzt die Felder −8 bis 7.

## 4. Der Überlauf

Auf dem Rad von 7 einen Schritt weiter: Man landet bei −8. Das ist der Überlauf.

Mit 64 Bit ist es genauso, nur größer. Die größte Zahl ist 2⁶³ − 1 = 9 223 372 036 854 775 807 (19 Stellen, gut 9 Trillionen). Plus eins, und die Grenze ist überschritten.

In C ist der Überlauf bei vorzeichenbehafteten Ganzzahlen (`int64_t`) **nicht festgelegt** (undefined behavior): Der Compiler darf annehmen, dass er nie passiert. Der Prozessor selbst merkt ihn aber.

### Das Overflow-Flag

Jeder Prozessor hat ein kleines **Statusregister**: einzelne Bits, die nach jeder Rechnung gesetzt oder gelöscht werden („Flags“). Eines davon ist das **Overflow-Flag**. Es geht an, wenn bei vorzeichenbehafteten Zahlen das Rad über die Grenze gesprungen ist, also bei `7 + 1 = −8` im 4-Bit-Rad oder bei `INT64_MAX + 1`. Im Video ist das das Warnlämpchen.

Wie es heißt, hängt vom Prozessor ab: bei x86 `OF`, bei ARM64 `V` (im Register `NZCV`). Der Compiler macht daraus bei den eingebauten Funktionen genau eine Addition und eine Abfrage des Flags. Auf ARM64 (aarch64, GCC 13, `-O1`) wird `__builtin_add_overflow(a, b, &r)` zu:

```asm
adds    x0, x0, x1      ; Addition, setzt die Flags
str     x0, [x2]        ; Ergebnis (das „gerollte“ Rad) speichern
cset    w0, vs          ; w0 = 1, wenn das Overflow-Flag gesetzt ist
```

### `__builtin_*_overflow`

GCC und Clang bieten dafür `__builtin_add_overflow`, `__builtin_sub_overflow` und `__builtin_mul_overflow` (in C23 genormt als `ckd_add`, `ckd_sub`, `ckd_mul` in `<stdckdint.h>`). Sie rechnen, schreiben das (ggf. umgelaufene) Ergebnis in die dritte Variable und **liefern 1, wenn es einen Überlauf gab**. Dabei gibt es keinen undefined behavior:

```c
int64_t r;
int u = __builtin_add_overflow(INT64_MAX, (int64_t)1, &r);
// u == 1, r == -9223372036854775808 (das Rad ist einmal herumgelaufen)
u = __builtin_mul_overflow(INT64_MAX, (int64_t)2, &r);
// u == 1, r == -2
```

Unser Rechner prüft deshalb nach jeder Rechnung dieses Ergebnis und meldet einen Fehler, statt eine falsche Zahl auszugeben:

```
$ echo "9223372036854775807+1" | ./rechner
1:20: Fehler: Überlauf bei +
```

## 5. Teilen und Rest: Modulo

`7/2` ist bei ganzen Zahlen `3`: Der Rest fällt weg. Den Rest rechnet man gezielt mit **Modulo** aus, in C mit dem Prozentzeichen: `7 % 2` = 1, `17 % 5` = 2. Es gilt immer `(a / b) * b + a % b == a`.

**Der Rest ist nicht die Nachkommastelle.** Gemeint ist das Teilen mit Rest wie in der Grundschule: Die 2 passt dreimal ganz in die 7, das macht 6, übrig bleibt 1 (Probe: 3 · 2 + 1 = 7). Die 0,5 aus 3,5 ist dieser Rest noch einmal durch den Teiler geteilt: 1 / 2 = 0,5. Ein Rechner, der nur ganze Zahlen kennt, kann 3,5 nicht speichern und liefert darum zwei ganze Zahlen: `7 / 2` = 3 und `7 % 2` = 1.

Modulo kennt man von der Uhr: 10 Uhr + 4 Stunden = 14, auf der Uhr aber 2. Die Uhr rechnet modulo 12, eine 24-Stunden-Uhr modulo 24, Minuten und Sekunden rechnen modulo 60.

Das Zahlenrad rechnet genauso modulo 16: Ohne Vorzeichen ist `15 + 1` gleich `16 % 16`, also 0. **Der Überlauf ist nichts anderes als Modulo-Rechnung** (bei 64 Bit modulo 2⁶⁴).

Bei Minuszahlen schneidet C die Division zur Null hin ab (`-7 / 2` = −3), also hat der Rest das Vorzeichen der geteilten Zahl (`-7 % 2` = −1, denn −3 · 2 + (−1) = −7).

*Hinweis:* Der Rechner aus Folge 1 kennt kein `%`. Die Beispiele in diesem Abschnitt sind kleine C-Programme.

## 6. Wenn Modulo und Division schiefgehen

Zwei Fälle sind in C **nicht festgelegt** (undefined behavior):

**`a % 0` und `a / 0`.** Durch null teilen geht nicht, auch nicht den Rest. Unser Rechner meldet das vorher:

```
$ echo "7/0" | ./rechner
1:3: Fehler: Division durch null
```

**`INT64_MIN % -1`.** Das ist die Modulo-Version des Überlaufs von `INT64_MIN / -1` (siehe Abschnitt 7). Mathematisch ist der Rest 0, aber der Standard erklärt den ganzen Ausdruck für undefiniert, weil `a / b` nicht darstellbar ist und `%` auf `/` aufbaut.

Was dann wirklich passiert, hängt vom Prozessor ab. Auf x86-64 rechnet der Befehl `idiv` Quotient und Rest in einem Schritt und löst in beiden Fällen eine Ausnahme aus: Das Programm bricht mit `SIGFPE` („Floating point exception“, obwohl gar keine Kommazahl im Spiel ist) ab. Das ist auf der x86-Seite dokumentiert, hier nicht nachgemessen. Auf ARM64 (hier gemessen, `-O0`, Werte über `volatile`) gibt es keine Ausnahme, und es kommen scheinbar vernünftige Zahlen heraus:

```
INT64_MIN % -1  ->  0
7 % 0           ->  7
```

Darauf darf man sich nicht verlassen: Derselbe Quelltext verhält sich je nach Prozessor und Optimierungsstufe anders. Wer so etwas abfangen will, prüft vorher:

```c
if (b == 0 || (a == INT64_MIN && b == -1)) { /* Fehler melden */ }
```

Unser Rechner macht das für `/` genauso (`b == 0` und `INT64_MIN / -1`).

## 7. Die eine Zahl zu viel

Es gibt 8 Minuszahlen (−8 bis −1), aber nur 7 Pluszahlen (1 bis 7), denn die 0 belegt ein Muster der „positiven“ Hälfte. +8 gibt es nicht.

Darum geht das hier nicht:

```
$ echo "-9223372036854775808" | ./rechner
1:2: Fehler: Zahl 9223372036854775808 passt nicht in 64 Bit
```

Der Lexer sieht zwei Tokens: das Minus und die Zahl `9223372036854775808`. Und die ist um 1 zu groß. Mit einem kleinen Umweg klappt es:

```
$ echo "-9223372036854775807-1" | ./rechner
-9223372036854775808
```

In C wird das übrigens genauso gemacht. In `stdint.h` (glibc) steht, vereinfacht:

```c
#define INT64_MIN (-9223372036854775807L - 1)
```

**Zum Weiterdenken (nicht im Video):** Die Asymmetrie erzeugt auch den einzigen Überlauf bei einer Division. (Dass dasselbe Paar bei `%` ebenfalls Ärger macht, steht in Abschnitt 6.) Die kleinste Zahl geteilt durch −1 ergäbe +9223372036854775808, und das passt nicht:

```
$ echo "(-9223372036854775807-1)/-1" | ./rechner
1:25: Fehler: Überlauf bei /
```

## 8. Kleine Zahlen in KI-Modellen

Das 4-Bit-Rad ist keine reine Übung. Ein Sprachmodell besteht aus Milliarden von Zahlen (Gewichten). Normalerweise braucht jede 16 Bit:

- 70 Milliarden × 16 Bit = 140 GB
- 70 Milliarden × 4 Bit = 35 GB

Das Verkleinern heißt **Quantisierung**. Bei 4 Bit hat jede Zahl nur noch die 16 Felder unseres Rads. Dazu kommt ein Maßstab (eine Kommazahl pro Gruppe von Gewichten), mit dem die kleinen Zahlen wieder groß gerechnet werden, zum Beispiel −3 × 0,02 = −0,06.

Es gibt sogar Modelle, die mit nur drei Werten auskommen: −1, 0 und 1, zum Beispiel BitNet b1.58 ([Ma u. a. 2024, „The Era of 1-bit LLMs“](https://arxiv.org/abs/2402.17764)).

## Wie geht es weiter?

In Folge 2 baut der Parser einen AST (abstrakten Syntaxbaum), und gerechnet wird erst, wenn der Baum fertig ist.
