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

# AST als Bild, z. B.: make baum PROGRAMM=beispiele/flaeche.qc
PROGRAMM ?= beispiele/flaeche.qc
baum: quasic
	./quasic -d $(PROGRAMM) | dot -Tsvg -o ast.svg
	./quasic -d $(PROGRAMM) | dot -Tpng -o ast.png

test: quasic threads
	./test.sh
	./threads 4 1000 > /dev/null

clean:
	rm -f quasic quasic.exe threads threads.exe quasic.tab.* lex.yy.c lex.yy.h ast.svg ast.png

.PHONY: baum test clean
