/* Folge 4.1 (unverändert aus Folge 3.1): der Beweis. Mehrere QuasiC-Interpreter rechnen gleichzeitig in eigenen Threads.
 * Jeder Thread führt immer wieder eines der beiden Beispiele aus, jedes Mal mit einem frischen
 * Interpreter: rechteck_a.qc (breite 6, hoehe 7) oder rechteck_b.qc (breite 100, hoehe 3).
 * Beide benutzen dieselben Namen. Mit globalem Zustand kämen sie sich in die Quere;
 * so muss flaeche immer 42 bzw. 300 sein. Das prüft jeder Thread über quasic_get_variable.
 *
 *   ./threads [Threads] [Durchläufe] > /dev/null     Vorgabe: 4 Threads, je 1000 Durchläufe
 *   (print schreibt auf stdout; die Zusammenfassung kommt auf stderr)
 * Rückgabe: 0 = alle Durchläufe richtig. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include "quasic.h"

typedef struct {
    const char *path;
    int64_t expected;
    int runs;
    int wrong;
} Job;

static void *work(void *arg)
{
    Job *job = arg;
    for (int i = 0; i < job->runs; i++) {
        QuasiC *q = quasic_new();               /* ein eigener Interpreter */
        if (!q) { perror("quasic_new"); exit(2); }
        int64_t area = 0;
        if (quasic_run_file(q, job->path) != 0
            || !quasic_get_variable(q, "flaeche", &area) || area != job->expected)
            job->wrong++;
        quasic_free(q);
    }
    return NULL;
}

int main(int argc, char **argv)
{
    int threads = argc > 1 ? atoi(argv[1]) : 4;
    int runs = argc > 2 ? atoi(argv[2]) : 1000;
    if (threads < 1 || runs < 1) { fprintf(stderr, "Aufruf: %s [Threads] [Durchläufe]\n", argv[0]); return 2; }
    pthread_t *t = calloc(threads, sizeof *t);
    Job *jobs = calloc(threads, sizeof *jobs);
    for (int i = 0; i < threads; i++) {
        jobs[i] = (Job){ i % 2 ? "beispiele/rechteck_b.qc" : "beispiele/rechteck_a.qc", i % 2 ? 300 : 42, runs, 0 };
        pthread_create(&t[i], NULL, work, &jobs[i]);
    }
    int wrong = 0;
    for (int i = 0; i < threads; i++) {
        pthread_join(t[i], NULL);
        wrong += jobs[i].wrong;
    }
    fprintf(stderr, "%d Threads, je %d Durchläufe, falsch: %d\n", threads, runs, wrong);
    free(t);
    free(jobs);
    return wrong != 0;
}
