# Folge 4.1: Wie springt man heraus?

*In Arbeit. Das Video und das Begleitdokument kommen noch.*

Neu gegenüber Folge 4: `for` (jeder Teil darf fehlen, Start und Schritt dürfen Listen mit Komma sein), `++` und `--` (vorn und hinten), `+=`, `-=`, `*=`, `/=`, `%=`, mehrere Namen in einer Anmeldung (`int64 a = 1, b = 2;`), `break` und `continue` für Schleifen, `last` und `redo` für allein stehende Blöcke und ein Block als Wert (`int64 x = { …; last 42; };`).

Eine Änderung gegenüber Folge 4: `--` ist jetzt ein eigener Operator. `print(--5);` ist darum wie in C ein Fehler. Minus minus fünf schreibt man `- -5`.

```sh
make test
./quasic beispiele/primzahlen.qc
./quasic --spur beispiele/halbieren.qc
./quasic beispiele/block_wert.qc
```
