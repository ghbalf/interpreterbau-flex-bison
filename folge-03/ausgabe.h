/* Folge 3: Schalter für die sichtbaren Ausgaben und die Fehlermeldungen. */
#ifndef AUSGABE_H
#define AUSGABE_H

extern int zeige_tokens;     /* -t: Token-Strom */
extern int zeige_schritte;   /* -r: jede Reduktion des Parsers (und welcher Knoten entsteht) */
extern int zeige_baum;       /* --baum: der AST als Text */
extern int zeige_graphviz;   /* -d: der AST als Graphviz */
extern int zeige_variablen;  /* --variablen: die Symboltabelle am Ende */

extern const char *dateiname;   /* steht vor jeder Fehlermeldung, wie bei GCC; NULL bei stdin */
extern int fehler_anzahl;       /* alle gemeldeten Fehler (Lexer, Parser, Prüfung, Ausführung) */

/* Fehler melden: "datei.qc:8:7: Fehler: …" und mitzählen. */
void melde(int zeile, int spalte, const char *format, ...)
#ifdef __GNUC__
    __attribute__((format(printf, 3, 4)))
#endif
    ;

#endif
