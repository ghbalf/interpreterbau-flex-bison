#!/bin/sh
# Folge 4: Regressionstests für QuasiC. Die Tests aus Folge 3 bleiben; zwei Syntaxfehler nennen
# jetzt mehr erwartete Tokens (if, while, '{', '!'). Neue Tests ab "Folge 4". Aufruf: ./test.sh (oder make test)
fehler=0
anzahl=0
vergleiche() {  # vergleiche "Name" "erwartet" "erhalten"
    anzahl=$((anzahl + 1))
    if [ "$3" = "$2" ]; then echo "ok    $1"
    else echo "FEHLT $1"; echo "      erwartet:"; echo "$2"; echo "      erhalten:"; echo "$3"; fehler=1; fi
}
pruefe() {  # pruefe "Skript" "erwartete Ausgabe (stdout+stderr)" [Schalter]
    vergleiche "$3 $1" "$2" "$(printf '%s\n' "$1" | ./quasic $3 2>&1 | tr -d '\r')"   # tr: Windows schreibt \r\n
}

# Rechnen wie in Folge 1 und 2, jetzt als Anweisung print(…);
pruefe "print(2*(3+4));"           "14"
pruefe "print(1+2*3);"             "7"
pruefe "print(10-4-3);"            "3"
pruefe "print(-7/2);"              "-3"
pruefe "print(--5);"               "5"
pruefe "print(7/0);"               "1:9: Fehler: Division durch null"
pruefe "print(9223372036854775807+1);" "1:26: Fehler: Überlauf bei +"

# Neu: Modulo
pruefe "print(7 % 2);"             "1"
pruefe "print(-7 % 2);"            "-1"
pruefe "print(2 + 7 % 4 * 2);"     "8"
pruefe "print(7 % 0);"             "1:11: Fehler: Modulo durch null"
pruefe "int64 x = -9223372036854775807 - 1; print(x % -1);" "1:45: Fehler: Überlauf bei %"

# Neu: anmelden, zuweisen, ausgeben
pruefe "int64 x = 5; print(x);"    "5"
pruefe "int x = 5; print(x);"      "5"                 # int ist dasselbe wie int64
pruefe "int64 umfang; print(umfang);" "0"              # ohne Startwert: 0
pruefe "int64 x = 1; x = x + 1; x = x * 10; print(x);" "20"
pruefe "int64 a = 2; int64 b = a * a; a = 0; print(b);" "4"   # b behält seinen Wert
pruefe "int64 _Breite_2 = 3; print(_Breite_2);" "3"     # Namen wie in C
pruefe "int64 printer = 1; print(printer);" "1"         # Schlüsselwort nur als ganzes Wort
pruefe "$(printf 'int64 x = 4; // Kommentar\n// noch einer\nprint(x); // 4')" "4"
pruefe ""                          ""                  # leeres Skript

# Neu: erst prüfen, dann rechnen. Bei einem Fehler wird gar nichts ausgeführt.
pruefe "$(printf 'print(1);\nprint(y);')"            "2:7: Fehler: unbekannte Variable y"
pruefe "$(printf 'y = 3;')"                          "1:1: Fehler: unbekannte Variable y"
pruefe "$(printf 'int64 x;\nint64 x = 2;')"          "2:7: Fehler: x ist schon angemeldet (Zeile 1)"
pruefe "int64 x = x + 1;"                            "1:11: Fehler: unbekannte Variable x"
pruefe "$(printf 'print(a);\nprint(b);\nb = a;')"    "1:7: Fehler: unbekannte Variable a
2:7: Fehler: unbekannte Variable b
3:1: Fehler: unbekannte Variable b
3:5: Fehler: unbekannte Variable a"                  # alle Fehler, nicht nur der erste
pruefe "$(printf 'print(x);\nint64 x = 1;')"         "1:7: Fehler: unbekannte Variable x"   # erst anmelden, dann benutzen

# Laufzeitfehler: was davor lief, bleibt stehen
pruefe "$(printf 'print(1);\nprint(1/0);\nprint(3);')" "1
2:9: Fehler: Division durch null"

# Syntaxfehler: weiterlesen nach dem nächsten ;, nichts ausführen
pruefe "print(1)"                  "1:9: Fehler: unerwartet Dateiende, erwartet ';'"
pruefe "$(printf 'int64 = 3;\nprint(1);')" "1:7: Fehler: unerwartet '=', erwartet Name"
pruefe "$(printf 'print(1);\nint64 x = $;\nprint(2);')" "2:11: Fehler: unbekanntes Zeichen '\$'
2:12: Fehler: unerwartet ';', erwartet Zahl oder Name oder '-' oder '!' oder '('"
pruefe "print(99999999999999999999);" "1:7: Fehler: Zahl 99999999999999999999 passt nicht in 64 Bit"
pruefe "print(3.5);"               "1:7: Fehler: Zahlen mit Nachkommastellen kennt QuasiC noch nicht: 3.5"
pruefe "3;"                        "1:1: Fehler: unerwartet Zahl, erwartet Dateiende oder Name oder int64 oder print oder if oder while oder '{'"

# Schalter --variablen und --baum
pruefe "int64 b = 6; int64 h = 7; int64 f; f = b * h;" "Name         Wert
b            6
h            7
f            42" --variablen
pruefe "int64 f = 2 * (3 + 4); print(f % 4);" "int64 f =
└── *
    ├── 2
    └── +
        ├── 3
        └── 4
print
└── %
    ├── f
    └── 4
2" --baum

# ---- Folge 4 ----
# Vergleiche ergeben 1 oder 0, <=> ergibt -1, 0 oder 1
pruefe "print(1 < 2); print(2 < 1); print(2 <= 2); print(3 > 2); print(2 >= 3);" "1
0
1
1
0"
pruefe "print(5 == 5); print(5 != 5); print(-3 < 2);" "1
0
1"
pruefe "print(1 <=> 2); print(2 <=> 2); print(9 <=> 2);" "-1
0
1"
pruefe "print(1 + 1 <=> 2); print(1 <=> 2 < 0);" "0
1"                                                     # <=> bindet schwächer als +, stärker als <
pruefe "print(1 < 2 == 2 > 1); print(2 + 3 * 4 == 14);" "1
1"
# && || ! wie in C: Ergebnis 1 oder 0, rechts nur, wenn nötig (Kurzschluss)
pruefe "print(2 && 3); print(2 && 0); print(0 || 7); print(0 || 0);" "1
0
1
0"
pruefe "print(0 && 1/0); print(1 || 1/0);" "0
1"                                                     # 1/0 wird gar nicht gerechnet
pruefe "print(1 && 1/0);" "1:14: Fehler: Division durch null"
pruefe "print(!0); print(!7); print(!!7); print(!(1 < 2));" "1
0
1
0"
pruefe "print(1 || 0 && 0);" "1"                       # && bindet stärker als ||
pruefe "int64 x = 3; print(x >= 1 && x <= 5);" "1"

# if, else, else if
pruefe "int64 x = 7; if (x % 2 == 0) { print(0); } else { print(1); }" "1"
pruefe "int64 x = 8; if (x % 2 == 0) { print(0); } else { print(1); }" "0"
pruefe "if (0) { print(1); }" ""
pruefe "if (-5) { print(1); }" "1"                     # jede Zahl außer 0 ist wahr
pruefe "int64 x = -4; if (x > 0) { print(1); } else if (x < 0) { print(-1); } else { print(0); }" "-1"
pruefe "int64 x = 0; if (x > 0) { print(1); } else if (x < 0) { print(-1); } else { print(0); }" "0"
pruefe "if (1) { if (0) { print(1); } else { print(2); } }" "2"

# while: Fibonacci, das Ziel der Folge
vergleiche "beispiele/fibonacci.qc" "1 1 2 3 5 8 13 21 34 55 89" \
           "$(./quasic beispiele/fibonacci.qc 2>&1 | tr -d '\r' | tr '\n' ' ' | sed 's/ $//')"
pruefe "while (0) { print(1); }" ""
pruefe "int64 x = 0; while (x < 3) { x = x + 1; } print(x);" "3"
pruefe "int64 i = 0; int64 n = 0; while (i < 3) { int64 j = 0; while (j < 4) { n = n + 1; j = j + 1; } i = i + 1; } print(n);" "12"
pruefe "int64 x = 4; while (x > 0) { x = x - 2; print(10 / x); }" "5
1:52: Fehler: Division durch null"                     # Laufzeitfehler mitten in der Schleife

# Blöcke und Gültigkeitsbereich
pruefe "{ int64 x = 1; print(x); }" "1"
pruefe "{ int64 x = 1; } print(x);" "1:24: Fehler: unbekannte Variable x"
pruefe "{ int64 x = 1; } { int64 x = 2; print(x); }" "2"     # nach der } ist der Name wieder frei
pruefe "int64 x = 1; { int64 x = 2; }" "1:22: Fehler: x ist schon angemeldet (Zeile 1)"   # verdecken verboten
pruefe "int64 x = 1; { x = 2; } print(x);" "2"                # äußere Variable ändern geht
pruefe "{ }" ""
pruefe "int64 i = 0; while (i < 3) { int64 quadrat = i * i; print(quadrat); i = i + 1; }" "0
1
4"                                                     # jede Runde ein neues quadrat
pruefe "int64 a = 1; { int64 b = 2; } int64 c = 3;" "Name         Wert
a            1
c            3" --variablen

# Syntaxfehler: geschweifte Klammern sind Pflicht
pruefe "if (1) print(1);"          "1:8: Fehler: unerwartet print, erwartet '{'"
pruefe "while (1) print(1);"       "1:11: Fehler: unerwartet print, erwartet '{'"
pruefe "{ print(1); "              "1:13: Fehler: unerwartet Dateiende, erwartet Name oder int64 oder print oder if oder while oder '{' oder '}'"
pruefe "print(1 & 2);"             "1:9: Fehler: unbekanntes Zeichen '&'
1:11: Fehler: unerwartet Zahl"

# --spur: jede ausgeführte Anweisung, mit neuem Wert und Ergebnis der Bedingung
pruefe "$(printf 'int64 x = 2;\nwhile (x > 0) {\n    int64 halb = x / 2;\n    x = x - 1;\n}\nprint(x);')" "Zeile 1: int64 x = 2                → x = 2
Zeile 2: while (x > 0)              → wahr
Zeile 3: int64 halb = x / 2         → halb = 1
Zeile 4: x = x - 1                  → x = 1
Zeile 5: }                          → weg: halb
Zeile 2: while (x > 0)              → wahr
Zeile 3: int64 halb = x / 2         → halb = 0
Zeile 4: x = x - 1                  → x = 0
Zeile 5: }                          → weg: halb
Zeile 2: while (x > 0)              → falsch
Zeile 6: print(x)
0" --spur
pruefe "$(printf 'int64 x = 0;\nif (x > 0) { print(1); }\nelse if (!(x < 0 || x > 9)) { print(2 * (x - -1)); }')" "Zeile 1: int64 x = 0                → x = 0
Zeile 2: if (x > 0)                 → falsch
Zeile 3: else if (!(x < 0 || x > 9)) → wahr
Zeile 3: print(2 * (x - -1))
2" --spur

# --baum mit if
pruefe "if (1 == 1) { int64 y = 3; } else { print(2); }" "if
├── ==
│   ├── 1
│   └── 1
├── dann: Block
│   └── int64 y =
│       └── 3
└── sonst: Block
    └── print
        └── 2" --baum

# Skript aus einer Datei: Fehlermeldungen beginnen mit dem Dateinamen, wie bei GCC
vergleiche "beispiele/flaeche.qc" "42
26" "$(./quasic beispiele/flaeche.qc 2>&1 | tr -d '\r')"
vergleiche "beispiele/tippfehler.qc" "beispiele/tippfehler.qc:7:7: Fehler: unbekannte Variable hohe" \
           "$(./quasic beispiele/tippfehler.qc 2>&1 | tr -d '\r')"
./quasic beispiele/tippfehler.qc >/dev/null 2>&1
vergleiche "Rückgabewert bei Fehler" "1" "$?"

echo "$anzahl Tests"
exit $fehler
