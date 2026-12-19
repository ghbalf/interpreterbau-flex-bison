/* Folge 3.1: was im Interpreter-Objekt steckt. Nur für die Dateien von QuasiC selbst;
 * wer QuasiC einbindet, braucht nur quasic.h.
 *
 * Früher (Folge 3) waren das globale Variablen in quasic.y, quasic.l und symbole.c.
 * Jetzt hängt alles an struct QuasiC, und jede Funktion bekommt es mit, wie "this" in C++. */
#ifndef INTERNAL_H
#define INTERNAL_H
#include <stdint.h>
#include "quasic.h"

/* ---- der AST (wie Folge 3, Namen jetzt englisch) ---- */
typedef enum {
    /* Ausdrücke */
    NODE_NUMBER, NODE_VARIABLE, NODE_ADD, NODE_SUB, NODE_MUL, NODE_DIV, NODE_MOD, NODE_NEG,
    /* Anweisungen */
    NODE_DECLARE,   /* int64 name;  oder  int64 name = ausdruck; */
    NODE_ASSIGN,    /* name = ausdruck; */
    NODE_PRINT      /* print(ausdruck); */
} NodeKind;

typedef struct Node {
    NodeKind kind;
    int64_t value;                 /* nur bei NODE_NUMBER */
    char *name;                    /* bei NODE_VARIABLE, NODE_DECLARE, NODE_ASSIGN */
    struct Node *left, *right;     /* NODE_NEG und Anweisungen haben nur left (NODE_DECLARE evtl. keins) */
    struct Node *next;             /* nächste Anweisung im Programm */
    int line, column;              /* Position für Fehlermeldungen */
} Node;

/* ---- die Symboltabelle (verkettete Liste, wie Folge 3) ---- */
typedef struct Symbol {
    char *name;
    int64_t value;
    int line;                      /* wo angemeldet */
    struct Symbol *next;
} Symbol;

typedef struct {
    Symbol *first, *last;          /* in Reihenfolge der Anmeldung, damit --variablen sie so zeigt */
} SymbolTable;

/* ---- der Interpreter ---- */
struct QuasiC {
    SymbolTable symbols;           /* die Variablen; bleiben über mehrere Läufe erhalten */
    Node *first, *last;            /* das gerade gelesene Programm */
    unsigned options;              /* QUASIC_SHOW_… */
    const char *filename;          /* für Fehlermeldungen; NULL bei stdin */
    int error_count;               /* Fehler im laufenden Lauf */
    int line, column;              /* Position des Lexers */
};

/* Fehler melden: "datei.qc:8:7: Fehler: …" und mitzählen. */
void report(QuasiC *q, int line, int column, const char *format, ...)
#ifdef __GNUC__
    __attribute__((format(printf, 4, 5)))
#endif
    ;

/* ast.c */
Node *new_number(int64_t value, int line, int column);
Node *new_variable(char *name, int line, int column);
Node *new_node(NodeKind kind, Node *left, Node *right, int line, int column);
Node *new_statement(NodeKind kind, char *name, Node *expression, int line, int column);
void  free_tree(Node *n);
void  free_program(Node *first);
int   check_program(QuasiC *q);          /* Prüfdurchgang: 1 = alles gut */
int   run_program(QuasiC *q);            /* Tree-Walker: 1 = gut, 0 = Laufzeitfehler */
void  show_program(const Node *program);      /* --baum */
void  graphviz_program(const Node *program);  /* -d */

/* symbols.c */
Symbol *symbol_find(const SymbolTable *t, const char *name);       /* NULL = unbekannt */
Symbol *symbol_add(SymbolTable *t, const char *name, int line);    /* Startwert 0 */
void    symbols_clear(SymbolTable *t);
void    symbols_show(const SymbolTable *t);                         /* --variablen */

#endif
