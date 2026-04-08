# ============================================================================
#  Makefile — PSR2102 Exercice 1 : Gestionnaire de Mémoire Personnalisé
#  Réf. CDC  : §11.1 Workflow de compilation
#  Règles    : all · test · asan · fanalyzer · prod · clean
# ============================================================================

CC        = gcc
STD       = -std=c99
WARN      = -Wall -Wextra -Wpedantic -Wshadow -Wformat=2
DBG       = -g
SRC       = alloc.c test_alloc.c
HDR       = alloc.h

# Binaires
BIN       = test_alloc
BIN_ASAN  = test_alloc_asan
BIN_PROD  = test_alloc_prod
BIN_DEMO  = demo_cli

# ----------------------------------------------------------------------------
#  Cible par défaut : compilation développement + exécution tests
# ----------------------------------------------------------------------------
.PHONY: all
all: test

# ----------------------------------------------------------------------------
#  Compilation développement (tous warnings)
# ----------------------------------------------------------------------------
$(BIN): $(SRC) $(HDR)
	$(CC) $(WARN) $(STD) $(DBG) -o $(BIN) $(SRC)

.PHONY: test
test: $(BIN)
	./$(BIN)

# ----------------------------------------------------------------------------
#  AddressSanitizer — BNF-04 (0 erreur attendue)
# ----------------------------------------------------------------------------
.PHONY: asan
asan: $(SRC) $(HDR)
	$(CC) -fsanitize=address,undefined $(DBG) $(STD) $(WARN) \
	    -o $(BIN_ASAN) $(SRC)
	./$(BIN_ASAN)

# ----------------------------------------------------------------------------
#  Analyse statique GCC — BNF-05 (0 warning attendu)
# ----------------------------------------------------------------------------
.PHONY: fanalyzer
fanalyzer: $(SRC) $(HDR)
	$(CC) -fanalyzer $(WARN) $(STD) -o $(BIN) $(SRC)

# ----------------------------------------------------------------------------
#  Production — binaire minimal optimisé
# ----------------------------------------------------------------------------
.PHONY: prod
prod: $(SRC) $(HDR)
	$(CC) -O2 -s $(STD) -o $(BIN_PROD) $(SRC)

# ----------------------------------------------------------------------------
#  Demo interactive — console REPL pour piloter l'allocateur a la main
# ----------------------------------------------------------------------------
$(BIN_DEMO): alloc.c demo.c $(HDR)
	$(CC) $(WARN) $(STD) $(DBG) -o $(BIN_DEMO) alloc.c demo.c

.PHONY: demo
demo: $(BIN_DEMO)
	./$(BIN_DEMO)

# ----------------------------------------------------------------------------
#  Nettoyage
# ----------------------------------------------------------------------------
.PHONY: clean
clean:
	rm -f $(BIN) $(BIN_ASAN) $(BIN_PROD) $(BIN_DEMO) *.o core

# ----------------------------------------------------------------------------
#  Aide
# ----------------------------------------------------------------------------
.PHONY: help
help:
	@echo "Cibles disponibles :"
	@echo "  make all        - compilation + tests (défaut)"
	@echo "  make test       - compile et exécute les 12 batteries"
	@echo "  make asan       - tests sous AddressSanitizer"
	@echo "  make fanalyzer  - analyse statique GCC"
	@echo "  make prod       - binaire production optimisé"
	@echo "  make demo       - compile et lance la console interactive"
	@echo "  make clean      - supprime les binaires"
