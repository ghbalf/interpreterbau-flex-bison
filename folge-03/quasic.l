/* Folge 3: Lexer von QuasiC.
 * Neu gegenüber Folge 2: Schlüsselwörter (int, int64, print), Namen,
 * Kommentare mit //, die Zeichen ; = %. Zeilenenden sind jetzt nur noch
 * Leerraum: Eine Anweisung endet mit ;, wie in C. */
%{
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include "quasic.tab.h"
#include "ausgabe.h"

static int zeile = 1, spalte = 1;

/* Läuft vor jeder Regel: Position des aktuellen Tokens setzen.
 * last_column zeigt HINTER das Token (exklusiv), wie bei Bison üblich. */
#define YY_USER_ACTION                                  \
    yylloc.first_line = yylloc.last_line = zeile;       \
    yylloc.first_column = spalte;                       \
    yylloc.last_column = spalte + yyleng;                \
    spalte += yyleng;

static int token(int art, const char *name)
{
    if (zeige_tokens)
        printf("%d:%d-%d  %-8s %s\n", yylloc.first_line, yylloc.first_column,
               yylloc.last_column - 1, name, yytext);
    return art;
}
%}
%option noyywrap nodefault nounput noinput
%%
"//".*      ;                                   /* Kommentar bis zum Zeilenende: überspringen */
"int"|"int64" { return token(TYP, "TYP"); }     /* int ist nur ein anderer Name für int64 */
"print"     { return token(PRINT, "PRINT"); }
[a-zA-Z_][a-zA-Z0-9_]* {
                int art = token(NAME, "NAME");
                yylval.name = strdup(yytext);   /* yytext wird gleich überschrieben: Namen kopieren */
                return art;
            }
[0-9]+      {
                errno = 0;
                long long w = strtoll(yytext, NULL, 10);
                if (errno == ERANGE) {
                    melde(yylloc.first_line, yylloc.first_column, "Zahl %s passt nicht in 64 Bit", yytext);
                    w = 0;
                }
                int art = token(ZAHL, "ZAHL");
                yylval.zahl = w;
                return art;
            }
[0-9]+"."[0-9]* {                               /* 3.5: Punkt als Dezimaltrennzeichen wie in C, kommt später */
                melde(yylloc.first_line, yylloc.first_column, "Zahlen mit Nachkommastellen kennt QuasiC noch nicht: %s", yytext);
                yylval.zahl = 0;
                return token(ZAHL, "ZAHL");
            }
[-+*/%()=;] { return token(yytext[0], "ZEICHEN"); }
\n          { zeile++; spalte = 1; }
[ \t\r]+    ;
.           { melde(yylloc.first_line, yylloc.first_column, "unbekanntes Zeichen '%s'", yytext); }
%%
