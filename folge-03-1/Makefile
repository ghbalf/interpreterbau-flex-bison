CFLAGS = -Wall -Wextra -O2
FLEX  ?= flex
BISON ?= bison
QUELLEN = quasic.tab.c lex.yy.c ast.c symbols.c

quasic: main.c $(QUELLEN) quasic.h internal.h
	$(CC) $(CFLAGS) -o $@ main.c $(QUELLEN) $(LDFLAGS)

quasic.tab.c quasic.tab.h: quasic.y
	$(BISON) -Wall -Wcounterexamples -d quasic.y

lex.yy.c lex.yy.h: quasic.l quasic.tab.h
	$(FLEX) --header-file=lex.yy.h quasic.l

quasic.tab.c: lex.yy.h

# Der Beweis: mehrere Interpreter in mehreren Threads (braucht pthreads)
threads: threads.c $(QUELLEN) quasic.h internal.h
	$(CC) $(CFLAGS) -o $@ threads.c $(QUELLEN) -lpthread $(LDFLAGS)

# Test der C-Schnittstelle: lesen/ausführen getrennt, Zeichenketten, ein Skript in mehreren Threads
api_test: api_test.c $(QUELLEN) quasic.h internal.h
	$(CC) $(CFLAGS) -o $@ api_test.c $(QUELLEN) -lpthread $(LDFLAGS)

# AST als Bild, z. B.: make baum SKRIPT=beispiele/flaeche.qc
SKRIPT ?= beispiele/flaeche.qc
baum: quasic
	./quasic -d $(SKRIPT) | dot -Tsvg -o ast.svg
	./quasic -d $(SKRIPT) | dot -Tpng -o ast.png

test: quasic threads api_test
	./test.sh
	./threads 4 1000 > /dev/null
	./api_test > /dev/null

clean:
	rm -f quasic quasic.exe threads threads.exe api_test api_test.exe quasic.tab.* lex.yy.c lex.yy.h ast.svg ast.png

.PHONY: baum test clean
