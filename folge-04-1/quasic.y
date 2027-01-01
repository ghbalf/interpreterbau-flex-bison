/* Folge 4.1: Parser von QuasiC. Neu gegenüber Folge 4:
 *   - for (start; bedingung; schritt) { … }, jeder Teil darf fehlen; Start und Schritt dürfen
 *     Listen mit Komma sein (wie C#). Einen allgemeinen Kommaoperator wie in C gibt es nicht.
 *   - eine Anmeldung mit mehreren Namen: int64 i = 0, j = 10;
 *   - ++ und -- (vorn und hinten), += -= *= /= %=; x++; darf allein als Anweisung stehen
 *   - break, continue, last, last wert, redo
 *   - ein Block als Wert: int64 x = { …; last 42; };
 * Die Optionen für "pure" sind dieselben wie in Folge 3.1:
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
typedef struct { Node *first, *last; } StatementList;   /* Anweisungen eines Skripts oder Blocks */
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

/* Eine Anweisung hinten an eine Liste hängen. Eine Anmeldung mit mehreren Namen
 * bringt selbst schon eine kleine Liste mit (über next): dann bis zu deren Ende gehen. */
static StatementList append(StatementList list, Node *statement)
{
    if (list.last) list.last->next = statement; else list.first = statement;
    while (statement->next) statement = statement->next;
    list.last = statement;
    return list;
}

static StatementList one(Node *statement)
{
    StatementList list = { NULL, NULL };
    return append(list, statement);
}

/* x += a: eine Zuweisung, die sich merkt, womit gerechnet wird */
static Node *compound(NodeKind op, char *name, Node *expression, int line, int column)
{
    Node *n = new_statement(NODE_ASSIGN, name, expression, line, column);
    n->op = op;
    return n;
}

static Node *step_node(NodeKind kind, char *name, int line, int column)
{
    Node *n = new_node(kind, NULL, NULL, line, column);
    n->name = name;
    return n;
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
    StatementList list;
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
%token IF "if"
%token ELSE "else"
%token WHILE "while"
%token LE "'<='"
%token GE "'>='"
%token EQ "'=='"
%token NE "'!='"
%token CMP "'<=>'"
%token AND "'&&'"
%token OR "'||'"
%token FOR "for"
%token BREAK "break"
%token CONTINUE "continue"
%token LAST "last"
%token REDO "redo"
%token INC "'++'"
%token DEC "'--'"
%token ADD_ASSIGN "'+='"
%token SUB_ASSIGN "'-='"
%token MUL_ASSIGN "'*='"
%token DIV_ASSIGN "'/='"
%token MOD_ASSIGN "'%='"
%nterm <node> expression statement block if_statement else_part declarator simple increment optional_expression
%nterm <list> statements declaration simple_list for_start for_step
/* Bei Syntaxfehlern wirft Bison halbfertige Teile weg; so werden sie freigegeben. */
%destructor { free_tree($$); } <node>
%destructor { free_script($$.first); } <list>
%destructor { free($$); } <name>
/* Vorrang: von schwach (oben) nach stark (unten), wie in C */
%left OR
%left AND
%left EQ NE
%left '<' LE '>' GE
%left CMP
%left '+' '-'
%left '*' '/' '%'
%precedence NEG '!'

%%
script: statements                 { q->first = $1.first; }
      ;

statements: %empty                 { $$.first = $$.last = NULL; }
          | statements statement   { $$ = append($1, $2); }
          | statements error ';'   { $$ = $1; yyerrok; }    /* nach einem Syntaxfehler beim nächsten ; weiterlesen */
          ;

statement: declaration ';'                { $$ = $1.first; }
         | simple ';'                     { $$ = $1; }
         | PRINT '(' expression ')' ';'    { $$ = new_statement(NODE_PRINT, NULL, $3, @1.first_line, @1.first_column);
                                             step(q, "statement → print ( expression ) ;", "ausgeben"); }
         | block                           { $$ = $1; }
         | if_statement                    { $$ = $1; }
         | WHILE '(' expression ')' block  { $$ = new_while($3, $5, @1.first_line, @1.first_column);
                                             step(q, "statement → while ( expression ) block", "while"); }
         | FOR '(' for_start ';' optional_expression ';' for_step ')' block
                                           { $$ = new_for($3.first, $5, $7.first, $9, @1.first_line, @1.first_column);
                                             step(q, "statement → for ( start ; expression ; step ) block", "for"); }
         | BREAK ';'                       { $$ = new_node(NODE_BREAK, NULL, NULL, @1.first_line, @1.first_column);
                                             step(q, "statement → break ;", "break"); }
         | CONTINUE ';'                    { $$ = new_node(NODE_CONTINUE, NULL, NULL, @1.first_line, @1.first_column);
                                             step(q, "statement → continue ;", "continue"); }
         | LAST ';'                        { $$ = new_node(NODE_LAST, NULL, NULL, @1.first_line, @1.first_column);
                                             step(q, "statement → last ;", "last"); }
         | LAST expression ';'             { $$ = new_node(NODE_LAST, $2, NULL, @1.first_line, @1.first_column);
                                             step(q, "statement → last expression ;", "last mit Wert"); }
         | REDO ';'                        { $$ = new_node(NODE_REDO, NULL, NULL, @1.first_line, @1.first_column);
                                             step(q, "statement → redo ;", "redo"); }
         ;

/* int64 a = 1, b = 2  ergibt zwei Anmeldungen hintereinander */
declaration: TYP declarator                { $$ = one($2); }
           | declaration ',' declarator    { $$ = append($1, $3); }
           ;

declarator: NAME                           { $$ = new_statement(NODE_DECLARE, $1, NULL, @1.first_line, @1.first_column);
                                             step(q, "declarator → Name", "anmelden"); }
          | NAME '=' expression            { $$ = new_statement(NODE_DECLARE, $1, $3, @1.first_line, @1.first_column);
                                             step(q, "declarator → Name = expression", "anmelden"); }
          ;

/* was im for-Kopf vorn und hinten stehen darf, und mit ; auch allein */
simple: NAME '=' expression                { $$ = new_statement(NODE_ASSIGN, $1, $3, @1.first_line, @1.first_column);
                                             step(q, "simple → Name = expression", "zuweisen"); }
      | NAME ADD_ASSIGN expression         { $$ = compound(NODE_ADD, $1, $3, @1.first_line, @1.first_column);
                                             step(q, "simple → Name += expression", "zuweisen mit +"); }
      | NAME SUB_ASSIGN expression         { $$ = compound(NODE_SUB, $1, $3, @1.first_line, @1.first_column);
                                             step(q, "simple → Name -= expression", "zuweisen mit -"); }
      | NAME MUL_ASSIGN expression         { $$ = compound(NODE_MUL, $1, $3, @1.first_line, @1.first_column);
                                             step(q, "simple → Name *= expression", "zuweisen mit *"); }
      | NAME DIV_ASSIGN expression         { $$ = compound(NODE_DIV, $1, $3, @1.first_line, @1.first_column);
                                             step(q, "simple → Name /= expression", "zuweisen mit /"); }
      | NAME MOD_ASSIGN expression         { $$ = compound(NODE_MOD, $1, $3, @1.first_line, @1.first_column);
                                             step(q, "simple → Name %= expression", "zuweisen mit %"); }
      | increment                          { $$ = new_statement(NODE_STEP, NULL, $1, @1.first_line, @1.first_column); }
      ;

increment: NAME INC                             { $$ = step_node(NODE_POST_INC, $1, @1.first_line, @1.first_column);
                                             step(q, "increment → Name ++", "++ (hinten)"); }
         | NAME DEC                             { $$ = step_node(NODE_POST_DEC, $1, @1.first_line, @1.first_column);
                                             step(q, "increment → Name --", "-- (hinten)"); }
         | INC NAME                             { $$ = step_node(NODE_PRE_INC, $2, @1.first_line, @1.first_column);
                                             step(q, "increment → ++ Name", "++ (vorn)"); }
         | DEC NAME                             { $$ = step_node(NODE_PRE_DEC, $2, @1.first_line, @1.first_column);
                                             step(q, "increment → -- Name", "-- (vorn)"); }
         ;

simple_list: simple                        { $$ = one($1); }
           | simple_list ',' simple        { $$ = append($1, $3); }
           ;

for_start: %empty                          { $$.first = $$.last = NULL; }
         | declaration                     { $$ = $1; }
         | simple_list                     { $$ = $1; }
         ;

for_step: %empty                           { $$.first = $$.last = NULL; }
        | simple_list                      { $$ = $1; }
        ;

optional_expression: %empty                { $$ = NULL; }        /* leere Bedingung: wahr, wie in C */
                   | expression            { $$ = $1; }
                   ;

block: '{' statements '}'          { $$ = new_block($2.first, @1.first_line, @1.first_column, @3.first_line);
                                     step(q, "block → { statements }", "Block"); }
     ;

if_statement: IF '(' expression ')' block else_part
                                   { $$ = new_if($3, $5, $6, @1.first_line, @1.first_column);
                                     step(q, "if_statement → if ( expression ) block else_part", "if"); }
            ;

else_part: %empty                  { $$ = NULL; }
         | ELSE block              { $$ = $2; }
         | ELSE if_statement       { $$ = $2; }      /* else if: ohne neues Schlüsselwort */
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
          | expression '<' expression  { $$ = new_node(NODE_LESS, $1, $3, @2.first_line, @2.first_column);
                                         step(q, "expression → expression < expression", "<"); }
          | expression LE expression   { $$ = new_node(NODE_LESS_EQUAL, $1, $3, @2.first_line, @2.first_column);
                                         step(q, "expression → expression <= expression", "<="); }
          | expression '>' expression  { $$ = new_node(NODE_GREATER, $1, $3, @2.first_line, @2.first_column);
                                         step(q, "expression → expression > expression", ">"); }
          | expression GE expression   { $$ = new_node(NODE_GREATER_EQUAL, $1, $3, @2.first_line, @2.first_column);
                                         step(q, "expression → expression >= expression", ">="); }
          | expression EQ expression   { $$ = new_node(NODE_EQUAL, $1, $3, @2.first_line, @2.first_column);
                                         step(q, "expression → expression == expression", "=="); }
          | expression NE expression   { $$ = new_node(NODE_NOT_EQUAL, $1, $3, @2.first_line, @2.first_column);
                                         step(q, "expression → expression != expression", "!="); }
          | expression CMP expression  { $$ = new_node(NODE_COMPARE, $1, $3, @2.first_line, @2.first_column);
                                         step(q, "expression → expression <=> expression", "<=>"); }
          | expression AND expression  { $$ = new_node(NODE_AND, $1, $3, @2.first_line, @2.first_column);
                                         step(q, "expression → expression && expression", "&&"); }
          | expression OR expression   { $$ = new_node(NODE_OR, $1, $3, @2.first_line, @2.first_column);
                                         step(q, "expression → expression || expression", "||"); }
          | '!' expression             { $$ = new_node(NODE_NOT, $2, NULL, @1.first_line, @1.first_column);
                                         step(q, "expression → ! expression", "!"); }
          | '-' expression %prec NEG   { $$ = new_node(NODE_NEG, $2, NULL, @1.first_line, @1.first_column);
                                         step(q, "expression → - expression", "- (Vorzeichen)"); }
          | '(' expression ')'         { $$ = $2;
                                         step(q, "expression → ( expression )", "nichts, reicht weiter"); }
          | increment                  { $$ = $1; }
          | '{' statements '}'         { $$ = new_block($2.first, @1.first_line, @1.first_column, @3.first_line);
                                         $$->is_expression = 1;
                                         step(q, "expression → { statements }", "Block als Wert"); }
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
    yysymbol_kind_t expected[8];
    int n = yypcontext_expected_tokens(ctx, expected, 8);   /* mehr als 8: keine Liste */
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
    q->first = NULL;

    yyparse(scanner, q);                  /* ganzes Skript lesen, Bäume bauen */
    yylex_destroy(scanner);

    script->first = q->first;             /* die Anweisungen gehören jetzt dem Skript */
    q->first = NULL;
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
