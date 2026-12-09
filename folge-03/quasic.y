/* Folge 3: Parser von QuasiC.
 * Neu gegenüber Folge 2: Ein Programm ist eine Folge von Anweisungen
 * (anmelden, zuweisen, ausgeben), jede endet mit ;. Der Parser liest das
 * ganze Programm und baut daraus Bäume. Danach: erst prüfen, dann ausführen.
 *   ./quasic datei.qc        Programm aus einer Datei
 *   ./quasic < datei.qc      oder von der Standardeingabe
 *   --baum       die Bäume als Text
 *   --variablen  die Symboltabelle am Ende
 *   -t -r -d -s  wie in Folge 2 */
%code requires {
#include "ast.h"
}
%{
#include <stdarg.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "ast.h"
#include "ausgabe.h"
#include "symbole.h"
#ifdef _WIN32                      /* Windows: Konsole auf UTF-8, isatty heißt dort _isatty */
#include <io.h>
#include <windows.h>
#define isatty _isatty
#define fileno _fileno
#else
#include <unistd.h>
#endif
int yylex(void);
void yyerror(const char *s);
extern FILE *yyin;

int zeige_tokens, zeige_schritte, zeige_baum, zeige_graphviz, zeige_variablen;
const char *dateiname;
int fehler_anzahl;
static Knoten *erste, *letzte;     /* das Programm: Anweisungen in Lesereihenfolge */

void melde(int zeile, int spalte, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    fflush(stdout);                /* bisherige Ausgaben zuerst, damit die Reihenfolge stimmt */
    if (dateiname) fprintf(stderr, "%s:", dateiname);
    fprintf(stderr, "%d:%d: Fehler: ", zeile, spalte);
    vfprintf(stderr, format, args);
    fputc('\n', stderr);
    va_end(args);
    fehler_anzahl++;
}

static void schritt(const char *regel, const char *knoten)
{
    if (zeige_schritte)
        printf("reduziere  %-40s baue %s\n", regel, knoten);
}

static void anhaengen(Knoten *anweisung)
{
    if (letzte) letzte->naechste = anweisung; else erste = anweisung;
    letzte = anweisung;
}
%}

%union {
    int64_t zahl;
    char *name;
    Knoten *knoten;
}
%define parse.error custom
%locations
%define parse.trace
%printer { fprintf(yyo, "%lld", (long long)$$); } <zahl>
%printer { fprintf(yyo, "%s", $$); } <name>

%token ENDE 0 "Dateiende"
%token <zahl> ZAHL "Zahl"
%token <name> NAME "Name"
%token TYP "int64"
%token PRINT "print"
%nterm <knoten> ausdruck anweisung
/* Bei Syntaxfehlern wirft Bison halbfertige Teile weg; so werden sie freigegeben. */
%destructor { baum_freigeben($$); } <knoten>
%destructor { free($$); } <name>
%left '+' '-'
%left '*' '/' '%'
%precedence NEG

%%
programm: %empty
        | programm anweisung       { anhaengen($2); }
        | programm error ';'       { yyerrok; }    /* nach einem Syntaxfehler beim nächsten ; weiterlesen */
        ;

anweisung: TYP NAME ';'                    { $$ = neue_anweisung(ANMELDUNG, $2, NULL, @2.first_line, @2.first_column);
                                             schritt("anweisung → int64 Name ;", "anmelden"); }
         | TYP NAME '=' ausdruck ';'       { $$ = neue_anweisung(ANMELDUNG, $2, $4, @2.first_line, @2.first_column);
                                             schritt("anweisung → int64 Name = ausdruck ;", "anmelden"); }
         | NAME '=' ausdruck ';'           { $$ = neue_anweisung(ZUWEISUNG, $1, $3, @1.first_line, @1.first_column);
                                             schritt("anweisung → Name = ausdruck ;", "zuweisen"); }
         | PRINT '(' ausdruck ')' ';'      { $$ = neue_anweisung(AUSGABE, NULL, $3, @1.first_line, @1.first_column);
                                             schritt("anweisung → print ( ausdruck ) ;", "ausgeben"); }
         ;

ausdruck: ZAHL                     { $$ = neue_zahl($1, @1.first_line, @1.first_column);
                                     schritt("ausdruck → Zahl", "Zahl"); }
        | NAME                     { $$ = neue_variable($1, @1.first_line, @1.first_column);
                                     schritt("ausdruck → Name", "Variable"); }
        | ausdruck '+' ausdruck    { $$ = neuer_knoten(PLUS, $1, $3, @2.first_line, @2.first_column);
                                     schritt("ausdruck → ausdruck + ausdruck", "+"); }
        | ausdruck '-' ausdruck    { $$ = neuer_knoten(MINUS, $1, $3, @2.first_line, @2.first_column);
                                     schritt("ausdruck → ausdruck - ausdruck", "-"); }
        | ausdruck '*' ausdruck    { $$ = neuer_knoten(MAL, $1, $3, @2.first_line, @2.first_column);
                                     schritt("ausdruck → ausdruck * ausdruck", "*"); }
        | ausdruck '/' ausdruck    { $$ = neuer_knoten(GETEILT, $1, $3, @2.first_line, @2.first_column);
                                     schritt("ausdruck → ausdruck / ausdruck", "/"); }
        | ausdruck '%' ausdruck    { $$ = neuer_knoten(MODULO, $1, $3, @2.first_line, @2.first_column);
                                     schritt("ausdruck → ausdruck % ausdruck", "%"); }
        | '-' ausdruck %prec NEG   { $$ = neuer_knoten(VORZEICHEN, $2, NULL, @1.first_line, @1.first_column);
                                     schritt("ausdruck → - ausdruck", "- (Vorzeichen)"); }
        | '(' ausdruck ')'         { $$ = $2;
                                     schritt("ausdruck → ( ausdruck )", "nichts, reicht weiter"); }
        ;
%%

/* Syntaxfehler auf Deutsch, mit Position und erwarteten Tokens. */
static int yyreport_syntax_error(const yypcontext_t *ctx)
{
    const YYLTYPE *ort = yypcontext_location(ctx);
    yysymbol_kind_t erwartet[5];
    int n = yypcontext_expected_tokens(ctx, erwartet, 5);
    yysymbol_kind_t gefunden = yypcontext_token(ctx);
    char text[256];
    int l = snprintf(text, sizeof text, "unerwartet %s",
                     gefunden == YYSYMBOL_YYEMPTY ? "Ende" : yysymbol_name(gefunden));
    for (int i = 0; i < n && l < (int)sizeof text; i++)
        l += snprintf(text + l, sizeof text - l, "%s%s", i == 0 ? ", erwartet " : " oder ",
                      yysymbol_name(erwartet[i]));
    melde(ort->first_line, ort->first_column, "%s", text);
    return 0;
}

void yyerror(const char *s) { melde(0, 0, "%s", s); }

int main(int argc, char **argv)
{
    for (int i = 1; i < argc; i++) {
        if      (!strcmp(argv[i], "-t")) zeige_tokens = 1;
        else if (!strcmp(argv[i], "-r")) zeige_schritte = 1;
        else if (!strcmp(argv[i], "--baum")) zeige_baum = 1;
        else if (!strcmp(argv[i], "--variablen")) zeige_variablen = 1;
        else if (!strcmp(argv[i], "-d")) zeige_graphviz = 1;
        else if (!strcmp(argv[i], "-s")) yydebug = 1;   /* Bisons eigenes Protokoll (stderr) */
        else if (argv[i][0] != '-' && !dateiname) {
            dateiname = argv[i];
            if (!(yyin = fopen(dateiname, "r"))) { perror(dateiname); return 2; }
        } else {
            fprintf(stderr, "Aufruf: %s [--baum] [--variablen] [-t] [-r] [-d] [-s] [datei.qc]\n", argv[0]);
            return 2;
        }
    }
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    setvbuf(stdout, NULL, _IONBF, 0);   /* Windows kennt keine Zeilenpufferung */
#else
    setvbuf(stdout, NULL, _IOLBF, 0);
#endif
    if (!dateiname && isatty(fileno(stdin)))   /* von Hand gestartet: kurz sagen, was geht */
        fprintf(stderr, "QuasiC aus Folge 3. Programm eingeben, z. B. print(2*(3+4));\n"
#ifdef _WIN32
                        "Ausführen: Strg+Z, dann Enter.\n");
#else
                        "Ausführen: Strg+D.\n");
#endif

    yyparse();                                  /* 1. ganzes Programm lesen, Bäume bauen */
    int gut = fehler_anzahl == 0;
    if (zeige_graphviz) {
        if (gut) programm_graphviz(erste);
    } else {
        if (gut && zeige_baum) programm_zeigen(erste);
        if (gut) gut = pruefen(erste);          /* 2. erst prüfen ... */
        if (gut) {
            gut = ausfuehren(erste);            /* 3. ... dann rechnen */
            if (zeige_variablen) symbole_zeigen();
        }
    }
    programm_freigeben(erste);
    symbole_leeren();
    return fehler_anzahl ? 1 : 0;
}
