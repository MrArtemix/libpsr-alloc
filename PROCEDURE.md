# PROCÉDURE DE COMPILATION, TEST ET DÉMO

**Projet** : PSR2102 — Exercice 1 · Gestionnaire de Mémoire Personnalisé
**Version** : 1.0.0
**Durée totale** : < 5 minutes

---

## 0. Prérequis

### 0.1 Vérifier la chaîne d'outils

```bash
gcc --version    # requis : >= 9.3.0
make --version   # requis : >= 4.2
uname -m         # doit afficher : x86_64 (ou arm64 sur Mac Apple Silicon)
```

### 0.2 Installer si nécessaire (Ubuntu / Debian)

```bash
sudo apt update
sudo apt install -y gcc make git
```

### 0.3 Installer si nécessaire (macOS)

```bash
xcode-select --install
```

### 0.4 Se placer dans le répertoire du projet

```bash
cd "PROJET/Exercice I"
ls alloc.h alloc.c test_alloc.c Makefile    # vérifier la présence
```

---

## 1. COMPILATION

### 1.1 Nettoyage préalable

```bash
make clean
```

**Sortie attendue** :

```
rm -f test_alloc test_alloc_asan test_alloc_prod *.o core
```

### 1.2 Compilation développement (recommandée)

Build strict avec tous les warnings activés (`-Wall -Wextra -Wpedantic -Wshadow
-Wformat=2 -std=c99 -g`).

```bash
make
```

**Sortie attendue** : compilation silencieuse (aucun warning) suivie de
l'exécution automatique des 12 tests. Le binaire `test_alloc` est créé dans
le répertoire courant.

### 1.3 Variantes de compilation disponibles

| Commande | Flags | Usage |
|---|---|---|
| `make` ou `make all` | `-Wall -Wextra -Wpedantic -Wshadow -Wformat=2 -std=c99 -g` | Développement + tests |
| `make test` | Idem `make all` | Alias |
| `make asan` | `-fsanitize=address,undefined -g -std=c99` | Validation mémoire |
| `make fanalyzer` | `-fanalyzer -Wall -Wextra -std=c99` | Analyse statique |
| `make prod` | `-O2 -s -std=c99` | Binaire production minimal |
| `make clean` | — | Nettoyage |
| `make help` | — | Aide |

### 1.4 Compilation manuelle (sans Make)

```bash
gcc -Wall -Wextra -Wpedantic -Wshadow -Wformat=2 \
    -std=c99 -g -o test_alloc alloc.c test_alloc.c
```

---

## 2. TESTS

### 2.1 Exécution de la batterie standard

```bash
./test_alloc
```

**Sortie attendue** :

```
============================================================
  PSR2102 — Exercice 1 : Tests du gestionnaire mémoire
  Plan de tests §15 — 12 batteries T-01..T-12
============================================================
[T-01] init_alloc() -> 1 bloc libre 4096 o, retour 0          [ OK ]
[T-02] alloc(7) non-multiple de 8 -> NULL                     [ OK ]
[T-03] alloc(0) taille nulle -> NULL                          [ OK ]
[T-04] alloc(8192) dépasse page -> NULL                       [ OK ]
[T-05] alloc(64)+alloc(128)+alloc(256) -> 3 ptr distincts     [ OK ]
[T-06] memset(a,0xAA,64) : intégrité après dealloc(b)         [ OK ]
[T-07] dealloc(b)+dealloc(a) : blocs adjacents fusionnés      [ OK ]
[T-08] dealloc all -> alloc(4096) != NULL                     [ OK ]
[T-09] alloc(8) dans bloc de 16 libéré -> résidu 8 o          [ OK ]
[T-10] 512 alloc(8) puis alloc(8) sur page pleine -> NULL     [ OK ]
[T-11] dealloc(p) x2 : message stderr, pas de crash           [ OK ]
[T-12] cleanup() : retour 0, g_page=NULL, noeuds libérés      [ OK ]
------------------------------------------------------------
  Résultat : 12 réussis ·  0 échoués · 12 total
============================================================
```

**Code de retour** : `0` si tous les tests passent, `1` sinon.

```bash
echo $?     # doit afficher 0
```

### 2.2 Vérification avec AddressSanitizer

Détecte les fuites mémoire, dépassements, use-after-free et comportements
indéfinis.

```bash
make clean
make asan
```

**Sortie attendue** : 12/12 tests + aucune ligne `==ERROR==` + code de
sortie `0`.

### 2.3 Vérification analyse statique

```bash
make clean
make fanalyzer
```

**Sortie attendue** : compilation silencieuse, **zéro avertissement**.

### 2.4 Gate pré-commit complète

À exécuter avant tout commit — les quatre étapes doivent réussir.

```bash
make clean && make test && make asan && make fanalyzer && echo "OK: pret a commit"
```

### 2.5 Matrice des 12 tests

| ID | Groupe | Ce qui est vérifié | Référence CDC |
|---|---|---|---|
| T-01 | Initialisation | `init_alloc()` crée un bloc libre 4096 o | BF-01 |
| T-02 | Erreur alloc | Rejet d'une taille non multiple de 8 | BNF-02 |
| T-03 | Erreur alloc | Rejet de `alloc(0)` | BNF-02 |
| T-04 | Erreur alloc | Rejet de `alloc(8192)` (hors page) | BF-07 |
| T-05 | Allocations | 3 allocations successives distinctes | BF-02 |
| T-06 | Intégrité | Les données utilisateur ne sont pas corrompues par `dealloc` | BF-03 |
| T-07 | Coalescing | Fusion de 2 blocs adjacents | DC-04 |
| T-08 | Coalescing total | Retour à un bloc unique après libération complète | DC-04 |
| T-09 | Split | Split produit un résidu de 8 o | DC-05 |
| T-10 | Remplissage | 512 allocations de 8 o remplissent la page, la 513e échoue | BF-07 |
| T-11 | Double-free | Deuxième `dealloc` détecté sans crash | BF-08 |
| T-12 | Nettoyage | `cleanup()` restitue la page et réinitialise l'état | BF-04 |

---

## 3. DÉMO

### 3.1 Démo rapide intégrée (incluse dans `test_alloc`)

Après la matrice de tests, le binaire affiche automatiquement une
démonstration de `print_alloc_state()` avec deux allocations :

```
Démonstration print_alloc_state() après init + 2 allocs :

+------------------------------------------------------------+
|     ÉTAT DU GESTIONNAIRE DE MÉMOIRE — PSR2102              |
+------------------------------------------------------------+
|  Page : 0x10c5de000  Taille : 4096 octets                  |
+----+------------------+---------+---------------------------+
| ID |   Adresse début  |  Taille | État                      |
+----+------------------+---------+---------------------------+
|  0 | 0x10c5de000      |     64  | [ALLOUÉ]                  |
|  1 | 0x10c5de040      |    128  | [ALLOUÉ]                  |
|  2 | 0x10c5de0c0      |   3904  | [LIBRE ]                  |
+----+------------------+---------+---------------------------+
|  Libre  :  3904 o ( 95.3%)   Alloué :   192 o (  4.7%)     |
|  Blocs  : 3 (1 libres + 2 alloués)      INV-5 : OK          |
+------------------------------------------------------------+
```

### 3.2 Démo personnalisée — créer `demo.c`

Créer un fichier `demo.c` à côté de `alloc.c` et `alloc.h` :

```c
/* demo.c — démonstration interactive de libpsr-alloc */
#include "alloc.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    printf("=== DEMO libpsr-alloc ===\n\n");

    /* Étape 1 : initialisation */
    printf("[1] init_alloc() ...\n");
    if (init_alloc() != 0) { perror("init_alloc"); return 1; }
    print_alloc_state();

    /* Étape 2 : trois allocations de tailles variées */
    printf("[2] alloc(64), alloc(128), alloc(256) ...\n");
    char *a = alloc(64);
    char *b = alloc(128);
    char *c = alloc(256);
    if (!a || !b || !c) { cleanup(); return 1; }
    strcpy(a, "UVCI PSR2102");
    strcpy(b, "Gestionnaire de memoire personnalise");
    strcpy(c, "Universite Virtuelle de Cote d'Ivoire");
    printf("    a = %p -> \"%s\"\n", (void*)a, a);
    printf("    b = %p -> \"%s\"\n", (void*)b, b);
    printf("    c = %p -> \"%s\"\n", (void*)c, c);
    print_alloc_state();

    /* Étape 3 : libération du bloc central + coalescing */
    printf("[3] dealloc(b) ...\n");
    dealloc(b);
    print_alloc_state();

    /* Étape 4 : double-free volontaire */
    printf("[4] dealloc(b) une seconde fois (double-free attendu) ...\n");
    dealloc(b);

    /* Étape 5 : libération complète */
    printf("\n[5] dealloc(a), dealloc(c) ...\n");
    dealloc(a);
    dealloc(c);
    print_alloc_state();

    /* Étape 6 : nettoyage final */
    printf("[6] cleanup() ...\n");
    return cleanup();
}
```

### 3.3 Compilation et exécution de la démo

```bash
gcc -Wall -Wextra -std=c99 -o demo alloc.c demo.c
./demo
```

### 3.4 Résultat attendu de la démo

La démo montre six états successifs :

1. **Après `init_alloc`** : 1 bloc libre de 4096 o
2. **Après 3 `alloc`** : 4 blocs (64 + 128 + 256 alloués, 3648 libres)
3. **Après `dealloc(b)`** : 4 blocs (64 alloué, 128 libre, 256 alloué, 3648 libre) — pas de coalescing car les 2 blocs libres ne sont pas adjacents
4. **Double-free** : message `[dealloc] ERREUR : double-free détecté sur 0x...` sur `stderr`, pas de crash
5. **Après libération complète** : 1 bloc libre de 4096 o (coalescing cascade)
6. **Après `cleanup`** : retour 0, page restituée au noyau

### 3.5 Démo avec trace des appels système

Pour visualiser les appels `mmap` / `munmap` au niveau noyau (Linux
uniquement) :

```bash
strace -e mmap,munmap ./test_alloc 2>&1 | grep -E '(mmap|munmap)' | tail
```

**Sortie attendue** :

```
mmap(NULL, 4096, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0) = 0x7f3a2b1c0000
munmap(0x7f3a2b1c0000, 4096)            = 0
```

Un `mmap` + un `munmap` par cycle `init_alloc` / `cleanup` — conformité
BNF-03 visible au niveau système.

### 3.6 Démo avec Valgrind (optionnel)

```bash
valgrind --leak-check=full --show-leak-kinds=all ./test_alloc
```

**Sortie attendue** : aucun `definitely lost`, aucun `indirectly lost`,
récapitulatif `All heap blocks were freed`.

---

## 4. DÉPANNAGE

### 4.1 `make: gcc: command not found`

Installer la chaîne d'outils :

```bash
sudo apt install -y gcc make          # Ubuntu
xcode-select --install                # macOS
```

### 4.2 Warnings à la compilation

Aucun warning ne doit apparaître. En cas de warning, vérifier :
- Version de GCC (`gcc --version`) — requis ≥ 9.3.0
- Absence de modifications locales de `alloc.c` ou `alloc.h`

### 4.3 Un test échoue

Identifier le test en échec dans la sortie, puis relancer sous ASAN pour
plus de détails :

```bash
make clean && make asan
```

### 4.4 `mmap` échoue avec ENOMEM

Vérifier les limites mémoire du processus :

```bash
ulimit -v                              # mémoire virtuelle autorisée
cat /proc/sys/vm/overcommit_memory     # politique d'overcommit
```

### 4.5 Sur macOS, `MAP_ANONYMOUS` non défini

Le code utilise `MAP_ANONYMOUS` (POSIX). Sur certaines versions de macOS,
il faut utiliser `MAP_ANON`. Aucune modification nécessaire sur le cluster
UVCI cible (Ubuntu 20.04/22.04).

---

## 5. PROCÉDURE EXPRESS (3 lignes)

Pour un juré ou une démo rapide :

```bash
cd "PROJET/Exercice I"
make clean && make test
./test_alloc | tail -20
```

Résultat attendu : **12/12 tests réussis** + tableau de bord
`print_alloc_state()`.

---

## 6. LIVRABLES DE RÉFÉRENCE

| Fichier | Taille | Description |
|---|---|---|
| `alloc.h` | ~12 Ko | Interface publique annotée Doxygen |
| `alloc.c` | ~13 Ko | Implémentation (7 fonctions) |
| `test_alloc.c` | ~9 Ko | 12 batteries de tests |
| `Makefile` | ~3 Ko | 6 cibles de build |
| `README.md` | ~35 Ko | Documentation projet |
| `docs/` | ~75 Ko | Documentation Doxygen (6 fichiers .md) |
| `images_diagram/` | ~1 Mo | 18 diagrammes PNG + sources .mmd |

---

**Contact** : `amanvon.atta@uvci.edu.ci`
**Référence** : `UVCI/PSR2102/CDC-EX1/2026-001`
