/* Folge 4.1 (unverändert aus Folge 4): die Symboltabelle. Eine verkettete Liste wie in Folge 3.1.
 * Neu sind die Blöcke: Am Anfang eines Blocks merkt man sich das letzte Symbol (mark),
 * am Ende schneidet symbols_truncate alles ab, was danach angemeldet wurde.
 * Die Liste arbeitet also wie ein Stapel. */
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

void symbols_truncate(SymbolTable *t, Symbol *mark)
{
    Symbol *s = mark ? mark->next : t->first;     /* mark == NULL: der Block begann bei leerer Tabelle */
    while (s) {
        Symbol *next = s->next;
        free(s->name);
        free(s);
        s = next;
    }
    if (mark) mark->next = NULL; else t->first = NULL;
    t->last = mark;
}

void symbols_show(const SymbolTable *t)
{
    printf("Name         Wert\n");
    for (Symbol *s = t->first; s; s = s->next)
        printf("%-12s %lld\n", s->name, (long long)s->value);
}
