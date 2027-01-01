/* Folge 4.1: Knoten anlegen, das Skript prüfen, ausführen (der Tree-Walker) und anzeigen.
 * Neu gegenüber Folge 4:
 *   - for, ++ und --, += -= *= /= %=
 *   - Sprünge: break und continue (innerste Schleife), last und redo (innerster allein
 *     stehender Block; Körper von if, else, while und for zählen nicht mit).
 *     Der Tree-Walker reicht einen Sprung als Rückgabewert nach oben durch, bis ihn
 *     jemand auffängt: die Schleife bzw. der Block (siehe Flow).
 *   - ein Block als Wert: { …; last wert; } */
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

Node *new_list(Node *first, int line, int column)
{
    Node *n = make_node(NODE_LIST, line, column);
    n->statements = first;
    return n;
}

/* Start und Schritt mit mehreren Teilen (i++, j--) kommen in einen Listenknoten,
 * damit der Baum für jeden Teil des for-Kopfs genau ein Kind hat. */
static Node *as_one(Node *first)
{
    return first && first->next ? new_list(first, first->line, first->column) : first;
}

Node *new_for(Node *init, Node *condition, Node *update, Node *body, int line, int column)
{
    Node *n = new_node(NODE_FOR, condition, body, line, column);
    n->init = as_one(init);
    n->update = as_one(update);
    return n;
}

/* die Anweisungen eines for-Teils, ob einzeln oder als Liste */
static const Node *parts(const Node *n)
{
    return n && n->kind == NODE_LIST ? n->statements : n;
}

void free_tree(Node *n)
{
    if (!n) return;
    free_tree(n->left);
    free_tree(n->right);
    free_tree(n->else_part);
    free_script(n->statements);
    free_tree(n->init);
    free_tree(n->update);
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
 * Blöcke behandelt er wie der Tree-Walker: Am Ende eines Blocks fallen seine Namen weg.
 * Neu: Er merkt sich, wohin ein Sprung führen würde (Context), und meldet Sprünge ins Leere. */

typedef struct {
    int loops;                     /* wie viele Schleifen drumherum */
    int blocks;                    /* wie viele allein stehende Blöcke drumherum */
    int value_block;               /* 1: der innerste davon ist ein Block als Wert */
    int inside_value;              /* 1: irgendwo drumherum steht ein Block als Wert */
} Context;

static void check_statements(QuasiC *q, SymbolTable *names, const Node *first, Context context);
static void check_statement(QuasiC *q, SymbolTable *names, const Node *a, Context context);

/* Körper von if, else, while und for: eigener Gültigkeitsbereich, aber kein Sprungziel */
static void check_body(QuasiC *q, SymbolTable *names, const Node *block, Context context)
{
    Symbol *mark = names->last;
    check_statements(q, names, block->statements, context);
    symbols_truncate(names, mark);
}

static void check_expression(QuasiC *q, SymbolTable *names, const Node *n)
{
    if (!n) return;
    switch (n->kind) {
    case NODE_VARIABLE:
    case NODE_PRE_INC: case NODE_PRE_DEC: case NODE_POST_INC: case NODE_POST_DEC:
        if (!symbol_find(names, n->name))
            report(q, n->line, n->column, "unbekannte Variable %s", n->name);
        return;
    case NODE_BLOCK: {                          /* Block als Wert: Ziel für last und redo */
        Context inside = { 0, 1, 1, 1 };        /* break/continue wirken nicht über ihn hinaus */
        const Node *tail = n->statements;
        while (tail && tail->next) tail = tail->next;
        check_body(q, names, n, inside);
        if (!tail || tail->kind != NODE_LAST)      /* last ohne Wert meldet check_statement */
            report(q, n->line, n->column, "ein Block als Wert muss mit last wert; enden");
        return;
    }
    default:
        check_expression(q, names, n->left);
        check_expression(q, names, n->right);
    }
}

static void check_statement(QuasiC *q, SymbolTable *names, const Node *a, Context context)
{
    switch (a->kind) {
    case NODE_BLOCK:                            /* allein stehender Block: Ziel für last und redo */
        context.blocks++;
        context.value_block = 0;
        check_body(q, names, a, context);
        break;
    case NODE_IF:
        check_expression(q, names, a->left);
        check_body(q, names, a->right, context);
        if (a->else_part && a->else_part->kind == NODE_IF) check_statement(q, names, a->else_part, context);
        else if (a->else_part) check_body(q, names, a->else_part, context);
        break;
    case NODE_WHILE:
        check_expression(q, names, a->left);
        context.loops++;
        check_body(q, names, a->right, context);
        break;
    case NODE_FOR: {
        Symbol *mark = names->last;             /* eine Variable aus dem Kopf gilt nur in der Schleife */
        check_statements(q, names, parts(a->init), context);
        check_expression(q, names, a->left);
        check_statements(q, names, parts(a->update), context);
        context.loops++;
        check_body(q, names, a->right, context);
        symbols_truncate(names, mark);
        break;
    }
    case NODE_BREAK:
    case NODE_CONTINUE:
        if (!context.loops && context.inside_value)
            report(q, a->line, a->column, "%s kann einen Block als Wert nicht verlassen", a->kind == NODE_BREAK ? "break" : "continue");
        else if (!context.loops)
            report(q, a->line, a->column, "%s steht in keiner Schleife", a->kind == NODE_BREAK ? "break" : "continue");
        break;
    case NODE_REDO:
        if (!context.blocks)
            report(q, a->line, a->column, "redo steht in keinem allein stehenden Block");
        break;
    case NODE_LAST:
        if (!context.blocks)
            report(q, a->line, a->column, "last steht in keinem allein stehenden Block");
        else if (context.value_block && !a->left)
            report(q, a->line, a->column, "hier braucht last einen Wert: der Block steht, wo ein Wert gebraucht wird");
        else if (!context.value_block && a->left)
            report(q, a->line, a->column, "last mit Wert geht nur in einem Block, der einen Wert liefert");
        check_expression(q, names, a->left);
        break;
    case NODE_STEP:
    case NODE_PRINT:
        check_expression(q, names, a->left);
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

static void check_statements(QuasiC *q, SymbolTable *names, const Node *first, Context context)
{
    for (const Node *a = first; a; a = a->next)
        check_statement(q, names, a, context);
}

int check_script(QuasiC *q, const Node *script)
{
    int before = q->error_count;
    SymbolTable names = { 0 };
    Context outside = { 0, 0, 0, 0 };
    for (const Symbol *s = q->symbols.first; s; s = s->next)
        symbol_add(&names, s->name, s->line);
    check_statements(q, &names, script, outside);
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
    case NODE_PRE_INC: case NODE_PRE_DEC:
        add_text(buffer, size, n->kind == NODE_PRE_INC ? "++" : "--");
        add_text(buffer, size, n->name);
        break;
    case NODE_POST_INC: case NODE_POST_DEC:
        add_text(buffer, size, n->name);
        add_text(buffer, size, n->kind == NODE_POST_INC ? "++" : "--");
        break;
    case NODE_BLOCK:
        add_text(buffer, size, "{ … }");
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
        add_text(buffer, size, " ");
        if (a->op != NODE_NUMBER) add_text(buffer, size, operator_text(a->op));   /* += -= … */
        add_text(buffer, size, "= ");
        break;
    case NODE_PRINT: add_text(buffer, size, "print("); break;
    case NODE_IF:    add_text(buffer, size, is_else_if ? "else if (" : "if ("); break;
    case NODE_WHILE: add_text(buffer, size, "while ("); break;
    case NODE_FOR:   add_text(buffer, size, "for (…; "); break;
    case NODE_BREAK: add_text(buffer, size, "break"); break;
    case NODE_CONTINUE: add_text(buffer, size, "continue"); break;
    case NODE_REDO:  add_text(buffer, size, "redo"); break;
    case NODE_LAST:  add_text(buffer, size, a->left ? "last " : "last"); break;
    default: break;
    }
    if (a->left) expression_text(buffer, size, a->left, 0);
    if (a->kind == NODE_FOR)
        add_text(buffer, size, "; …)");
    if (a->kind == NODE_PRINT || a->kind == NODE_IF || a->kind == NODE_WHILE)
        add_text(buffer, size, ")");
}

/* Spur-Zeile "Zeile 6: text → ergebnis". Der Text wird auf 26 Zeichen aufgefüllt; gezählt
 * werden Zeichen, nicht Bytes (… und → sind in UTF-8 drei Bytes lang). */
static void trace_line(int line, const char *text, const char *result)
{
    int width = 0;
    for (const char *c = text; *c; c++)
        if ((*c & 0xC0) != 0x80) width++;          /* Folgebytes eines Zeichens nicht mitzählen */
    printf("Zeile %d: %s", line, text);
    if (result) printf("%*s → %s", width < 26 ? 26 - width : 0, "", result);
    printf("\n");
}

static void trace(const QuasiC *q, const Node *a, int is_else_if, const char *result)
{
    if (!(q->options & QUASIC_SHOW_TRACE)) return;
    char text[256];
    statement_text(text, sizeof text, a, is_else_if);
    trace_line(a->line, text, result);
}

/* ---- Der Tree-Walker ----
 * Eine Anweisung meldet zurück, wie es weitergeht. Bisher hieß das nur "gut" oder "Fehler";
 * jetzt kommen die Sprünge dazu. Jede Ebene reicht einen Sprung nach oben weiter, bis ihn
 * jemand auffängt: break und continue die innerste Schleife, last und redo den innersten
 * allein stehenden Block (oder den Block als Wert). */
typedef enum {
    FLOW_ERROR = 0,                /* Laufzeitfehler: alles anhalten */
    FLOW_NEXT,                     /* normal weiter mit der nächsten Anweisung */
    FLOW_BREAK, FLOW_CONTINUE,     /* unterwegs zur Schleife */
    FLOW_LAST, FLOW_REDO           /* unterwegs zum Block; der Wert von last steht in q->last_value */
} Flow;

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

/* + - * / % mit Überlaufprüfung; auch für x += … (dann steht in der Meldung "+=").
 * where: dort wird ein Überlauf gemeldet, divisor: dort eine Division durch null */
static int arithmetic(QuasiC *q, NodeKind op, int64_t left, int64_t right, int64_t *result,
                      const Node *where, const Node *divisor, int is_compound)
{
    char text[40];
    int overflow;
    switch (op) {
    case NODE_ADD: overflow = __builtin_add_overflow(left, right, result); break;
    case NODE_SUB: overflow = __builtin_sub_overflow(left, right, result); break;
    case NODE_MUL: overflow = __builtin_mul_overflow(left, right, result); break;
    case NODE_DIV:
    case NODE_MOD:
        if (right == 0)
            return fail(q, divisor, op == NODE_DIV ? "Division durch null" : "Modulo durch null");
        overflow = left == INT64_MIN && right == -1;
        if (!overflow) *result = op == NODE_DIV ? left / right : left % right;
        break;
    default:
        return fail(q, where, "unbekannter Knoten");
    }
    if (!overflow) return 1;
    snprintf(text, sizeof text, "Überlauf bei %s%s", operator_text(op), is_compound ? "=" : "");
    return fail(q, where, text);
}

static Flow run_block(QuasiC *q, const Node *block);

/* Ein allein stehender Block oder ein Block als Wert fängt last und redo auf:
 * redo fängt ihn von vorn an, last beendet ihn. */
static Flow run_target_block(QuasiC *q, const Node *block)
{
    for (;;) {
        Flow flow = run_block(q, block);
        if (flow == FLOW_REDO) continue;
        if (flow == FLOW_LAST) return FLOW_NEXT;
        return flow;
    }
}

static int evaluate(QuasiC *q, const Node *n, int64_t *result)
{
    int64_t left, right;
    Symbol *s;

    switch (n->kind) {
    case NODE_NUMBER:
        *result = n->value;
        return 1;
    case NODE_VARIABLE:                   /* den Wert aus der Symboltabelle dieses Interpreters holen */
        *result = symbol_find(&q->symbols, n->name)->value;   /* gibt es sicher: geprüft */
        return 1;
    case NODE_PRE_INC: case NODE_PRE_DEC: case NODE_POST_INC: case NODE_POST_DEC: {
        int up = n->kind == NODE_PRE_INC || n->kind == NODE_POST_INC;
        int64_t changed;
        s = symbol_find(&q->symbols, n->name);
        if (up ? __builtin_add_overflow(s->value, 1, &changed) : __builtin_sub_overflow(s->value, 1, &changed))
            return fail(q, n, up ? "Überlauf bei ++" : "Überlauf bei --");
        /* vorn: der neue Wert, hinten: der alte */
        *result = (n->kind == NODE_PRE_INC || n->kind == NODE_PRE_DEC) ? changed : s->value;
        s->value = changed;
        return 1;
    }
    case NODE_BLOCK:                      /* Block als Wert: läuft genau einmal, last liefert den Wert */
        switch (run_target_block(q, n)) {
        case FLOW_ERROR: return 0;
        case FLOW_NEXT:  *result = q->last_value; return 1;   /* der Prüfdurchgang verlangt last wert; am Ende */
        default:         return fail(q, n, "Sprung aus einem Block als Wert");   /* verhindert der Prüfdurchgang */
        }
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
    if (!evaluate(q, n->right, &right))   /* erst links, dann rechts: fest, wie in C# */
        return 0;

    switch (n->kind) {
    case NODE_ADD: case NODE_SUB: case NODE_MUL: case NODE_DIV: case NODE_MOD:
        return arithmetic(q, n->kind, left, right, result, n, n->right, 0);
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

static Flow run_statements(QuasiC *q, const Node *first);

/* --spur: welche Variablen an einer } wegfallen */
static void trace_gone(const QuasiC *q, int line, const char *text, const Symbol *mark)
{
    if (!(q->options & QUASIC_SHOW_TRACE) || q->symbols.last == mark) return;
    char names[256] = "weg:";
    for (const Symbol *s = mark ? mark->next : q->symbols.first; s; s = s->next) {
        add_text(names, sizeof names, " ");
        add_text(names, sizeof names, s->name);
    }
    trace_line(line, text, names);
}

/* Ein Block: Am Ende fallen seine Variablen weg, auch nach einem Sprung oder Laufzeitfehler. */
static Flow run_block(QuasiC *q, const Node *block)
{
    Symbol *mark = q->symbols.last;
    Flow flow = run_statements(q, block->statements);
    if (flow != FLOW_ERROR) trace_gone(q, block->end_line, "}", mark);
    symbols_truncate(&q->symbols, mark);
    return flow;
}

/* Körper einer Schleife: fängt break und continue auf. 1 = weiter mit der Schleife. */
static int loop_body(QuasiC *q, const Node *body, Flow *flow)
{
    *flow = run_block(q, body);
    if (*flow == FLOW_BREAK)    { *flow = FLOW_NEXT; return 0; }
    if (*flow == FLOW_CONTINUE) { *flow = FLOW_NEXT; return 1; }
    return *flow == FLOW_NEXT;             /* Fehler, last und redo: Schleife verlassen und weiterreichen */
}

static Flow run_statement(QuasiC *q, const Node *a, int is_else_if)
{
    int64_t value = 0;                    /* ohne Startwert: 0 */
    char shown[300];
    Flow flow;

    switch (a->kind) {
    case NODE_BLOCK:
        return run_target_block(q, a);
    case NODE_IF:
        if (!evaluate(q, a->left, &value)) return FLOW_ERROR;
        trace(q, a, is_else_if, value ? "wahr" : "falsch");
        if (value)        return run_block(q, a->right);
        if (!a->else_part) return FLOW_NEXT;
        if (a->else_part->kind == NODE_IF) return run_statement(q, a->else_part, 1);   /* else if */
        return run_block(q, a->else_part);
    case NODE_WHILE:
        for (;;) {                        /* Bedingung, Block, zurück zur Bedingung … */
            if (!evaluate(q, a->left, &value)) return FLOW_ERROR;
            trace(q, a, 0, value ? "wahr" : "falsch");
            if (!value) return FLOW_NEXT;
            if (!loop_body(q, a->right, &flow)) return flow;
        }
    case NODE_FOR: {                      /* Start, dann: Bedingung, Block, Schritt, zurück zur Bedingung … */
        Symbol *mark = q->symbols.last;   /* eine Variable aus dem Kopf gilt nur in der Schleife */
        flow = run_statements(q, parts(a->init));
        while (flow == FLOW_NEXT) {
            value = 1;                    /* leere Bedingung: wahr */
            if (a->left && !evaluate(q, a->left, &value)) { flow = FLOW_ERROR; break; }
            trace(q, a, 0, value ? "wahr" : "falsch");
            if (!value) break;
            if (!loop_body(q, a->right, &flow)) break;
            flow = run_statements(q, parts(a->update));   /* auch nach continue */
        }
        if (flow != FLOW_ERROR) trace_gone(q, a->line, "for zu Ende", mark);
        symbols_truncate(&q->symbols, mark);
        return flow;
    }
    case NODE_BREAK:
        trace(q, a, 0, "raus aus der Schleife");
        return FLOW_BREAK;
    case NODE_CONTINUE:
        trace(q, a, 0, "nächste Runde");
        return FLOW_CONTINUE;
    case NODE_REDO:
        trace(q, a, 0, "zurück an den Blockanfang");
        return FLOW_REDO;
    case NODE_LAST:
        if (a->left && !evaluate(q, a->left, &q->last_value)) return FLOW_ERROR;
        if (a->left) {
            snprintf(shown, sizeof shown, "Wert %lld, ans Blockende", (long long)q->last_value);
            trace(q, a, 0, shown);
        } else {
            trace(q, a, 0, "ans Blockende");
        }
        return FLOW_LAST;
    case NODE_STEP:                       /* x++; allein: nur die Wirkung zählt */
        if (!evaluate(q, a->left, &value)) return FLOW_ERROR;
        snprintf(shown, sizeof shown, "%s = %lld", a->left->name,
                 (long long)symbol_find(&q->symbols, a->left->name)->value);
        trace(q, a, 0, shown);
        return FLOW_NEXT;
    default:
        break;
    }

    if (a->left && !evaluate(q, a->left, &value))
        return FLOW_ERROR;                /* Laufzeitfehler: hier anhalten */
    switch (a->kind) {
    case NODE_DECLARE:
        snprintf(shown, sizeof shown, "%s = %lld", a->name, (long long)value);
        trace(q, a, 0, shown);
        symbol_add(&q->symbols, a->name, a->line)->value = value;
        return FLOW_NEXT;
    case NODE_ASSIGN: {
        Symbol *s = symbol_find(&q->symbols, a->name);
        if (a->op != NODE_NUMBER &&       /* x += a  rechnet  x + a */
            !arithmetic(q, a->op, s->value, value, &value, a, a->left, 1))
            return FLOW_ERROR;
        snprintf(shown, sizeof shown, "%s = %lld", a->name, (long long)value);
        trace(q, a, 0, shown);
        s->value = value;
        return FLOW_NEXT;
    }
    case NODE_PRINT:
        trace(q, a, 0, NULL);
        printf("%lld\n", (long long)value);
        return FLOW_NEXT;
    default:
        return fail(q, a, "unbekannte Anweisung");
    }
}

static Flow run_statements(QuasiC *q, const Node *first)
{
    for (const Node *a = first; a; a = a->next) {
        Flow flow = run_statement(q, a, 0);
        if (flow != FLOW_NEXT)
            return flow;                  /* Fehler oder Sprung: die restlichen Anweisungen auslassen */
    }
    return FLOW_NEXT;
}

int run_script(QuasiC *q, const Node *script)
{
    /* die oberste Ebene ist kein Block: ihre Variablen bleiben. Sprünge ins Leere
     * verhindert der Prüfdurchgang. */
    return run_statements(q, script) != FLOW_ERROR;
}

/* ---- Anzeigen (--baum und -d) ----
 * Die Kinder eines Knotens: bei Ausdrücken left und right, bei if Bedingung, dann-Block
 * und else-Teil, bei for Start, Bedingung, Schritt und Körper, bei einem Block (und einer
 * Liste im for-Kopf) alle seine Anweisungen. */

#define MAX_CHILDREN 4

/* Kinder mit Rollennamen einsammeln (ohne Block und Liste). Liefert die Anzahl. */
static int fixed_children(const Node *n, const Node **all, const char **roles)
{
    int count = 0;
    if (n->kind == NODE_STEP) return 0;               /* x++; zeigt sich selbst */
    if (n->kind == NODE_FOR) {
        const Node *c[4] = { n->init, n->left, n->update, n->right };
        const char *r[4] = { "Start", "Bedingung", "Schritt", "Körper" };
        for (int k = 0; k < 4; k++)
            if (c[k]) { all[count] = c[k]; roles[count++] = r[k]; }
        return count;
    }
    const Node *c[3] = { n->left, n->right, n->else_part };
    for (int k = 0; k < 3; k++) {
        if (!c[k]) continue;
        roles[count] = NULL;
        if (n->kind == NODE_IF && k == 1) roles[count] = "dann";
        if (n->kind == NODE_IF && k == 2) roles[count] = "sonst";
        all[count++] = c[k];
    }
    return count;
}

static int child_count(const Node *n)
{
    int count = 0;
    if (n->kind == NODE_BLOCK || n->kind == NODE_LIST) {
        for (const Node *s = n->statements; s; s = s->next) count++;
        return count;
    }
    const Node *all[MAX_CHILDREN];
    const char *roles[MAX_CHILDREN];
    return fixed_children(n, all, roles);
}

/* Das i-te Kind. role: bei if "dann" bzw. "sonst", bei for "Start" usw., sonst NULL */
static const Node *child(const Node *n, int i, const char **role)
{
    *role = NULL;
    if (n->kind == NODE_BLOCK || n->kind == NODE_LIST) {
        const Node *s = n->statements;
        while (i-- > 0) s = s->next;
        return s;
    }
    const Node *all[MAX_CHILDREN];
    const char *roles[MAX_CHILDREN];
    int count = fixed_children(n, all, roles);
    if (i >= count) return NULL;
    *role = roles[i];
    return all[i];
}

/* Bezeichnung eines Knotens für --baum und -d */
static void node_label(char *buffer, size_t size, const Node *n)
{
    buffer[0] = '\0';
    switch (n->kind) {
    case NODE_NUMBER:   snprintf(buffer, size, "%lld", (long long)n->value); break;
    case NODE_VARIABLE: snprintf(buffer, size, "%s", n->name); break;
    case NODE_NEG:      snprintf(buffer, size, "- (Vorzeichen)"); break;
    case NODE_DECLARE:  snprintf(buffer, size, n->left ? "int64 %s =" : "int64 %s", n->name); break;
    case NODE_ASSIGN:   snprintf(buffer, size, "%s %s=", n->name, n->op != NODE_NUMBER ? operator_text(n->op) : ""); break;
    case NODE_PRINT:    snprintf(buffer, size, "print"); break;
    case NODE_BLOCK:    snprintf(buffer, size, n->is_expression ? "Block (Wert)" : "Block"); break;
    case NODE_LIST:     snprintf(buffer, size, "Liste"); break;
    case NODE_IF:       snprintf(buffer, size, "if"); break;
    case NODE_WHILE:    snprintf(buffer, size, "while"); break;
    case NODE_FOR:      snprintf(buffer, size, "for"); break;
    case NODE_BREAK:    snprintf(buffer, size, "break"); break;
    case NODE_CONTINUE: snprintf(buffer, size, "continue"); break;
    case NODE_LAST:     snprintf(buffer, size, "last"); break;
    case NODE_REDO:     snprintf(buffer, size, "redo"); break;
    case NODE_STEP:     expression_text(buffer, size, n->left, 0); break;
    case NODE_PRE_INC: case NODE_PRE_DEC: case NODE_POST_INC: case NODE_POST_DEC:
                        expression_text(buffer, size, n, 0); break;
    default:            snprintf(buffer, size, "%s", operator_text(n->kind)); break;
    }
}

static void show_line(const Node *n, const char *role)
{
    char label[128];
    node_label(label, sizeof label, n);
    if (role) printf("%s: ", role);
    printf("%s\n", label);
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
    char label[128];
    const char *shape;
    node_label(label, sizeof label, n);
    switch (n->kind) {
    case NODE_NUMBER:
        printf("  n%d [label=\"%s\", shape=box, style=filled, fillcolor=\"#ffe9a8\"];\n", nr, label);
        break;
    case NODE_VARIABLE:
        printf("  n%d [label=\"%s\", shape=box, style=filled, fillcolor=\"#c8e6ff\"];\n", nr, label);
        break;
    default:
        switch (n->kind) {
        case NODE_DECLARE: case NODE_ASSIGN: case NODE_PRINT: case NODE_STEP:
        case NODE_BREAK: case NODE_CONTINUE: case NODE_LAST: case NODE_REDO:
            shape = "note"; break;
        case NODE_BLOCK: case NODE_LIST:
            shape = "box, style=rounded"; break;
        case NODE_IF: case NODE_WHILE: case NODE_FOR:
            shape = "diamond"; break;
        default:
            shape = "circle"; break;
        }
        if (n->kind == NODE_NEG) snprintf(label, sizeof label, "-");
        printf("  n%d [label=\"%s\", shape=%s];\n", nr, label, shape);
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
