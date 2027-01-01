/* Folge 4.1 (unverändert aus Folge 4): Test der C-Schnittstelle (quasic.h). Wie Folge 3.1, dazu Prüfung 9 (Blöcke).
 * Lesen und Ausführen getrennt, Skripte aus Zeichenketten, ein Skript in mehreren
 * Interpretern und gleichzeitig in mehreren Threads.
 *   ./api_test            druckt je Prüfung "ok" oder "FEHLER", Rückgabe 0 = alles gut
 * Die Fehlermeldungen von QuasiC (auf stderr) sind hier gewollt. */
#include <pthread.h>
#include <stdio.h>
#include "quasic.h"

static int failures = 0;

static void expect(int condition, const char *text)
{
    printf("%-7s %s\n", condition ? "ok" : "FEHLER", text);
    if (!condition) failures++;
}

static int64_t value_of(QuasiC *q, const char *name)
{
    int64_t value = -999;
    quasic_get_variable(q, name, &value);
    return value;
}

/* ---- ein Skript, mehrere Threads ---- */
typedef struct {
    const QuasiCScript *script;
    int wrong;
} Job;

static void *worker(void *argument)
{
    Job *job = argument;
    for (int i = 0; i < 500; i++) {
        QuasiC *q = quasic_new();                 /* eigener Interpreter, geteiltes Skript */
        if (quasic_execute(q, job->script) != 0 || value_of(q, "flaeche") != 42)
            job->wrong++;
        quasic_free(q);
    }
    return NULL;
}

int main(void)
{
    QuasiC *q = quasic_new();

    /* 1. Skript aus einer Zeichenkette: lesen, ausführen */
    QuasiCScript *s = quasic_parse_string(q, "int64 x = 2 * (3 + 4);", "zeichenkette");
    expect(s != NULL, "1. quasic_parse_string liefert ein Skript");
    expect(quasic_execute(q, s) == 0 && value_of(q, "x") == 14, "1. ausgeführt: x = 14");

    /* 2. dasselbe Skript noch einmal im selben Interpreter: x ist schon angemeldet */
    expect(quasic_execute(q, s) == 1, "2. zweites Mal: 1 Fehler (x schon angemeldet)");
    quasic_script_free(s);

    /* 3. ein Skript ohne Anmeldung kann man beliebig oft ausführen */
    s = quasic_parse_string(q, "x = x + 1;", NULL);
    for (int i = 0; i < 3; i++) quasic_execute(q, s);
    expect(value_of(q, "x") == 17, "3. x = x + 1; dreimal ausgeführt: x = 17");
    quasic_script_free(s);

    /* 4. Syntaxfehler: Meldung, Ergebnis NULL */
    s = quasic_parse_string(q, "x = (1 + ;", "kaputt");
    expect(s == NULL, "4. Syntaxfehler: quasic_parse_string liefert NULL");

    /* 5. unbekannte Variable: erst beim Ausführen geprüft, gegen diesen Interpreter */
    s = quasic_parse_string(q, "y = 1;", "unbekannt");
    expect(s != NULL, "5. y = 1; ist vom Satzbau her richtig");
    expect(quasic_execute(q, s) == 1, "5. ausgeführt: 1 Fehler (unbekannte Variable y)");
    quasic_script_free(s);

    /* 6. Abkürzung quasic_run_string; Variablen bleiben im Interpreter */
    expect(quasic_run_string(q, "int64 y = x * 2;", NULL) == 0 && value_of(q, "y") == 34,
           "6. quasic_run_string: y = x * 2 = 34");
    quasic_free(q);

    /* 7. ein Skript, zwei Interpreter: jeder hat seine eigenen Variablen */
    QuasiC *a = quasic_new(), *b = quasic_new();
    quasic_run_string(b, "int64 breite = 100;", NULL);
    s = quasic_parse_string(a, "int64 hoehe = 7; int64 flaeche = 6 * hoehe;", "rechteck");
    expect(quasic_execute(a, s) == 0 && quasic_execute(b, s) == 0, "7. dasselbe Skript in zwei Interpretern");
    expect(value_of(a, "flaeche") == 42 && value_of(b, "flaeche") == 42
           && value_of(b, "breite") == 100 && value_of(a, "breite") == -999,
           "7. flaeche je 42, breite nur in b");
    quasic_free(a);
    quasic_free(b);

    /* 8. ein Skript, vier Threads, je 500 frische Interpreter */
    Job jobs[4];
    pthread_t threads[4];
    for (int i = 0; i < 4; i++) {
        jobs[i] = (Job){ s, 0 };
        pthread_create(&threads[i], NULL, worker, &jobs[i]);
    }
    int wrong = 0;
    for (int i = 0; i < 4; i++) {
        pthread_join(threads[i], NULL);
        wrong += jobs[i].wrong;
    }
    expect(wrong == 0, "8. ein Skript in 4 Threads × 500 Interpretern");
    quasic_script_free(s);

    /* 9. Folge 4: Was in einem Block angemeldet wird, ist nach der } wieder weg.
     *    Darum geht dasselbe Skript im selben Interpreter mehrmals (anders als 2.). */
    q = quasic_new();
    quasic_run_string(q, "int64 summe = 0;", NULL);
    s = quasic_parse_string(q, "{ int64 n = 0; while (n < 5) { n = n + 1; } summe = summe + n; }", "block");
    expect(s && quasic_execute(q, s) == 0 && quasic_execute(q, s) == 0 && value_of(q, "summe") == 10,
           "9. Skript mit Block zweimal: summe = 10");
    int64_t dummy;
    expect(!quasic_get_variable(q, "n", &dummy), "9. n gibt es außerhalb des Blocks nicht");
    quasic_script_free(s);
    quasic_free(q);

    printf("%s\n", failures ? "Es gibt Fehler." : "Alles gut.");
    return failures != 0;
}
