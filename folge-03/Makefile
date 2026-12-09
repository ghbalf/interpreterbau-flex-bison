CFLAGS = -Wall -Wextra -O2
FLEX  ?= flex
BISON ?= bison

quasic: quasic.tab.c lex.yy.c ast.c symbole.c ast.h symbole.h ausgabe.h
	$(CC) $(CFLAGS) -o $@ quasic.tab.c lex.yy.c ast.c symbole.c $(LDFLAGS)

quasic.tab.c quasic.tab.h: quasic.y
	$(BISON) -Wall -Wcounterexamples -d quasic.y

lex.yy.c: quasic.l quasic.tab.h
	$(FLEX) quasic.l

# AST als Bild, z. B.: make baum PROGRAMM=beispiele/flaeche.qc
PROGRAMM ?= beispiele/flaeche.qc
baum: quasic
	./quasic -d $(PROGRAMM) | dot -Tsvg -o ast.svg
	./quasic -d $(PROGRAMM) | dot -Tpng -o ast.png

test: quasic
	./test.sh

clean:
	rm -f quasic quasic.exe quasic.tab.* lex.yy.c ast.svg ast.png

.PHONY: baum test clean
