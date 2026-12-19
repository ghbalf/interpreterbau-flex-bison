#!/bin/sh
# Folge 3.1: Regressionstests (unverändert aus Folge 3) für QuasiC. Aufruf: ./test.sh (oder make test)
fehler=0
anzahl=0
vergleiche() {  # vergleiche "Name" "erwartet" "erhalten"
    anzahl=$((anzahl + 1))
    if [ "$3" = "$2" ]; then echo "ok    $1"
    else echo "FEHLT $1"; echo "      erwartet:"; echo "$2"; echo "      erhalten:"; echo "$3"; fehler=1; fi
}
pruefe() {  # pruefe "Programm" "erwartete Ausgabe (stdout+stderr)" [Schalter]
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
pruefe ""                          ""                  # leeres Programm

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
2:12: Fehler: unerwartet ';', erwartet Zahl oder Name oder '-' oder '('"
pruefe "print(99999999999999999999);" "1:7: Fehler: Zahl 99999999999999999999 passt nicht in 64 Bit"
pruefe "print(3.5);"               "1:7: Fehler: Zahlen mit Nachkommastellen kennt QuasiC noch nicht: 3.5"
pruefe "3;"                        "1:1: Fehler: unerwartet Zahl, erwartet Dateiende oder Name oder int64 oder print"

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

# Programm aus einer Datei: Fehlermeldungen beginnen mit dem Dateinamen, wie bei GCC
vergleiche "beispiele/flaeche.qc" "42
26" "$(./quasic beispiele/flaeche.qc 2>&1 | tr -d '\r')"
vergleiche "beispiele/tippfehler.qc" "beispiele/tippfehler.qc:7:7: Fehler: unbekannte Variable hohe" \
           "$(./quasic beispiele/tippfehler.qc 2>&1 | tr -d '\r')"
./quasic beispiele/tippfehler.qc >/dev/null 2>&1
vergleiche "Rückgabewert bei Fehler" "1" "$?"

echo "$anzahl Tests"
exit $fehler
