/* Folge 4.1: was im Interpreter-Objekt steckt. Nur für die Dateien von QuasiC selbst;
 * wer QuasiC einbindet, braucht nur quasic.h.
 * Neu gegenüber Folge 4: for, ++ und --, += -= *= /= %=, break und continue,
 * last und redo, ein Block als Wert. */
#ifndef INTERNAL_H
#define INTERNAL_H
#include <stdint.h>
#include "quasic.h"

/* ---- der AST ---- */
typedef enum {
    /* Ausdrücke */
    NODE_NUMBER, NODE_VARIABLE, NODE_ADD, NODE_SUB, NODE_MUL, NODE_DIV, NODE_MOD, NODE_NEG,
    NODE_LESS, NODE_LESS_EQUAL, NODE_GREATER, NODE_GREATER_EQUAL,   /* <  <=  >  >=  (neu) */
    NODE_EQUAL, NODE_NOT_EQUAL,                                     /* ==  !=  (neu) */
    NODE_COMPARE,                                                   /* <=>  (neu) */
    NODE_AND, NODE_OR, NODE_NOT,                                    /* &&  ||  ! */
    NODE_PRE_INC, NODE_PRE_DEC, NODE_POST_INC, NODE_POST_DEC,       /* ++x --x x++ x--  (neu, name) */
    /* NODE_BLOCK kann auch ein Ausdruck sein: { …; last wert; }  (neu, is_expression) */
    /* Anweisungen */
    NODE_DECLARE,   /* int64 name;  oder  int64 name = ausdruck; */
    NODE_ASSIGN,    /* name = ausdruck;  oder  name += ausdruck; (op = NODE_ADD, neu) */
    NODE_STEP,      /* x++; ++x; x--; --x; als Anweisung: left = der ++/--Ausdruck (neu) */
    NODE_PRINT,     /* print(ausdruck); */
    NODE_BLOCK,     /* { anweisungen } */
    NODE_IF,        /* if (bedingung) { … } else … */
    NODE_WHILE,     /* while (bedingung) { … } */
    NODE_FOR,       /* for (start; bedingung; schritt) { … }  (neu) */
    NODE_LIST,      /* mehrere Anweisungen mit Komma im for-Kopf: i++, j--  (neu, nur zum Anzeigen) */
    NODE_BREAK, NODE_CONTINUE,     /* (neu) */
    NODE_LAST,      /* last;  oder  last wert;  left = der Wert (neu) */
    NODE_REDO       /* (neu) */
} NodeKind;

typedef struct Node {
    NodeKind kind;
    int64_t value;                 /* nur bei NODE_NUMBER */
    char *name;                    /* bei NODE_VARIABLE, NODE_DECLARE, NODE_ASSIGN */
    struct Node *left, *right;     /* Ausdrücke: die Operanden (NODE_NEG und NODE_NOT nur left).
                                      Anweisungen: left = der Ausdruck (NODE_DECLARE evtl. keiner).
                                      NODE_IF, NODE_WHILE: left = Bedingung, right = Block */
    struct Node *else_part;        /* nur NODE_IF: der else-Teil, ein Block oder ein if; sonst NULL */
    struct Node *statements;       /* NODE_BLOCK, NODE_LIST: die erste Anweisung (dann weiter über next) */
    struct Node *init, *update;    /* nur NODE_FOR: Start und Schritt (Listen über next, evtl. NULL);
                                      left = Bedingung (NULL = wahr), right = Block */
    NodeKind op;                   /* nur NODE_ASSIGN: NODE_ADD bei +=, … ; NODE_NUMBER bei = */
    int is_expression;             /* nur NODE_BLOCK: steht, wo ein Wert gebraucht wird */
    struct Node *next;             /* nächste Anweisung im Skript bzw. im Block */
    int line, column;              /* Position für Fehlermeldungen */
    int end_line;                  /* nur NODE_BLOCK: Zeile der schließenden } (für --spur) */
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
/* Ein gelesenes Skript: die Liste der Anweisungen und der Name für Fehlermeldungen.
 * Beim Ausführen wird es nur gelesen, nie verändert. */
struct QuasiCScript {
    Node *first;
    char *name;                    /* eigene Kopie; NULL = ohne Namen */
};

struct QuasiC {
    SymbolTable symbols;           /* die Variablen; bleiben über mehrere Läufe erhalten */
    Node *first;                   /* das Skript, das der Parser gerade liest */
    unsigned options;              /* QUASIC_SHOW_… */
    const char *filename;          /* für Fehlermeldungen; NULL = ohne Namen */
    int error_count;               /* Fehler im laufenden Lauf */
    int line, column;              /* Position des Lexers */
    int64_t last_value;            /* der Wert von last wert; auf dem Weg zum Block (neu) */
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
Node *new_block(Node *statements, int line, int column, int end_line);
Node *new_if(Node *condition, Node *then_block, Node *else_part, int line, int column);
Node *new_while(Node *condition, Node *body, int line, int column);
Node *new_for(Node *init, Node *condition, Node *update, Node *body, int line, int column);
Node *new_list(Node *first, int line, int column);
void  free_tree(Node *n);
void  free_script(Node *first);
int   check_script(QuasiC *q, const Node *script);  /* Prüfdurchgang: 1 = alles gut */
int   run_script(QuasiC *q, const Node *script);    /* Tree-Walker: 1 = gut, 0 = Laufzeitfehler */
void  show_script(const Node *script);       /* --baum */
void  graphviz_script(const Node *script);   /* -d */

/* symbols.c */
Symbol *symbol_find(const SymbolTable *t, const char *name);       /* NULL = unbekannt */
Symbol *symbol_add(SymbolTable *t, const char *name, int line);    /* Startwert 0 */
void    symbols_clear(SymbolTable *t);
void    symbols_truncate(SymbolTable *t, Symbol *mark);  /* alles nach mark löschen (Blockende) */
void    symbols_show(const SymbolTable *t);                         /* --variablen */

#endif
