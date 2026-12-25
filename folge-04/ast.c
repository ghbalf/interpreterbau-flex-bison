/* Folge 4: Knoten anlegen, das Skript prüfen, ausführen (der Tree-Walker) und anzeigen.
 * Neu gegenüber Folge 3.1:
 *   - Vergleiche (<  <=  >  >=  ==  !=  <=>) und && || !
 *   - Anweisungen, die andere Anweisungen enthalten: Block, if, while.
 *     Darum arbeiten Prüfen und Ausführen jetzt rekursiv über Anweisungslisten.
 *   - Gültigkeitsbereich: Was in einem Block angemeldet wird, gilt nur bis zu seiner }.
 *   - --spur: jede ausgeführte Anweisung mit Zeile, Text und neuem Wert. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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

Node *new_block(Node *statements, int line, int column, int end_line)
{
    Node *n = make_node(NODE_BLOCK, line, column);
    n->statements = statements;
    n->end_line = end_line;
    return n;
}

Node *new_if(Node *condition, Node *then_block, Node *else_part, int line, int column)
{
    Node *n = new_node(NODE_IF, condition, then_block, line, column);
    n->else_part = else_part;
    return n;
}

Node *new_while(Node *condition, Node *body, int line, int column)
{
    return new_node(NODE_WHILE, condition, body, line, column);
}

void free_tree(Node *n)
{
    if (!n) return;
    free_tree(n->left);
    free_tree(n->right);
    free_tree(n->else_part);
    free_script(n->statements);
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
 * Interpreter schon kennt (aus einem früheren Lauf mit demselben Objekt).
 * Blöcke behandelt er wie der Tree-Walker: Am Ende eines Blocks fallen seine Namen weg. */

static void check_expression(QuasiC *q, const SymbolTable *names, const Node *n)
{
    if (!n) return;
    if (n->kind == NODE_VARIABLE && !symbol_find(names, n->name))
        report(q, n->line, n->column, "unbekannte Variable %s", n->name);
    check_expression(q, names, n->left);
    check_expression(q, names, n->right);
}

static void check_statements(QuasiC *q, SymbolTable *names, const Node *first);

static void check_statement(QuasiC *q, SymbolTable *names, const Node *a)
{
    switch (a->kind) {
    case NODE_BLOCK: {
        Symbol *mark = names->last;             /* was vor dem Block bekannt war, bleibt */
        check_statements(q, names, a->statements);
        symbols_truncate(names, mark);          /* der Rest gilt nur im Block */
        break;
    }
    case NODE_IF:
        check_expression(q, names, a->left);
        check_statement(q, names, a->right);
        if (a->else_part) check_statement(q, names, a->else_part);
        break;
    case NODE_WHILE:
        check_expression(q, names, a->left);
        check_statement(q, names, a->right);
        break;
    default: {
        const Symbol *s = a->name ? symbol_find(names, a->name) : NULL;
        /* Auch ein Name aus einem äußeren Block zählt: Verdecken ist verboten (wie in C#). */
        if (a->kind == NODE_DECLARE && s)
            report(q, a->line, a->column, "%s ist schon angemeldet (Zeile %d)", a->name, s->line);
        if (a->kind == NODE_ASSIGN && !s)
            report(q, a->line, a->column, "unbekannte Variable %s", a->name);
        check_expression(q, names, a->left);
        if (a->kind == NODE_DECLARE && !s)    /* erst nach dem Ausdruck eintragen: int64 x = x; ist ein Fehler */
            symbol_add(names, a->name, a->line);
    }
    }
}

static void check_statements(QuasiC *q, SymbolTable *names, const Node *first)
{
    for (const Node *a = first; a; a = a->next)
        check_statement(q, names, a);
}

int check_script(QuasiC *q, const Node *script)
{
    int before = q->error_count;
    SymbolTable names = { 0 };
    for (const Symbol *s = q->symbols.first; s; s = s->next)
        symbol_add(&names, s->name, s->line);
    check_statements(q, &names, script);
    symbols_clear(&names);
    return q->error_count == before;
}

/* ---- Ausdrücke als Text, für --spur ----
 * Klammern nur, wo sie nötig sind. Dafür bekommt jeder Operator eine Stufe wie in der
 * Grammatik (quasic.y): je höher, desto stärker bindet er. */

static int level(NodeKind kind)
{
    switch (kind) {
    case NODE_OR:            return 1;
    case NODE_AND:           return 2;
    case NODE_EQUAL: case NODE_NOT_EQUAL: return 3;
    case NODE_LESS: case NODE_LESS_EQUAL: case NODE_GREATER: case NODE_GREATER_EQUAL: return 4;
    case NODE_COMPARE:       return 5;
    case NODE_ADD: case NODE_SUB: return 6;
    case NODE_MUL: case NODE_DIV: case NODE_MOD: return 7;
    case NODE_NEG: case NODE_NOT: return 8;
    default:                 return 9;    /* Zahl, Variable */
    }
}

static const char *operator_text(NodeKind kind)
{
    switch (kind) {
    case NODE_ADD: return "+";   case NODE_SUB: return "-";   case NODE_MUL: return "*";
    case NODE_DIV: return "/";   case NODE_MOD: return "%";   case NODE_NEG: return "-";
    case NODE_LESS: return "<";  case NODE_LESS_EQUAL: return "<=";
    case NODE_GREATER: return ">"; case NODE_GREATER_EQUAL: return ">=";
    case NODE_EQUAL: return "=="; case NODE_NOT_EQUAL: return "!=";
    case NODE_COMPARE: return "<=>";
    case NODE_AND: return "&&";  case NODE_OR: return "||";   case NODE_NOT: return "!";
    default: return "?";
    }
}

/* Text an buffer anhängen; wird es zu lang, wird abgeschnitten. */
static void add_text(char *buffer, size_t size, const char *text)
{
    size_t used = strlen(buffer);
    if (used + 1 < size) snprintf(buffer + used, size - used, "%s", text);
}

/* minimum: so stark muss der Ausdruck binden, damit er ohne Klammern dastehen darf */
static void expression_text(char *buffer, size_t size, const Node *n, int minimum)
{
    int own = level(n->kind);
    char number[32];
    if (own < minimum) add_text(buffer, size, "(");
    switch (n->kind) {
    case NODE_NUMBER:
        snprintf(number, sizeof number, "%lld", (long long)n->value);
        add_text(buffer, size, number);
        break;
    case NODE_VARIABLE:
        add_text(buffer, size, n->name);
        break;
    case NODE_NEG:
    case NODE_NOT:
        add_text(buffer, size, operator_text(n->kind));
        expression_text(buffer, size, n->left, own);
        break;
    default:                                  /* zweistellig, linksassoziativ: a - b - c = (a - b) - c */
        expression_text(buffer, size, n->left, own);
        add_text(buffer, size, " ");
        add_text(buffer, size, operator_text(n->kind));
        add_text(buffer, size, " ");
        expression_text(buffer, size, n->right, own + 1);
    }
    if (own < minimum) add_text(buffer, size, ")");
}

/* Die Spur-Zeile einer Anweisung: "Zeile 6: int64 summe = a + b" */
static void statement_text(char *buffer, size_t size, const Node *a, int is_else_if)
{
    buffer[0] = '\0';
    switch (a->kind) {
    case NODE_DECLARE:
        add_text(buffer, size, "int64 ");
        add_text(buffer, size, a->name);
        if (a->left) add_text(buffer, size, " = ");
        break;
    case NODE_ASSIGN:
        add_text(buffer, size, a->name);
        add_text(buffer, size, " = ");
        break;
    case NODE_PRINT: add_text(buffer, size, "print("); break;
    case NODE_IF:    add_text(buffer, size, is_else_if ? "else if (" : "if ("); break;
    case NODE_WHILE: add_text(buffer, size, "while ("); break;
    default: break;
    }
    if (a->left) expression_text(buffer, size, a->left, 0);
    if (a->kind == NODE_PRINT || a->kind == NODE_IF || a->kind == NODE_WHILE)
        add_text(buffer, size, ")");
}

static void trace(const QuasiC *q, const Node *a, int is_else_if, const char *result)
{
    if (!(q->options & QUASIC_SHOW_TRACE)) return;
    char text[256];
    statement_text(text, sizeof text, a, is_else_if);
    if (result) printf("Zeile %d: %-26s → %s\n", a->line, text, result);
    else        printf("Zeile %d: %s\n", a->line, text);
}

/* ---- Der Tree-Walker ---- */

static int fail(QuasiC *q, const Node *n, const char *text)
{
    report(q, n->line, n->column, "%s", text);
    return 0;
}

/* Der eine Vergleich, aus dem < <= > >= gebaut sind: -1, 0 oder 1.
 * Später (Klassen) kann hier eine eigene Vergleichsfunktion stehen, wie IComparable in C#. */
static int compare(int64_t left, int64_t right)
{
    return (left > right) - (left < right);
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

    switch (n->kind) {                    /* einstellig, und && || mit Kurzschluss */
    case NODE_NEG:
        if (left == INT64_MIN)
            return fail(q, n, "Überlauf bei Vorzeichenwechsel");
        *result = -left;
        return 1;
    case NODE_NOT:
        *result = !left;
        return 1;
    case NODE_AND:                        /* links falsch: rechts wird gar nicht gerechnet */
        if (!left) { *result = 0; return 1; }
        if (!evaluate(q, n->right, &right)) return 0;
        *result = right != 0;
        return 1;
    case NODE_OR:                         /* links wahr: rechts wird gar nicht gerechnet */
        if (left) { *result = 1; return 1; }
        if (!evaluate(q, n->right, &right)) return 0;
        *result = right != 0;
        return 1;
    default:
        break;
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
    case NODE_COMPARE:       *result = compare(left, right);       return 1;
    case NODE_LESS:          *result = compare(left, right) < 0;   return 1;
    case NODE_LESS_EQUAL:    *result = compare(left, right) <= 0;  return 1;
    case NODE_GREATER:       *result = compare(left, right) > 0;   return 1;
    case NODE_GREATER_EQUAL: *result = compare(left, right) >= 0;  return 1;
    case NODE_EQUAL:         *result = left == right;              return 1;
    case NODE_NOT_EQUAL:     *result = left != right;              return 1;
    default:
        return fail(q, n, "unbekannter Knoten");
    }
}

static int run_statements(QuasiC *q, const Node *first);

/* Ein Block: Am Ende fallen seine Variablen weg, auch nach einem Laufzeitfehler. */
static int run_block(QuasiC *q, const Node *block)
{
    Symbol *mark = q->symbols.last;
    int ok = run_statements(q, block->statements);
    if ((q->options & QUASIC_SHOW_TRACE) && ok && q->symbols.last != mark) {
        char names[256] = "weg:";
        for (const Symbol *s = mark ? mark->next : q->symbols.first; s; s = s->next) {
            add_text(names, sizeof names, " ");
            add_text(names, sizeof names, s->name);
        }
        printf("Zeile %d: %-26s → %s\n", block->end_line, "}", names);
    }
    symbols_truncate(&q->symbols, mark);
    return ok;
}

static int run_statement(QuasiC *q, const Node *a, int is_else_if)
{
    int64_t value = 0;                    /* ohne Startwert: 0 */
    char shown[300];

    switch (a->kind) {
    case NODE_BLOCK:
        return run_block(q, a);
    case NODE_IF:
        if (!evaluate(q, a->left, &value)) return 0;
        trace(q, a, is_else_if, value ? "wahr" : "falsch");
        if (value)        return run_block(q, a->right);
        if (!a->else_part) return 1;
        if (a->else_part->kind == NODE_IF) return run_statement(q, a->else_part, 1);   /* else if */
        return run_block(q, a->else_part);
    case NODE_WHILE:
        for (;;) {                        /* Bedingung, Block, zurück zur Bedingung … */
            if (!evaluate(q, a->left, &value)) return 0;
            trace(q, a, 0, value ? "wahr" : "falsch");
            if (!value) return 1;
            if (!run_block(q, a->right)) return 0;
        }
    default:
        break;
    }

    if (a->left && !evaluate(q, a->left, &value))
        return 0;                         /* Laufzeitfehler: hier anhalten */
    snprintf(shown, sizeof shown, "%s = %lld", a->name ? a->name : "", (long long)value);
    switch (a->kind) {
    case NODE_DECLARE:
        trace(q, a, 0, shown);
        symbol_add(&q->symbols, a->name, a->line)->value = value;
        return 1;
    case NODE_ASSIGN:
        trace(q, a, 0, shown);
        symbol_find(&q->symbols, a->name)->value = value;
        return 1;
    case NODE_PRINT:
        trace(q, a, 0, NULL);
        printf("%lld\n", (long long)value);
        return 1;
    default:
        return fail(q, a, "unbekannte Anweisung");
    }
}

static int run_statements(QuasiC *q, const Node *first)
{
    for (const Node *a = first; a; a = a->next)
        if (!run_statement(q, a, 0))
            return 0;
    return 1;
}

int run_script(QuasiC *q, const Node *script)
{
    return run_statements(q, script);     /* die oberste Ebene ist kein Block: ihre Variablen bleiben */
}

/* ---- Anzeigen (--baum und -d) ----
 * Die Kinder eines Knotens: bei Ausdrücken left und right, bei if Bedingung, dann-Block
 * und else-Teil, bei einem Block alle seine Anweisungen. */

static int child_count(const Node *n)
{
    int count = 0;
    if (n->kind == NODE_BLOCK) {
        for (const Node *s = n->statements; s; s = s->next) count++;
        return count;
    }
    return (n->left != NULL) + (n->right != NULL) + (n->else_part != NULL);
}

/* Das i-te Kind. role: bei if "dann" bzw. "sonst", sonst NULL */
static const Node *child(const Node *n, int i, const char **role)
{
    *role = NULL;
    if (n->kind == NODE_BLOCK) {
        const Node *s = n->statements;
        while (i-- > 0) s = s->next;
        return s;
    }
    const Node *all[3] = { n->left, n->right, n->else_part };
    int found = 0;
    for (int k = 0; k < 3; k++) {
        if (!all[k]) continue;
        if (found++ == i) {
            if (n->kind == NODE_IF && k == 1) *role = "dann";
            if (n->kind == NODE_IF && k == 2) *role = "sonst";
            return all[k];
        }
    }
    return NULL;
}

static void show_line(const Node *n, const char *role)
{
    if (role) printf("%s: ", role);
    switch (n->kind) {
    case NODE_NUMBER:   printf("%lld\n", (long long)n->value); break;
    case NODE_VARIABLE: printf("%s\n", n->name); break;
    case NODE_NEG:      printf("- (Vorzeichen)\n"); break;
    case NODE_DECLARE:  printf(n->left ? "int64 %s =\n" : "int64 %s\n", n->name); break;
    case NODE_ASSIGN:   printf("%s =\n", n->name); break;
    case NODE_PRINT:    printf("print\n"); break;
    case NODE_BLOCK:    printf("Block\n"); break;
    case NODE_IF:       printf("if\n"); break;
    case NODE_WHILE:    printf("while\n"); break;
    default:            printf("%s\n", operator_text(n->kind)); break;
    }
}

/* indent: was links vor den Kindern steht ("│   " oder "    " je Ebene) */
static void show_children(const Node *n, char *indent, size_t length)
{
    int count = child_count(n);
    for (int i = 0; i < count; i++) {
        const char *role;
        const Node *c = child(n, i, &role);
        int last = (i == count - 1);
        printf("%s%s", indent, last ? "└── " : "├── ");
        show_line(c, role);
        size_t longer = length + snprintf(indent + length, 1024 - length, "%s", last ? "    " : "│   ");
        show_children(c, indent, longer);
        indent[length] = '\0';
    }
}

void show_script(const Node *script)
{
    char indent[1024] = "";
    for (const Node *a = script; a; a = a->next) {   /* je Anweisung ein kleiner Baum */
        show_line(a, NULL);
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
    case NODE_BLOCK:   printf("  n%d [label=\"Block\", shape=box, style=rounded];\n", nr); break;
    case NODE_IF:      printf("  n%d [label=\"if\", shape=diamond];\n", nr); break;
    case NODE_WHILE:   printf("  n%d [label=\"while\", shape=diamond];\n", nr); break;
    case NODE_NEG:     printf("  n%d [label=\"-\", shape=circle];\n", nr); break;
    default:           printf("  n%d [label=\"%s\", shape=circle];\n", nr, operator_text(n->kind)); break;
    }
    int count = child_count(n);
    for (int i = 0; i < count; i++) {
        const char *role;
        const Node *c = child(n, i, &role);
        int target = graphviz_node(c, number);
        if (role) printf("  n%d -> n%d [label=\"%s\"];\n", nr, target, role);
        else      printf("  n%d -> n%d;\n", nr, target);
    }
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
