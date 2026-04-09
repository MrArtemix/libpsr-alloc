# Makefile - PSR2102 Exercice 1 : Gestionnaire de memoire
#
# Cibles :
#   make           -> compile et execute les tests (defaut)
#   make test      -> identique a make
#   make asan      -> compile avec AddressSanitizer et execute les tests
#   make fanalyzer -> analyse statique via gcc -fanalyzer
#   make prod      -> binaire production optimise
#   make demo      -> compile et lance la console interactive
#   make clean     -> supprime les binaires et les fichiers temporaires
#   make help      -> affiche cette liste

CC    = gcc
STD   = -std=c99
WARN  = -Wall -Wextra -Wpedantic -Wshadow -Wformat=2
DBG   = -g

SRC   = alloc.c test_alloc.c
HDR   = alloc.h

BIN       = test_alloc
BIN_ASAN  = test_alloc_asan
BIN_PROD  = test_alloc_prod
BIN_DEMO  = demo_cli

# Cible par defaut : compilation + tests
.PHONY: all
all: test

# Compilation developpement (tous les warnings actives)
$(BIN): $(SRC) $(HDR)
	$(CC) $(WARN) $(STD) $(DBG) -o $(BIN) $(SRC)

.PHONY: test
test: $(BIN)
	./$(BIN)

# Build + run sous AddressSanitizer et UBSan
.PHONY: asan
asan: $(SRC) $(HDR)
	$(CC) -fsanitize=address,undefined $(DBG) $(STD) $(WARN) \
	    -o $(BIN_ASAN) $(SRC)
	./$(BIN_ASAN)

# Analyse statique fournie par GCC
.PHONY: fanalyzer
fanalyzer: $(SRC) $(HDR)
	$(CC) -fanalyzer $(WARN) $(STD) -o $(BIN) $(SRC)

# Binaire optimise pour livraison
.PHONY: prod
prod: $(SRC) $(HDR)
	$(CC) -O2 -s $(STD) -o $(BIN_PROD) $(SRC)

# Console interactive pour piloter l'allocateur a la main
$(BIN_DEMO): alloc.c demo.c $(HDR)
	$(CC) $(WARN) $(STD) $(DBG) -o $(BIN_DEMO) alloc.c demo.c

.PHONY: demo
demo: $(BIN_DEMO)
	./$(BIN_DEMO)

# Nettoyage des binaires et artefacts
.PHONY: clean
clean:
	rm -f $(BIN) $(BIN_ASAN) $(BIN_PROD) $(BIN_DEMO) *.o core

.PHONY: help
help:
	@echo "Cibles disponibles :"
	@echo "  make all        - compile et execute les tests (defaut)"
	@echo "  make test       - alias de make all"
	@echo "  make asan       - tests sous AddressSanitizer + UBSan"
	@echo "  make fanalyzer  - analyse statique GCC"
	@echo "  make prod       - binaire optimise pour production"
	@echo "  make demo       - compile et lance la console interactive"
	@echo "  make clean      - supprime les binaires"
