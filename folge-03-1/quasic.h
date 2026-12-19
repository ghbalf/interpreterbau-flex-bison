/* Folge 3.1: die C-Schnittstelle von QuasiC.
 *
 * Jeder Interpreter ist ein eigenes Objekt (QuasiC *). Es gibt keinen globalen Zustand:
 * Mehrere Interpreter können gleichzeitig laufen, auch in verschiedenen Threads.
 * Ein einzelnes Objekt darf aber immer nur von einem Thread zur selben Zeit benutzt werden.
 *
 * Variablen bleiben im Objekt erhalten: Ein zweiter Aufruf von quasic_run_file mit
 * demselben Objekt sieht die Variablen des ersten.
 *
 * Bewusst klein: Code aus Zeichenketten und einzelne Ausdrücke (eval) kommen in einer späteren Folge. */
#ifndef QUASIC_H
#define QUASIC_H
#include <stdint.h>
#include <stdio.h>

typedef struct QuasiC QuasiC;

/* Schalter für die sichtbaren Ausgaben (wie auf der Kommandozeile) */
enum {
    QUASIC_SHOW_TOKENS    = 1 << 0,   /* -t */
    QUASIC_SHOW_STEPS     = 1 << 1,   /* -r */
    QUASIC_SHOW_TREE      = 1 << 2,   /* --baum */
    QUASIC_SHOW_GRAPHVIZ  = 1 << 3,   /* -d: nur Graphviz ausgeben, nicht rechnen */
    QUASIC_SHOW_VARIABLES = 1 << 4    /* --variablen */
};

QuasiC *quasic_new(void);                                  /* NULL, wenn kein Speicher da ist */
void    quasic_free(QuasiC *q);
void    quasic_set_options(QuasiC *q, unsigned options);

/* Programm lesen, prüfen, ausführen. Rückgabe: Anzahl der Fehler (0 = alles gut).
 * name steht vor jeder Fehlermeldung (wie bei GCC); NULL = ohne Dateinamen. */
int quasic_run_stream(QuasiC *q, FILE *in, const char *name);
int quasic_run_file(QuasiC *q, const char *path);

/* Wert einer Variablen abfragen. Rückgabe: 1 = gefunden (Wert in *value), 0 = unbekannt. */
int quasic_get_variable(const QuasiC *q, const char *name, int64_t *value);

#endif
