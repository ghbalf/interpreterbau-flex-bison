/* Folge 3.1: Parser von QuasiC, jetzt "pure" (reentrant).
 * Die Grammatik ist dieselbe wie in Folge 3, nur die Namen sind englisch.
 * Neu:
 *   %define api.pure full    yylval und yylloc sind lokale Variablen von yyparse, nicht mehr global
 *   %param {yyscan_t scanner}  der Scanner (Flex-Zustand) wird an yyparse und yylex weitergereicht
 *   %parse-param {QuasiC *q}   unser Interpreter steht in jeder Aktion als q zur Verfügung
 * Hier steht auch die C-Schnittstelle (quasic_new, quasic_parse_file, quasic_execute, …),
 * siehe quasic.h. */
%code requires {
#include "internal.h"
#ifndef YY_TYPEDEF_YY_SCANNER_T
#define YY_TYPEDEF_YY_SCANNER_T
typedef void *yyscan_t;          /* der Zustand des Flex-Scanners (Flex legt denselben Typ an) */
#endif
}
%code {
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lex.yy.h"

static void step(const QuasiC *q, const char *rule, const char *node)
{
    if (q->options & QUASIC_SHOW_STEPS)
        printf("reduziere  %-40s baue %s\n", rule, node);
}

static void append(QuasiC *q, Node *statement)
{
    if (q->last) q->last->next = statement; else q->first = statement;
    q->last = statement;
}

static void yyerror(YYLTYPE *loc, yyscan_t scanner, QuasiC *q, const char *message);
}

%define api.pure full
%param {yyscan_t scanner}
%parse-param {QuasiC *q}

%union {
    int64_t number;
    char *name;
    Node *node;
}
%define parse.error custom
%locations
%define parse.trace
%printer { fprintf(yyo, "%lld", (long long)$$); } <number>
%printer { fprintf(yyo, "%s", $$); } <name>

/* Die Texte in Anführungszeichen erscheinen in den (deutschen) Fehlermeldungen. */
%token END 0 "Dateiende"
%token <number> ZAHL "Zahl"
%token <name> NAME "Name"
%token TYP "int64"
%token PRINT "print"
%nterm <node> expression statement
/* Bei Syntaxfehlern wirft Bison halbfertige Teile weg; so werden sie freigegeben. */
%destructor { free_tree($$); } <node>
%destructor { free($$); } <name>
%left '+' '-'
%left '*' '/' '%'
%precedence NEG

%%
script: %empty
       | script statement          { append(q, $2); }
       | script error ';'          { yyerrok; }    /* nach einem Syntaxfehler beim nächsten ; weiterlesen */
       ;

statement: TYP NAME ';'                    { $$ = new_statement(NODE_DECLARE, $2, NULL, @2.first_line, @2.first_column);
                                             step(q, "statement → int64 Name ;", "anmelden"); }
         | TYP NAME '=' expression ';'     { $$ = new_statement(NODE_DECLARE, $2, $4, @2.first_line, @2.first_column);
                                             step(q, "statement → int64 Name = expression ;", "anmelden"); }
         | NAME '=' expression ';'         { $$ = new_statement(NODE_ASSIGN, $1, $3, @1.first_line, @1.first_column);
                                             step(q, "statement → Name = expression ;", "zuweisen"); }
         | PRINT '(' expression ')' ';'    { $$ = new_statement(NODE_PRINT, NULL, $3, @1.first_line, @1.first_column);
                                             step(q, "statement → print ( expression ) ;", "ausgeben"); }
         ;

expression: ZAHL                       { $$ = new_number($1, @1.first_line, @1.first_column);
                                         step(q, "expression → Zahl", "Zahl"); }
          | NAME                       { $$ = new_variable($1, @1.first_line, @1.first_column);
                                         step(q, "expression → Name", "Variable"); }
          | expression '+' expression  { $$ = new_node(NODE_ADD, $1, $3, @2.first_line, @2.first_column);
                                         step(q, "expression → expression + expression", "+"); }
          | expression '-' expression  { $$ = new_node(NODE_SUB, $1, $3, @2.first_line, @2.first_column);
                                         step(q, "expression → expression - expression", "-"); }
          | expression '*' expression  { $$ = new_node(NODE_MUL, $1, $3, @2.first_line, @2.first_column);
                                         step(q, "expression → expression * expression", "*"); }
          | expression '/' expression  { $$ = new_node(NODE_DIV, $1, $3, @2.first_line, @2.first_column);
                                         step(q, "expression → expression / expression", "/"); }
          | expression '%' expression  { $$ = new_node(NODE_MOD, $1, $3, @2.first_line, @2.first_column);
                                         step(q, "expression → expression % expression", "%"); }
          | '-' expression %prec NEG   { $$ = new_node(NODE_NEG, $2, NULL, @1.first_line, @1.first_column);
                                         step(q, "expression → - expression", "- (Vorzeichen)"); }
          | '(' expression ')'         { $$ = $2;
                                         step(q, "expression → ( expression )", "nichts, reicht weiter"); }
          ;
%%

/* Fehler melden. Die ganze Zeile wird erst zusammengebaut und dann mit einem einzigen
 * fputs geschrieben: So mischen sich die Meldungen zweier Threads nicht mitten in der Zeile. */
void report(QuasiC *q, int line, int column, const char *format, ...)
{
    char text[512];
    int length = 0;
    if (q->filename)
        length = snprintf(text, sizeof text, "%s:", q->filename);
    length += snprintf(text + length, sizeof text - length, "%d:%d: Fehler: ", line, column);
    va_list args;
    va_start(args, format);
    if (length < (int)sizeof text)
        length += vsnprintf(text + length, sizeof text - length, format, args);
    va_end(args);
    fflush(stdout);                /* bisherige Ausgaben zuerst, damit die Reihenfolge stimmt */
    fprintf(stderr, "%s\n", text);
    q->error_count++;
}

/* Syntaxfehler auf Deutsch, mit Position und erwarteten Tokens. */
static int yyreport_syntax_error(const yypcontext_t *ctx, yyscan_t scanner, QuasiC *q)
{
    (void)scanner;
    const YYLTYPE *loc = yypcontext_location(ctx);
    yysymbol_kind_t expected[5];
    int n = yypcontext_expected_tokens(ctx, expected, 5);
    yysymbol_kind_t found = yypcontext_token(ctx);
    char text[256];
    int length = snprintf(text, sizeof text, "unerwartet %s",
                          found == YYSYMBOL_YYEMPTY ? "Ende" : yysymbol_name(found));
    for (int i = 0; i < n && length < (int)sizeof text; i++)
        length += snprintf(text + length, sizeof text - length, "%s%s", i == 0 ? ", erwartet " : " oder ",
                           yysymbol_name(expected[i]));
    report(q, loc->first_line, loc->first_column, "%s", text);
    return 0;
}

static void yyerror(YYLTYPE *loc, yyscan_t scanner, QuasiC *q, const char *message)
{
    (void)scanner;
    report(q, loc->first_line, loc->first_column, "%s", message);
}

/* ---- Die C-Schnittstelle (quasic.h) ---- */

QuasiC *quasic_new(void)
{
    return calloc(1, sizeof(QuasiC));     /* alles 0: keine Variablen, keine Schalter */
}

void quasic_free(QuasiC *q)
{
    if (!q) return;
    free_script(q->first);
    symbols_clear(&q->symbols);
    free(q);
}

void quasic_set_options(QuasiC *q, unsigned options)
{
    q->options = options;
}

/* Der Kern von quasic_parse_…: Der Scanner ist schon eingerichtet (Datei oder Zeichenkette). */
static QuasiCScript *parse(QuasiC *q, yyscan_t scanner, const char *name)
{
    QuasiCScript *script = calloc(1, sizeof *script);
    if (!script || (name && !(script->name = strdup(name)))) {
        free(script);
        yylex_destroy(scanner);
        perror("quasic_parse");
        return NULL;
    }
    q->filename = script->name;
    q->error_count = 0;
    q->line = q->column = 1;
    q->first = q->last = NULL;

    yyparse(scanner, q);                  /* ganzes Skript lesen, Bäume bauen */
    yylex_destroy(scanner);

    script->first = q->first;             /* die Anweisungen gehören jetzt dem Skript */
    q->first = q->last = NULL;
    q->filename = NULL;
    if (q->error_count) {                 /* Syntaxfehler: schon gemeldet */
        quasic_script_free(script);
        return NULL;
    }
    return script;
}

QuasiCScript *quasic_parse_stream(QuasiC *q, FILE *in, const char *name)
{
    yyscan_t scanner;                     /* ein eigener Scanner für dieses Skript */
    if (yylex_init_extra(q, &scanner)) { perror("yylex_init"); return NULL; }
    yyset_in(in, scanner);
    return parse(q, scanner, name);
}

QuasiCScript *quasic_parse_file(QuasiC *q, const char *path)
{
    FILE *in = fopen(path, "r");
    if (!in) { perror(path); return NULL; }
    QuasiCScript *script = quasic_parse_stream(q, in, path);
    fclose(in);
    return script;
}

QuasiCScript *quasic_parse_string(QuasiC *q, const char *code, const char *name)
{
    yyscan_t scanner;
    if (yylex_init_extra(q, &scanner)) { perror("yylex_init"); return NULL; }
    yy_scan_string(code, scanner);        /* Flex liest aus einer Kopie der Zeichenkette */
    return parse(q, scanner, name);
}

int quasic_execute(QuasiC *q, const QuasiCScript *script)
{
    q->filename = script->name;
    q->error_count = 0;
    if (q->options & QUASIC_SHOW_GRAPHVIZ) {
        graphviz_script(script->first);   /* -d: nur zeigen, nicht rechnen */
    } else {
        if (q->options & QUASIC_SHOW_TREE) show_script(script->first);
        if (check_script(q, script->first)) {      /* erst prüfen … */
            run_script(q, script->first);          /* … dann rechnen */
            if (q->options & QUASIC_SHOW_VARIABLES) symbols_show(&q->symbols);
        }
    }
    q->filename = NULL;
    return q->error_count;
}

void quasic_script_free(QuasiCScript *script)
{
    if (!script) return;
    free_script(script->first);
    free(script->name);
    free(script);
}

/* Lesen und gleich ausführen. Fehler beim Lesen zählen wie bisher als Fehler. */
static int parse_and_execute(QuasiC *q, QuasiCScript *script)
{
    if (!script)
        return q->error_count ? q->error_count : 1;
    int errors = quasic_execute(q, script);
    quasic_script_free(script);
    return errors;
}

int quasic_run_stream(QuasiC *q, FILE *in, const char *name)
{
    q->error_count = 0;
    return parse_and_execute(q, quasic_parse_stream(q, in, name));
}

int quasic_run_file(QuasiC *q, const char *path)
{
    q->error_count = 0;
    return parse_and_execute(q, quasic_parse_file(q, path));
}

int quasic_run_string(QuasiC *q, const char *code, const char *name)
{
    q->error_count = 0;
    return parse_and_execute(q, quasic_parse_string(q, code, name));
}

int quasic_get_variable(const QuasiC *q, const char *name, int64_t *value)
{
    const Symbol *s = symbol_find(&q->symbols, name);
    if (s) *value = s->value;
    return s != NULL;
}
