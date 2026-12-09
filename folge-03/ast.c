/* Folge 3: Knoten anlegen, das Programm prüfen, ausführen (der Tree-Walker) und anzeigen. */
#include <stdio.h>
#include <stdlib.h>
#include "ast.h"
#include "ausgabe.h"
#include "symbole.h"

static Knoten *anlegen(Knotenart art, int zeile, int spalte)
{
    Knoten *k = calloc(1, sizeof *k);
    if (!k) { perror("calloc"); exit(1); }
    k->art = art;
    k->zeile = zeile;
    k->spalte = spalte;
    return k;
}

Knoten *neue_zahl(int64_t wert, int zeile, int spalte)
{
    Knoten *k = anlegen(ZAHL_KNOTEN, zeile, spalte);
    k->wert = wert;
    return k;
}

Knoten *neue_variable(char *name, int zeile, int spalte)
{
    Knoten *k = anlegen(VARIABLE, zeile, spalte);
    k->name = name;                 /* der Lexer hat den Namen schon kopiert */
    return k;
}

Knoten *neuer_knoten(Knotenart art, Knoten *links, Knoten *rechts, int zeile, int spalte)
{
    Knoten *k = anlegen(art, zeile, spalte);
    k->links = links;
    k->rechts = rechts;
    return k;
}

Knoten *neue_anweisung(Knotenart art, char *name, Knoten *ausdruck, int zeile, int spalte)
{
    Knoten *k = anlegen(art, zeile, spalte);
    k->name = name;
    k->links = ausdruck;
    return k;
}

void baum_freigeben(Knoten *k)
{
    if (!k) return;
    baum_freigeben(k->links);
    baum_freigeben(k->rechts);
    free(k->name);
    free(k);
}

void programm_freigeben(Knoten *erste)
{
    while (erste) {
        Knoten *n = erste->naechste;
        baum_freigeben(erste);
        erste = n;
    }
}

/* ---- Der Prüfdurchgang: erst prüfen, dann rechnen ----
 * Läuft einmal über alle Anweisungen, bevor irgendetwas ausgeführt wird.
 * Er führt eine eigene Symboltabelle nur mit Namen (Werte braucht er nicht)
 * und meldet ALLE Fehler, nicht nur den ersten. */

static void ausdruck_pruefen(const Knoten *k)
{
    if (!k) return;
    if (k->art == VARIABLE && !symbol_suchen(k->name))
        melde(k->zeile, k->spalte, "unbekannte Variable %s", k->name);
    ausdruck_pruefen(k->links);
    ausdruck_pruefen(k->rechts);
}

int pruefen(const Knoten *programm)
{
    int vorher = fehler_anzahl;
    for (const Knoten *a = programm; a; a = a->naechste) {
        const Symbol *s = a->name ? symbol_suchen(a->name) : NULL;
        if (a->art == ANMELDUNG && s)
            melde(a->zeile, a->spalte, "%s ist schon angemeldet (Zeile %d)", a->name, s->zeile);
        if (a->art == ZUWEISUNG && !s)
            melde(a->zeile, a->spalte, "unbekannte Variable %s", a->name);
        ausdruck_pruefen(a->links);
        if (a->art == ANMELDUNG && !s)    /* erst nach dem Ausdruck eintragen: int64 x = x; ist ein Fehler */
            symbol_anlegen(a->name, a->zeile);
    }
    symbole_leeren();                     /* beim Ausführen entsteht die Tabelle neu, Zeile für Zeile */
    return fehler_anzahl == vorher;
}

/* ---- Der Tree-Walker ---- */

static int fehler(const Knoten *k, const char *text)
{
    melde(k->zeile, k->spalte, "%s", text);
    return 0;
}

static int auswerten(const Knoten *k, int64_t *ergebnis)
{
    int64_t links, rechts;

    switch (k->art) {
    case ZAHL_KNOTEN:
        *ergebnis = k->wert;
        return 1;
    case VARIABLE:                        /* neu: den Wert aus der Symboltabelle holen */
        *ergebnis = symbol_suchen(k->name)->wert;   /* gibt es sicher: der Prüfdurchgang hat es geprüft */
        return 1;
    default:
        break;
    }
    if (!auswerten(k->links, &links))
        return 0;
    if (k->art == VORZEICHEN) {
        if (links == INT64_MIN)
            return fehler(k, "Überlauf bei Vorzeichenwechsel");
        *ergebnis = -links;
        return 1;
    }
    if (!auswerten(k->rechts, &rechts))
        return 0;

    switch (k->art) {
    case PLUS:
        if (__builtin_add_overflow(links, rechts, ergebnis)) return fehler(k, "Überlauf bei +");
        return 1;
    case MINUS:
        if (__builtin_sub_overflow(links, rechts, ergebnis)) return fehler(k, "Überlauf bei -");
        return 1;
    case MAL:
        if (__builtin_mul_overflow(links, rechts, ergebnis)) return fehler(k, "Überlauf bei *");
        return 1;
    case GETEILT:
    case MODULO:                          /* neu: Rest, dieselben Fallen wie beim Teilen */
        if (rechts == 0)
            return fehler(k->rechts, k->art == GETEILT ? "Division durch null" : "Modulo durch null");
        if (links == INT64_MIN && rechts == -1)
            return fehler(k, k->art == GETEILT ? "Überlauf bei /" : "Überlauf bei %");
        *ergebnis = k->art == GETEILT ? links / rechts : links % rechts;
        return 1;
    default:
        return fehler(k, "unbekannter Knoten");
    }
}

int ausfuehren(const Knoten *programm)
{
    for (const Knoten *a = programm; a; a = a->naechste) {
        int64_t wert = 0;                 /* ohne Startwert: 0 */
        if (a->links && !auswerten(a->links, &wert))
            return 0;                     /* Laufzeitfehler: hier anhalten */
        switch (a->art) {
        case ANMELDUNG: symbol_anlegen(a->name, a->zeile)->wert = wert; break;
        case ZUWEISUNG: symbol_suchen(a->name)->wert = wert;            break;
        case AUSGABE:   printf("%lld\n", (long long)wert);              break;
        default:        return fehler(a, "unbekannte Anweisung");
        }
    }
    return 1;
}

/* ---- Anzeigen ---- */

static void zeile_zeigen(const Knoten *k)
{
    switch (k->art) {
    case ZAHL_KNOTEN: printf("%lld\n", (long long)k->wert); break;
    case VARIABLE:    printf("%s\n", k->name); break;
    case PLUS:        printf("+\n"); break;
    case MINUS:       printf("-\n"); break;
    case MAL:         printf("*\n"); break;
    case GETEILT:     printf("/\n"); break;
    case MODULO:      printf("%%\n"); break;
    case VORZEICHEN:  printf("- (Vorzeichen)\n"); break;
    case ANMELDUNG:   printf(k->links ? "int64 %s =\n" : "int64 %s\n", k->name); break;
    case ZUWEISUNG:   printf("%s =\n", k->name); break;
    case AUSGABE:     printf("print\n"); break;
    }
}

/* einrueckung: was links vor den Kindern steht ("│   " oder "    " je Ebene) */
static void kinder_zeigen(const Knoten *k, char *einrueckung, size_t laenge)
{
    const Knoten *kinder[2] = { k->links, k->rechts };
    int anzahl = k->rechts ? 2 : (k->links ? 1 : 0);

    for (int i = 0; i < anzahl; i++) {
        int letztes = (i == anzahl - 1);
        printf("%s%s", einrueckung, letztes ? "└── " : "├── ");
        zeile_zeigen(kinder[i]);
        size_t neu = laenge + snprintf(einrueckung + laenge, 1024 - laenge, "%s",
                                       letztes ? "    " : "│   ");
        kinder_zeigen(kinder[i], einrueckung, neu);
        einrueckung[laenge] = '\0';
    }
}

void programm_zeigen(const Knoten *programm)
{
    char einrueckung[1024] = "";
    for (const Knoten *a = programm; a; a = a->naechste) {   /* je Anweisung ein kleiner Baum */
        zeile_zeigen(a);
        kinder_zeigen(a, einrueckung, 0);
    }
}

static int graphviz_knoten(const Knoten *k, int *nummer)
{
    int nr = ++*nummer;
    switch (k->art) {
    case ZAHL_KNOTEN:
        printf("  n%d [label=\"%lld\", shape=box, style=filled, fillcolor=\"#ffe9a8\"];\n", nr, (long long)k->wert);
        break;
    case VARIABLE:
        printf("  n%d [label=\"%s\", shape=box, style=filled, fillcolor=\"#c8e6ff\"];\n", nr, k->name);
        break;
    case ANMELDUNG: printf("  n%d [label=\"int64 %s%s\", shape=note];\n", nr, k->name, k->links ? " =" : ""); break;
    case ZUWEISUNG: printf("  n%d [label=\"%s =\", shape=note];\n", nr, k->name); break;
    case AUSGABE:   printf("  n%d [label=\"print\", shape=note];\n", nr); break;
    default: {
        static const char *zeichen[] = { [PLUS] = "+", [MINUS] = "-", [MAL] = "*", [GETEILT] = "/",
                                         [MODULO] = "%", [VORZEICHEN] = "-" };
        printf("  n%d [label=\"%s\", shape=circle];\n", nr, zeichen[k->art]);
    }
    }
    if (k->links)  printf("  n%d -> n%d;\n", nr, graphviz_knoten(k->links, nummer));
    if (k->rechts) printf("  n%d -> n%d;\n", nr, graphviz_knoten(k->rechts, nummer));
    return nr;
}

void programm_graphviz(const Knoten *programm)
{
    int nummer = 1;
    printf("digraph ast {\n  ordering=out;\n  node [fontname=\"DejaVu Sans Mono\"];\n");
    printf("  n1 [label=\"Programm\", shape=box, style=rounded];\n");
    for (const Knoten *a = programm; a; a = a->naechste)
        printf("  n1 -> n%d;\n", graphviz_knoten(a, &nummer));
    printf("}\n");
}
