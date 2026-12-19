/* Folge 3.1: Knoten anlegen, das Skript prüfen, ausführen (der Tree-Walker) und anzeigen.
 * Inhaltlich wie Folge 3. Neu: Prüfen und Ausführen bekommen den Interpreter q mit,
 * statt auf globale Variablen zuzugreifen. */
#include <stdio.h>
#include <stdlib.h>
#include "internal.h"

static Node *make_node(NodeKind kind, int line, int column)
{
    Node *n = calloc(1, sizeof *n);
    if (!n) { perror("calloc"); exit(1); }
    n->kind = kind;
    n->line = line;
    n->column = column;
    return n;
}

Node *new_number(int64_t value, int line, int column)
{
    Node *n = make_node(NODE_NUMBER, line, column);
    n->value = value;
    return n;
}

Node *new_variable(char *name, int line, int column)
{
    Node *n = make_node(NODE_VARIABLE, line, column);
    n->name = name;                 /* der Lexer hat den Namen schon kopiert */
    return n;
}

Node *new_node(NodeKind kind, Node *left, Node *right, int line, int column)
{
    Node *n = make_node(kind, line, column);
    n->left = left;
    n->right = right;
    return n;
}

Node *new_statement(NodeKind kind, char *name, Node *expression, int line, int column)
{
    Node *n = make_node(kind, line, column);
    n->name = name;
    n->left = expression;
    return n;
}

void free_tree(Node *n)
{
    if (!n) return;
    free_tree(n->left);
    free_tree(n->right);
    free(n->name);
    free(n);
}

void free_script(Node *first)
{
    while (first) {
        Node *n = first->next;
        free_tree(first);
        first = n;
    }
}

/* ---- Der Prüfdurchgang: erst prüfen, dann rechnen ----
 * Er führt eine eigene Tabelle nur mit Namen. Sie beginnt mit den Variablen, die der
 * Interpreter schon kennt (aus einem früheren Lauf mit demselben Objekt). */

static void check_expression(QuasiC *q, const SymbolTable *names, const Node *n)
{
    if (!n) return;
    if (n->kind == NODE_VARIABLE && !symbol_find(names, n->name))
        report(q, n->line, n->column, "unbekannte Variable %s", n->name);
    check_expression(q, names, n->left);
    check_expression(q, names, n->right);
}

int check_script(QuasiC *q, const Node *script)
{
    int before = q->error_count;
    SymbolTable names = { 0 };
    for (const Symbol *s = q->symbols.first; s; s = s->next)
        symbol_add(&names, s->name, s->line);
    for (const Node *a = script; a; a = a->next) {
        const Symbol *s = a->name ? symbol_find(&names, a->name) : NULL;
        if (a->kind == NODE_DECLARE && s)
            report(q, a->line, a->column, "%s ist schon angemeldet (Zeile %d)", a->name, s->line);
        if (a->kind == NODE_ASSIGN && !s)
            report(q, a->line, a->column, "unbekannte Variable %s", a->name);
        check_expression(q, &names, a->left);
        if (a->kind == NODE_DECLARE && !s)    /* erst nach dem Ausdruck eintragen: int64 x = x; ist ein Fehler */
            symbol_add(&names, a->name, a->line);
    }
    symbols_clear(&names);
    return q->error_count == before;
}

/* ---- Der Tree-Walker ---- */

static int fail(QuasiC *q, const Node *n, const char *text)
{
    report(q, n->line, n->column, "%s", text);
    return 0;
}

static int evaluate(QuasiC *q, const Node *n, int64_t *result)
{
    int64_t left, right;

    switch (n->kind) {
    case NODE_NUMBER:
        *result = n->value;
        return 1;
    case NODE_VARIABLE:                   /* den Wert aus der Symboltabelle dieses Interpreters holen */
        *result = symbol_find(&q->symbols, n->name)->value;   /* gibt es sicher: geprüft */
        return 1;
    default:
        break;
    }
    if (!evaluate(q, n->left, &left))
        return 0;
    if (n->kind == NODE_NEG) {
        if (left == INT64_MIN)
            return fail(q, n, "Überlauf bei Vorzeichenwechsel");
        *result = -left;
        return 1;
    }
    if (!evaluate(q, n->right, &right))
        return 0;

    switch (n->kind) {
    case NODE_ADD:
        if (__builtin_add_overflow(left, right, result)) return fail(q, n, "Überlauf bei +");
        return 1;
    case NODE_SUB:
        if (__builtin_sub_overflow(left, right, result)) return fail(q, n, "Überlauf bei -");
        return 1;
    case NODE_MUL:
        if (__builtin_mul_overflow(left, right, result)) return fail(q, n, "Überlauf bei *");
        return 1;
    case NODE_DIV:
    case NODE_MOD:
        if (right == 0)
            return fail(q, n->right, n->kind == NODE_DIV ? "Division durch null" : "Modulo durch null");
        if (left == INT64_MIN && right == -1)
            return fail(q, n, n->kind == NODE_DIV ? "Überlauf bei /" : "Überlauf bei %");
        *result = n->kind == NODE_DIV ? left / right : left % right;
        return 1;
    default:
        return fail(q, n, "unbekannter Knoten");
    }
}

int run_script(QuasiC *q, const Node *script)
{
    for (const Node *a = script; a; a = a->next) {
        int64_t value = 0;                /* ohne Startwert: 0 */
        if (a->left && !evaluate(q, a->left, &value))
            return 0;                     /* Laufzeitfehler: hier anhalten */
        switch (a->kind) {
        case NODE_DECLARE: symbol_add(&q->symbols, a->name, a->line)->value = value; break;
        case NODE_ASSIGN:  symbol_find(&q->symbols, a->name)->value = value;        break;
        case NODE_PRINT:   printf("%lld\n", (long long)value);                      break;
        default:           return fail(q, a, "unbekannte Anweisung");
        }
    }
    return 1;
}

/* ---- Anzeigen (unverändert, braucht keinen Zustand) ---- */

static void show_line(const Node *n)
{
    switch (n->kind) {
    case NODE_NUMBER:   printf("%lld\n", (long long)n->value); break;
    case NODE_VARIABLE: printf("%s\n", n->name); break;
    case NODE_ADD:      printf("+\n"); break;
    case NODE_SUB:      printf("-\n"); break;
    case NODE_MUL:      printf("*\n"); break;
    case NODE_DIV:      printf("/\n"); break;
    case NODE_MOD:      printf("%%\n"); break;
    case NODE_NEG:      printf("- (Vorzeichen)\n"); break;
    case NODE_DECLARE:  printf(n->left ? "int64 %s =\n" : "int64 %s\n", n->name); break;
    case NODE_ASSIGN:   printf("%s =\n", n->name); break;
    case NODE_PRINT:    printf("print\n"); break;
    }
}

/* indent: was links vor den Kindern steht ("│   " oder "    " je Ebene) */
static void show_children(const Node *n, char *indent, size_t length)
{
    const Node *children[2] = { n->left, n->right };
    int count = n->right ? 2 : (n->left ? 1 : 0);

    for (int i = 0; i < count; i++) {
        int last = (i == count - 1);
        printf("%s%s", indent, last ? "└── " : "├── ");
        show_line(children[i]);
        size_t longer = length + snprintf(indent + length, 1024 - length, "%s", last ? "    " : "│   ");
        show_children(children[i], indent, longer);
        indent[length] = '\0';
    }
}

void show_script(const Node *script)
{
    char indent[1024] = "";
    for (const Node *a = script; a; a = a->next) {   /* je Anweisung ein kleiner Baum */
        show_line(a);
        show_children(a, indent, 0);
    }
}

static int graphviz_node(const Node *n, int *number)
{
    int nr = ++*number;
    switch (n->kind) {
    case NODE_NUMBER:
        printf("  n%d [label=\"%lld\", shape=box, style=filled, fillcolor=\"#ffe9a8\"];\n", nr, (long long)n->value);
        break;
    case NODE_VARIABLE:
        printf("  n%d [label=\"%s\", shape=box, style=filled, fillcolor=\"#c8e6ff\"];\n", nr, n->name);
        break;
    case NODE_DECLARE: printf("  n%d [label=\"int64 %s%s\", shape=note];\n", nr, n->name, n->left ? " =" : ""); break;
    case NODE_ASSIGN:  printf("  n%d [label=\"%s =\", shape=note];\n", nr, n->name); break;
    case NODE_PRINT:   printf("  n%d [label=\"print\", shape=note];\n", nr); break;
    default: {
        static const char *const symbol[] = { [NODE_ADD] = "+", [NODE_SUB] = "-", [NODE_MUL] = "*", [NODE_DIV] = "/",
                                        [NODE_MOD] = "%", [NODE_NEG] = "-" };
        printf("  n%d [label=\"%s\", shape=circle];\n", nr, symbol[n->kind]);
    }
    }
    if (n->left)  printf("  n%d -> n%d;\n", nr, graphviz_node(n->left, number));
    if (n->right) printf("  n%d -> n%d;\n", nr, graphviz_node(n->right, number));
    return nr;
}

void graphviz_script(const Node *script)
{
    int number = 1;
    printf("digraph ast {\n  ordering=out;\n  node [fontname=\"DejaVu Sans Mono\"];\n");
    printf("  n1 [label=\"Skript\", shape=box, style=rounded];\n");
    for (const Node *a = script; a; a = a->next)
        printf("  n1 -> n%d;\n", graphviz_node(a, &number));
    printf("}\n");
}
