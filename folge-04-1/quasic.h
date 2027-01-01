/* Folge 4.1 (unverändert aus Folge 4): die C-Schnittstelle von QuasiC (wie Folge 3.1, dazu QUASIC_SHOW_TRACE).
 *
 * Jeder Interpreter ist ein eigenes Objekt (QuasiC *). Es gibt keinen globalen Zustand:
 * Mehrere Interpreter können gleichzeitig laufen, auch in verschiedenen Threads.
 * Ein einzelnes Objekt darf aber immer nur von einem Thread zur selben Zeit benutzt werden.
 *
 * Variablen bleiben im Objekt erhalten: Ein zweiter Aufruf von quasic_run_file mit
 * demselben Objekt sieht die Variablen des ersten.
 *
 * QuasiC-Quelltexte heißen Skripte, weil sie interpretiert werden. Ein Skript kann aus
 * einer Datei oder aus einer Zeichenkette kommen.
 *
 * Bewusst klein: einzelne Ausdrücke mit Ergebnis (eval) kommen in einer späteren Folge. */
#ifndef QUASIC_H
#define QUASIC_H
#include <stdint.h>
#include <stdio.h>

typedef struct QuasiC QuasiC;              /* ein Interpreter */
typedef struct QuasiCScript QuasiCScript;  /* ein gelesenes Skript */

/* Schalter für die sichtbaren Ausgaben (wie auf der Kommandozeile) */
enum {
    QUASIC_SHOW_TOKENS    = 1 << 0,   /* -t */
    QUASIC_SHOW_STEPS     = 1 << 1,   /* -r */
    QUASIC_SHOW_TREE      = 1 << 2,   /* --baum */
    QUASIC_SHOW_GRAPHVIZ  = 1 << 3,   /* -d: nur Graphviz ausgeben, nicht rechnen */
    QUASIC_SHOW_VARIABLES = 1 << 4,   /* --variablen */
    QUASIC_SHOW_TRACE     = 1 << 5    /* --spur: jede ausgeführte Anweisung zeigen */
};

QuasiC *quasic_new(void);                                  /* NULL, wenn kein Speicher da ist */
void    quasic_free(QuasiC *q);
void    quasic_set_options(QuasiC *q, unsigned options);

/* ---- Lesen und Ausführen getrennt ----
 * quasic_parse_… liest ein Skript und prüft den Satzbau. Bei Syntaxfehlern werden die
 * Fehler gemeldet, und das Ergebnis ist NULL. name steht vor jeder Fehlermeldung
 * (wie bei GCC); NULL = ohne Namen. q liefert nur die Schalter und meldet die Fehler.
 *
 * quasic_execute prüft das Skript gegen die Variablen dieses Interpreters (unbekannte
 * Variable, doppelt angemeldet …) und führt es dann aus. Rückgabe: Anzahl der Fehler.
 * Ein Skript kann man beliebig oft ausführen, auch in verschiedenen Interpretern und
 * auch gleichzeitig in mehreren Threads: Beim Ausführen wird es nicht verändert.
 * Achtung: Meldet ein Skript Variablen an (int64 x = …;), klappt das im selben
 * Interpreter nur einmal; beim zweiten Mal ist x schon angemeldet.
 *
 * Später (Plan, noch nicht da): quasic_save / quasic_load für vorkompilierte Skripte
 * und Bibliotheken, sobald QuasiC Funktionen hat. */
QuasiCScript *quasic_parse_stream(QuasiC *q, FILE *in, const char *name);
QuasiCScript *quasic_parse_file(QuasiC *q, const char *path);
QuasiCScript *quasic_parse_string(QuasiC *q, const char *code, const char *name);
int           quasic_execute(QuasiC *q, const QuasiCScript *script);
void          quasic_script_free(QuasiCScript *script);

/* ---- Abkürzungen: lesen und gleich einmal ausführen ----
 * Rückgabe: Anzahl der Fehler (0 = alles gut). */
int quasic_run_stream(QuasiC *q, FILE *in, const char *name);
int quasic_run_file(QuasiC *q, const char *path);
int quasic_run_string(QuasiC *q, const char *code, const char *name);

/* Wert einer Variablen abfragen. Rückgabe: 1 = gefunden (Wert in *value), 0 = unbekannt. */
int quasic_get_variable(const QuasiC *q, const char *name, int64_t *value);

#endif
