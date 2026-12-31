# Interpreterbau mit Flex und Bison

Code und Begleitdokumente zur Videoserie „Interpreterbau mit Flex und Bison“ von Alfred.
Später kommt LLVM dazu.

Jede Folge hat einen eigenen Ordner mit lauffähigem Code und einem Begleitdokument (`README.md`) zum Nachlesen.

| Folge | Thema | Video | Ordner |
|---|---|---|---|
| 1 | Was ist ein Interpreter? Ein Rechner mit Flex und Bison | [YouTube](https://youtu.be/80fRWKPnl8s) | [`folge-01/`](folge-01/) |
| 1.1 | Ganzzahlen im Computer (Extra-Video) | [YouTube](https://youtu.be/9wCfmPVAbU4) | [`folge-01-1/`](folge-01-1/) |
| 2 | Erst der Baum, dann die Rechnung: AST und Tree-Walker | [YouTube](https://youtu.be/GsyOD4CzC3I) | [`folge-02/`](folge-02/) |
| 3 | Wie merkt sich ein Programm etwas? Variablen und Symboltabelle (QuasiC) | [YouTube](https://youtu.be/Dn4rQ7Muj2A) | [`folge-03/`](folge-03/) |
| 3.1 | QuasiC ohne globale Variablen: reentrant, threadsicher, mit C-Schnittstelle | [YouTube](https://youtu.be/QKEdbs4nOoI) | [`folge-03-1/`](folge-03-1/) |
| 4 | Wenn und solange: if und while, Vergleiche, Blöcke mit Gültigkeitsbereich | [YouTube](https://youtu.be/ga7tUBfZH3w) | [`folge-04/`](folge-04/) |

## Selbst ausprobieren

Voraussetzung: Linux (oder WSL unter Windows) mit Flex, Bison, GCC und Make.
Unter Debian/Ubuntu: `sudo apt install flex bison gcc make`

```
git clone https://github.com/ghbalf/interpreterbau-flex-bison.git
cd interpreterbau-flex-bison/folge-01
make
echo "2*(3+4)" | ./rechner
```

## Wer hat das gemacht?

- **Idee, Stimme und Entscheidungen:** Alfred
- **Umsetzung, Animation und Code:** mit Niklaus (KI-Assistent, Claude)

Lizenz: MIT (siehe `LICENSE`).
