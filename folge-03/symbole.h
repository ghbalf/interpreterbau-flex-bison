/* Folge 3: die Symboltabelle. Sie merkt sich zu jedem Variablennamen den Wert
 * und die Zeile, in der die Variable angemeldet wurde.
 * Bewusst einfach: eine verkettete Liste. Bei einer Handvoll Variablen ist das schnell genug. */
#ifndef SYMBOLE_H
#define SYMBOLE_H
#include <stdint.h>

typedef struct Symbol {
    char *name;
    int64_t wert;
    int zeile;                 /* wo angemeldet */
    struct Symbol *naechstes;
} Symbol;

Symbol *symbol_suchen(const char *name);                  /* NULL = unbekannt */
Symbol *symbol_anlegen(const char *name, int zeile);      /* Startwert 0 */
void    symbole_leeren(void);
void    symbole_zeigen(void);                             /* --variablen */

#endif
