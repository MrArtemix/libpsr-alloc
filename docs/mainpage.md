libpsr-alloc — Référence technique                         {#mainpage}
====================================

[TOC]

# 1. Présentation du projet

**libpsr-alloc** est un allocateur mémoire personnalisé déterministe, basé sur
`mmap`, ciblant Linux x86-64, écrit en C99 standard. Il remplace `malloc()` /
`free()` par un allocateur rigoureusement spécifié reposant directement sur
l'appel système `mmap()`, gérant une unique page de 4 Kio avec **zéro surcharge
de métadonnées in-page**.

| Attribut            | Valeur                                                   |
|---------------------|----------------------------------------------------------|
| **Identifiant**     | `UVCI/PSR2102/CDC-EX1/2026-001`                          |
| **Version**         | 1.0.0                                                    |
| **Langage**         | C99 (ISO/IEC 9899:1999)                                  |
| **Plateforme**      | Linux x86-64 (noyau ≥ 4.15)                              |
| **Type**            | Bibliothèque statique / implémentation de référence      |
| **Architecture**    | Monolithique (unité de traduction unique)                |
| **Dépendances**     | libc, POSIX.1-2008                                       |
| **Licence**         | MIT                                                      |

## 1.1 Objectifs

- **Rigueur pédagogique** — implémenter les primitives d'allocation (split,
  coalesce, first-fit, métadonnées hors-bande) à partir des principes
  fondamentaux.
- **Correction formelle** — six invariants (INV-1..6) vérifiés entre chaque
  paire d'appels de l'API publique.
- **Aucune complexité accidentelle** — une unique unité de traduction de
  moins de 300 LOC.
- **Auditabilité** — couverture 100 % des chemins critiques, zéro
  avertissement des sanitizers.

## 1.2 Cas d'usage

| Cas d'usage                            | Public cible                    |
|----------------------------------------|---------------------------------|
| Enseignement des internes d'allocateur | Étudiants, enseignants          |
| Référence pour allocateurs embarqués   | Ingénieurs firmware             |
| Expérimentation en forensique mémoire  | Chercheurs en sécurité          |
| Benchmarks d'allocation déterministe   | Chercheurs systèmes             |
| Base de comparaison pour revue de code | Instructeurs C / relecteurs     |

## 1.3 Public cible

- **Développeurs** intégrant `libpsr-alloc` dans des projets C
- **Architectes** évaluant les compromis de conception d'allocateurs
- **DevOps** déployant et monitorant la bibliothèque
- **Auditeurs** vérifiant les affirmations de correction et de sûreté

---

# 2. Navigation

| Section                                        | Objet                                    |
|------------------------------------------------|------------------------------------------|
| @ref architecture.md "Architecture"            | Décomposition système, vues C4           |
| @ref diagrams.md "Diagrammes techniques"       | Diagrammes de séquence, classes, flux    |
| @ref advanced.md "Conception avancée"          | Décisions, compromis, scalabilité        |
| @ref operations.md "Exploitation"              | Observabilité, sécurité, CI/CD           |
| @ref visuals.md "Ressources visuelles"         | Sorties console, tableaux de bord        |

La référence de l'API publique est générée automatiquement par Doxygen à
partir de `alloc.h` et `alloc.c` — voir les onglets **Fichiers** et **Globals**.

---

# 3. Structure du projet

```
libpsr-alloc/
├── alloc.h              # Interface publique (annotée Doxygen)
├── alloc.c              # Implémentation centrale
├── test_alloc.c         # Harnais de tests autosuffisant (12 batteries)
├── demo.c               # Console interactive REPL (prise en main)
├── Makefile             # Système de build (7 cibles)
├── README.md            # Document utilisateur de haut niveau
├── docs/
│   ├── Doxyfile         # Configuration Doxygen
│   ├── mainpage.md      # Ce fichier — point d'entrée de la référence technique
│   ├── architecture.md  # Architecture + vues C4
│   ├── diagrams.md      # Diagrammes séquence, classes, flux de données
│   ├── advanced.md      # Décisions, compromis, scalabilité, échec
│   ├── operations.md    # Observabilité, sécurité, tests, déploiement
│   └── visuals.md       # Ressources visuelles
└── .gitignore
```

| Répertoire / fichier | Rôle                                                 |
|----------------------|------------------------------------------------------|
| `alloc.h`            | Types publics, constantes, prototypes de l'API       |
| `alloc.c`            | État, auxiliaires internes, corps des fonctions      |
| `test_alloc.c`       | 12 batteries de tests automatisées (T-01..T-12)      |
| `demo.c`             | Console interactive REPL pour piloter l'allocateur   |
| `Makefile`           | `make all / test / asan / fanalyzer / prod / demo / clean` |
| `docs/`              | Fichiers d'entrée Doxygen et sortie HTML générée     |
| `README.md`          | Document d'accueil, démarrage rapide, résumé API     |

---

# 4. Installation et build

## 4.1 Prérequis

| Composant | Minimum | Rôle                                       |
|-----------|---------|--------------------------------------------|
| GCC       | 9.3.0   | Compilation C99, `-fanalyzer`, ASAN        |
| GNU Make  | 4.2     | Automatisation du build                    |
| Linux     | 4.15    | Prise en charge de `mmap` MAP_ANONYMOUS    |
| Doxygen   | 1.9     | (Optionnel) génération de documentation    |
| Graphviz  | 2.40    | (Optionnel) rendu des diagrammes           |

## 4.2 Bootstrap en une ligne

```bash
sudo apt install -y gcc make git doxygen graphviz
git clone https://github.com/uvci-psr2102/libpsr-alloc.git
cd libpsr-alloc && make test
```

## 4.3 Cibles Make

| Cible            | Effet                                                   |
|------------------|---------------------------------------------------------|
| `make all`       | Compile + exécute les 12 batteries (cible par défaut)   |
| `make test`      | Alias de `all`                                          |
| `make asan`      | Compile avec AddressSanitizer + UBSan, puis exécute     |
| `make fanalyzer` | Analyse statique avec `gcc -fanalyzer`                  |
| `make prod`      | Binaire production optimisé et strippé (`-O2 -s`)       |
| `make demo`      | Compile et lance la console interactive REPL            |
| `make clean`     | Supprime tous les artefacts de compilation              |
| `make help`      | Affiche toutes les cibles disponibles                   |

## 4.4 Génération de la documentation

```bash
cd docs
doxygen Doxyfile
# Généré : docs/html/index.html
xdg-open html/index.html
```

## 4.5 Intégration dans un projet tiers

```bash
cp alloc.h alloc.c /chemin/vers/votre/projet/src/
```

Extrait Makefile minimal :

```make
CFLAGS += -std=c99 -Wall -Wextra
OBJS    = alloc.o mon_app.o

mon_app: $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^
```

---

# 5. Utilisation

## 5.1 Exemple minimal

```c
#include "alloc.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    if (init_alloc() != 0) { perror("init_alloc"); return 1; }

    char *nom   = alloc(32);
    char *email = alloc(64);
    if (!nom || !email) { cleanup(); return 1; }

    strcpy(nom,   "UVCI PSR2102");
    strcpy(email, "contact@uvci.edu.ci");
    printf("%s <%s>\n", nom, email);

    dealloc(email);
    dealloc(nom);
    return cleanup();
}
```

Compiler et exécuter :

```bash
gcc -Wall -Wextra -std=c99 -o demo demo.c alloc.c
./demo
```

## 5.2 Exemple d'introspection

```c
init_alloc();
(void)alloc(64);
(void)alloc(128);
print_alloc_state();   /* Dump interne complet sur stdout */
cleanup();
```

## 5.3 Console interactive (prise en main)

Le projet fournit `demo.c`, une console REPL autonome permettant de piloter
l'allocateur à la main, sans écrire le moindre code C supplémentaire.

```bash
make demo
```

Commandes interactives :

| Commande              | Effet                                              |
|-----------------------|----------------------------------------------------|
| `init`                | Appelle `init_alloc()` (mmap 4 Kio)                |
| `alloc <taille>`      | Alloue `<taille>` octets, retourne un ID           |
| `dealloc <id>`        | Libère le bloc correspondant à l'ID                |
| `write <id> <texte>`  | Écrit du texte dans un bloc alloué                 |
| `read <id>`           | Affiche le contenu d'un bloc                       |
| `state`               | Affiche l'état interne (`print_alloc_state`)       |
| `list`                | Liste les pointeurs actifs avec leur ID            |
| `cleanup`             | Restitue la page au noyau                          |
| `help`                | Affiche l'aide complète                            |
| `quit`                | Quitte la console                                  |

Exemple de session observant le coalescing :

```
libpsr-alloc > init
libpsr-alloc > alloc 64
libpsr-alloc > alloc 128
libpsr-alloc > dealloc 1
libpsr-alloc > dealloc 0
libpsr-alloc > state          # -> 1 seul bloc libre 4096 o
libpsr-alloc > cleanup
libpsr-alloc > quit
```

## 5.4 Sonde de stress / fragmentation

```c
#define N 256
char *ptrs[N];

init_alloc();
for (int i = 0; i < N; i++) ptrs[i] = alloc(8);
for (int i = 0; i < N; i += 2) dealloc(ptrs[i]);     /* indices pairs */
print_alloc_state();                                  /* vue fragmentée */
for (int i = 1; i < N; i += 2) dealloc(ptrs[i]);     /* coalesce total */
print_alloc_state();                                  /* bloc libre unique */
cleanup();
```

---

# 6. Résumé de l'API publique C

| Fonction                        | Objet                                         |
|---------------------------------|-----------------------------------------------|
| `int init_alloc(void)`          | Acquérir une région mmap de 4 Kio             |
| `char *alloc(int size)`         | Allocation First-Fit avec split               |
| `void dealloc(char *ptr)`       | Libération avec coalescing immédiat           |
| `int cleanup(void)`             | Restituer la page au noyau                    |
| `void print_alloc_state(void)`  | Afficher l'état interne sur stdout            |

Les signatures complètes, préconditions, post-conditions et modes d'erreur
sont documentés en ligne dans `alloc.h` et accessibles via l'onglet
**Fichiers** de Doxygen.

---

# 7. Conventions de codage

| Préoccupation        | Règle                                                    |
|----------------------|----------------------------------------------------------|
| **Standard**         | ISO C99 strict, aucune extension GNU                     |
| **Nommage**          | `snake_case` pour fonctions/variables, `UPPER_SNAKE` pour macros |
| **Indentation**      | 4 espaces, pas de tabulations                            |
| **Longueur de ligne**| 80 colonnes                                              |
| **Accolades**        | Style K&R                                                |
| **Commentaires**     | Compatibles Doxygen (`/** ... */`) sur chaque symbole public |
| **Includes**         | En-têtes projet entre guillemets, système entre chevrons |
| **Fonctions statiques**| Toutes les fonctions non publiques marquées `static`  |
| **Avertissements**   | Zéro sous `-Wall -Wextra -Wpedantic -Wshadow`            |
| **Globales**         | Seules `g_page` et `g_head`, toutes deux `static`        |

## 7.1 Conventions de commit

```
feat: ajoute l'heuristique best-fit derrière le flag DC-02-BF
fix:  protège contre cur->next NULL dans la cascade coalesce
test: ajoute T-13 pour dealloc avec pointeur inconnu
docs: documente les exigences d'alignement ARM64
refactor: extrait la logique de split dans un auxiliaire
```

## 7.2 Gate pré-commit

```bash
make clean && make test && make asan && make fanalyzer
```

Les quatre commandes doivent réussir pour qu'un commit soit acceptable.
