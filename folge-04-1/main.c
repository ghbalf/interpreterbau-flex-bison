/* Folge 4.1: das Programm quasic. Es benutzt nur die C-Schnittstelle aus quasic.h,
 * genau wie jedes andere Programm, das QuasiC einbindet.
 *   ./quasic datei.qc        Skript aus einer Datei
 *   ./quasic < datei.qc      oder von der Standardeingabe
 *   --baum  --variablen  -t  -r  -d  -s   wie in Folge 3
 *   --spur                                jede ausgeführte Anweisung zeigen (seit Folge 4) */
#include <stdio.h>
#include <string.h>
#include "quasic.h"
#ifdef _WIN32                      /* Windows: Konsole auf UTF-8, isatty heißt dort _isatty */
#include <io.h>
#include <windows.h>
#define isatty _isatty
#define fileno _fileno
#else
#include <unistd.h>
#endif

extern int yydebug;                /* -s: Bisons eigenes Protokoll. Das ist die einzige globale
                                      Variable, die Bison auch bei "pure" behält; darum nur hier
                                      im Kommandozeilenprogramm, nicht in der Schnittstelle. */

int main(int argc, char **argv)
{
    unsigned options = 0;
    const char *path = NULL;
    for (int i = 1; i < argc; i++) {
        if      (!strcmp(argv[i], "-t")) options |= QUASIC_SHOW_TOKENS;
        else if (!strcmp(argv[i], "-r")) options |= QUASIC_SHOW_STEPS;
        else if (!strcmp(argv[i], "--baum")) options |= QUASIC_SHOW_TREE;
        else if (!strcmp(argv[i], "--variablen")) options |= QUASIC_SHOW_VARIABLES;
        else if (!strcmp(argv[i], "--spur")) options |= QUASIC_SHOW_TRACE;
        else if (!strcmp(argv[i], "-d")) options |= QUASIC_SHOW_GRAPHVIZ;
        else if (!strcmp(argv[i], "-s")) yydebug = 1;
        else if (argv[i][0] != '-' && !path) path = argv[i];
        else {
            fprintf(stderr, "Aufruf: %s [--baum] [--variablen] [--spur] [-t] [-r] [-d] [-s] [datei.qc]\n", argv[0]);
            return 2;
        }
    }
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    setvbuf(stdout, NULL, _IONBF, 0);   /* Windows kennt keine Zeilenpufferung */
#else
    setvbuf(stdout, NULL, _IOLBF, 0);
#endif
    if (!path && isatty(fileno(stdin)))   /* von Hand gestartet: kurz sagen, was geht */
        fprintf(stderr, "QuasiC aus Folge 4.1. Skript eingeben, z. B. for (int64 i = 1; i <= 3; i++) { print(i); }\n"
#ifdef _WIN32
                        "Ausführen: Strg+Z, dann Enter.\n");
#else
                        "Ausführen: Strg+D.\n");
#endif

    QuasiC *q = quasic_new();
    if (!q) { perror("quasic_new"); return 2; }
    quasic_set_options(q, options);
    int errors;
    if (path) {
        FILE *in = fopen(path, "r");
        if (!in) { perror(path); quasic_free(q); return 2; }
        errors = quasic_run_stream(q, in, path);
        fclose(in);
    } else {
        errors = quasic_run_stream(q, stdin, NULL);
    }
    quasic_free(q);
    return errors ? 1 : 0;
}
