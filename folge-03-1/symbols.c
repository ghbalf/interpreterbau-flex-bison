/* Folge 3.1: die Symboltabelle. Wie in Folge 3 eine verkettete Liste,
 * aber nicht mehr global: Jede Funktion bekommt die Tabelle, mit der sie arbeiten soll. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "internal.h"

Symbol *symbol_find(const SymbolTable *t, const char *name)
{
    for (Symbol *s = t->first; s; s = s->next)
        if (strcmp(s->name, name) == 0)
            return s;
    return NULL;
}

Symbol *symbol_add(SymbolTable *t, const char *name, int line)
{
    Symbol *s = calloc(1, sizeof *s);             /* calloc: value ist 0 */
    if (!s || !(s->name = strdup(name))) { perror("Speicher"); exit(1); }
    s->line = line;
    if (t->last) t->last->next = s; else t->first = s;
    t->last = s;
    return s;
}

void symbols_clear(SymbolTable *t)
{
    while (t->first) {
        Symbol *s = t->first;
        t->first = s->next;
        free(s->name);
        free(s);
    }
    t->last = NULL;
}

void symbols_show(const SymbolTable *t)
{
    printf("Name         Wert\n");
    for (Symbol *s = t->first; s; s = s->next)
        printf("%-12s %lld\n", s->name, (long long)s->value);
}
