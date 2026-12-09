/* Folge 3: die Symboltabelle als verkettete Liste. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "symbole.h"

static Symbol *erstes, *letztes;   /* in Reihenfolge der Anmeldung, damit --variablen sie so zeigt */

Symbol *symbol_suchen(const char *name)
{
    for (Symbol *s = erstes; s; s = s->naechstes)
        if (strcmp(s->name, name) == 0)
            return s;
    return NULL;
}

Symbol *symbol_anlegen(const char *name, int zeile)
{
    Symbol *s = calloc(1, sizeof *s);             /* calloc: wert ist 0 */
    if (!s || !(s->name = strdup(name))) { perror("Speicher"); exit(1); }
    s->zeile = zeile;
    if (letztes) letztes->naechstes = s; else erstes = s;
    letztes = s;
    return s;
}

void symbole_leeren(void)
{
    while (erstes) {
        Symbol *s = erstes;
        erstes = s->naechstes;
        free(s->name);
        free(s);
    }
    letztes = NULL;
}

void symbole_zeigen(void)
{
    printf("Name         Wert\n");
    for (Symbol *s = erstes; s; s = s->naechstes)
        printf("%-12s %lld\n", s->name, (long long)s->wert);
}
