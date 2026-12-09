/* Folge 3: der abstrakte Syntaxbaum (AST), jetzt für ganze Programme.
 * Ein Programm ist eine Liste von Anweisungen (verkettet über "naechste").
 * Jede Anweisung hat höchstens einen Ausdruck als Kind (links).
 * Ablauf: erst den ganzen Baum prüfen (pruefen), dann ausführen (ausfuehren). */
#ifndef AST_H
#define AST_H
#include <stdint.h>

typedef enum {
    /* Ausdrücke (wie in Folge 2, dazu VARIABLE und MODULO) */
    ZAHL_KNOTEN, VARIABLE, PLUS, MINUS, MAL, GETEILT, MODULO, VORZEICHEN,
    /* Anweisungen (neu in Folge 3) */
    ANMELDUNG,      /* int64 name;  oder  int64 name = ausdruck; */
    ZUWEISUNG,      /* name = ausdruck; */
    AUSGABE         /* print(ausdruck); */
} Knotenart;

typedef struct Knoten {
    Knotenart art;
    int64_t wert;                  /* nur bei ZAHL_KNOTEN */
    char *name;                    /* bei VARIABLE, ANMELDUNG, ZUWEISUNG */
    struct Knoten *links, *rechts; /* VORZEICHEN und Anweisungen haben nur links (ANMELDUNG evtl. keins) */
    struct Knoten *naechste;       /* nächste Anweisung im Programm */
    int zeile, spalte;             /* Position für Fehlermeldungen */
} Knoten;

Knoten *neue_zahl(int64_t wert, int zeile, int spalte);
Knoten *neue_variable(char *name, int zeile, int spalte);
Knoten *neuer_knoten(Knotenart art, Knoten *links, Knoten *rechts, int zeile, int spalte);
Knoten *neue_anweisung(Knotenart art, char *name, Knoten *ausdruck, int zeile, int spalte);
void    baum_freigeben(Knoten *k);          /* ein Knoten mit seinen Kindern */
void    programm_freigeben(Knoten *erste);  /* alle Anweisungen */

int  pruefen(const Knoten *programm);       /* Prüfdurchgang: 1 = alles gut, 0 = Fehler (schon gemeldet) */
int  ausfuehren(const Knoten *programm);    /* der Tree-Walker: 1 = gut, 0 = Laufzeitfehler */
void programm_zeigen(const Knoten *programm);     /* --baum: als Text */
void programm_graphviz(const Knoten *programm);   /* -d: als Graphviz-Datei */

#endif
