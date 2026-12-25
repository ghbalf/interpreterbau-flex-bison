/* Folge 4: Lexer von QuasiC. Neu gegenüber Folge 3.1:
 *   Schlüsselwörter if, else, while
 *   Operatoren aus zwei oder drei Zeichen: <= >= == != <=> && ||
 *   einzelne Zeichen < > ! { }
 * Flex nimmt immer den längsten Treffer: Aus "<=>" wird ein Token, nicht "<=" und ">".
 * Die Optionen sind dieselben wie in Folge 3.1:
 *   reentrant        Flex legt seinen Zustand (Puffer, yytext, …) in ein Objekt vom Typ yyscan_t
 *                    statt in globale Variablen.
 *   bison-bridge     yylval kommt als Zeiger vom Parser:   yylval->name statt yylval.name
 *   bison-locations  yylloc ebenso:                        yylloc->first_line
 *   extra-type       eigene Daten am Scanner: unser Interpreter. Flex nennt sie yyextra. */
%{
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include "internal.h"
#include "quasic.tab.h"

/* Läuft vor jeder Regel: Position des aktuellen Tokens setzen.
 * Zeile und Spalte stehen jetzt im Interpreter (yyextra), nicht mehr in static-Variablen. */
#define YY_USER_ACTION                                          \
    yylloc->first_line = yylloc->last_line = yyextra->line;     \
    yylloc->first_column = yyextra->column;                     \
    yylloc->last_column = yyextra->column + yyleng;             \
    yyextra->column += yyleng;

/* -t: das Token anzeigen */
#define TOKEN(kind, name) show_token(yyextra, yylloc, yytext, kind, name)
static int show_token(const QuasiC *q, const YYLTYPE *loc, const char *text, int kind, const char *name)
{
    if (q->options & QUASIC_SHOW_TOKENS)
        printf("%d:%d-%d  %-8s %s\n", loc->first_line, loc->first_column, loc->last_column - 1, name, text);
    return kind;
}
%}
%option reentrant bison-bridge bison-locations
%option extra-type="QuasiC *"
%option noyywrap nodefault nounput noinput
%%
"//".*      ;                                   /* Kommentar bis zum Zeilenende: überspringen */
"int"|"int64" { return TOKEN(TYP, "TYP"); }     /* int ist nur ein anderer Name für int64 */
"print"     { return TOKEN(PRINT, "PRINT"); }
"if"        { return TOKEN(IF, "IF"); }
"else"      { return TOKEN(ELSE, "ELSE"); }
"while"     { return TOKEN(WHILE, "WHILE"); }
[a-zA-Z_][a-zA-Z0-9_]* {
                int kind = TOKEN(NAME, "NAME");
                yylval->name = strdup(yytext);  /* yytext wird gleich überschrieben: Namen kopieren */
                return kind;
            }
[0-9]+      {
                errno = 0;
                long long v = strtoll(yytext, NULL, 10);
                if (errno == ERANGE) {
                    report(yyextra, yylloc->first_line, yylloc->first_column, "Zahl %s passt nicht in 64 Bit", yytext);
                    v = 0;
                }
                int kind = TOKEN(ZAHL, "ZAHL");
                yylval->number = v;
                return kind;
            }
[0-9]+"."[0-9]* {                               /* 3.5: kommt später */
                report(yyextra, yylloc->first_line, yylloc->first_column,
                       "Zahlen mit Nachkommastellen kennt QuasiC noch nicht: %s", yytext);
                yylval->number = 0;
                return TOKEN(ZAHL, "ZAHL");
            }
"<=>"       { return TOKEN(CMP, "OPERATOR"); }
"<="        { return TOKEN(LE, "OPERATOR"); }
">="        { return TOKEN(GE, "OPERATOR"); }
"=="        { return TOKEN(EQ, "OPERATOR"); }
"!="        { return TOKEN(NE, "OPERATOR"); }
"&&"        { return TOKEN(AND, "OPERATOR"); }
"||"        { return TOKEN(OR, "OPERATOR"); }
[-+*/%()=;<>!{}] { return TOKEN(yytext[0], "ZEICHEN"); }
\n          { yyextra->line++; yyextra->column = 1; }
[ \t\r]+    ;
.           { report(yyextra, yylloc->first_line, yylloc->first_column, "unbekanntes Zeichen '%s'", yytext); }
%%
