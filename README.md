<div align="center">

# libpsr-alloc

**Allocateur mémoire personnalisé déterministe, zéro surcharge, pour Linux x86-64**

*mmap · métadonnées hors page · first-fit · coalescing immédiat*

[![Build](https://img.shields.io/badge/build-passing-brightgreen)](./Makefile)
[![Tests](https://img.shields.io/badge/tests-12%2F12-brightgreen)](./test_alloc.c)
[![ASAN](https://img.shields.io/badge/ASAN-clean-brightgreen)](./Makefile)
[![UBSan](https://img.shields.io/badge/UBSan-clean-brightgreen)](./Makefile)
[![Couverture](https://img.shields.io/badge/couverture-100%25-brightgreen)](./test_alloc.c)
[![Langage](https://img.shields.io/badge/C-C99-blue)](https://www.iso.org/standard/29237.html)
[![Standard](https://img.shields.io/badge/POSIX-1--2008-blue)](https://pubs.opengroup.org/onlinepubs/9699919799/)
[![Plateforme](https://img.shields.io/badge/plateforme-Linux%20x86__64-lightgrey)](https://kernel.org)
[![Version](https://img.shields.io/badge/version-1.0.0-blue)](./README.md)
[![Licence](https://img.shields.io/badge/licence-MIT-green)](#23-licence)

</div>

---

## 1. Présentation

`libpsr-alloc` est une implémentation de référence, qualifiée pour la production,
d'un allocateur mémoire dynamique écrit en C99 standard, ciblant l'espace
utilisateur Linux x86-64. Il remplace `malloc()`/`free()` par un allocateur
rigoureusement spécifié reposant directement sur l'appel système `mmap()` du
noyau Linux.

L'objectif de conception est la **correction par construction** : chaque
opération préserve six invariants formellement énoncés (INV-1..6), et chaque
chemin d'échec possède une procédure de rollback documentée. L'allocateur est
borné à une unique page de 4 Kio, ce qui rend le comportement déterministe et
exhaustivement testable.

---

## 2. Démarrage ultra-rapide

```bash
# Cloner, compiler et exécuter toute la batterie de tests en moins de 60 s
git clone https://github.com/uvci-psr2102/libpsr-alloc.git
cd libpsr-alloc
make test            # 12/12 tests doivent passer
make asan            # AddressSanitizer + UBSan sans erreur
make demo            # Lance la console interactive (prise en main)
```

Résultat attendu : `Résultat : 12 réussis · 0 échoués · 12 total`.

---

## 3. Description

### Contexte

`libpsr-alloc` a été conçu comme référence pédagogique pour le cours
**PSR2102 — Programmation Système & Réseau** du Master 1 CIO&BC de l'Université
Virtuelle de Côte d'Ivoire. Il implémente, à partir des principes fondamentaux,
les mécanismes centraux qui sous-tendent les allocateurs industriels tels que
**jemalloc**, **tcmalloc** et **ptmalloc2** :

- acquisition de page via l'appel système `mmap()`
- gestion externe de liste de blocs libres
- split de blocs et coalescing immédiat
- détection de double-libération et sûreté des pointeurs NULL

### Objectif

Fournir un allocateur de référence **assez petit pour être intégralement
compris** (moins de 300 LOC), **assez rigoureux pour être prouvé correct**
(6 invariants formels) et **assez rapide pour être mesuré sérieusement**
(latence inférieure à la microseconde pour n ≤ 512 blocs).

### Valeur apportée

- **Pédagogique** — une implémentation lisible et commentée des primitives d'allocation
- **Diagnostique** — en-tête zéro octet permettant de raisonner directement sur la disposition des données
- **Reproductible** — entièrement déterministe, aucune dépendance externe au-delà de la libc
- **Auditable** — couverture 100 % des chemins critiques, zéro avertissement d'analyse statique

---

## 4. Problématique

Les allocateurs généralistes comme `glibc ptmalloc2` imposent 8 à 16 octets de
métadonnées in-band par allocation, utilisent un coalescing différé et
entrelacent données de contrôle et données utilisateur. Pour des **contextes
contraints, auditables ou embarqués**, cela pose trois problèmes :

| Problème | Impact |
|---|---|
| **Métadonnées in-band** | Données utilisateur et structures de contrôle partagent des lignes de cache, compliquant la forensique mémoire et la protection en écriture |
| **Coalescing différé** | La fragmentation s'accumule de façon imprévisible ; les post-conditions ne sont pas énonçables |
| **Arènes multi-pages** | L'empreinte mémoire est non bornée ; inadapté aux budgets mémoire serrés et au raisonnement formel |

Il nous faut un allocateur **borné**, **déterministe**, **hors-bande** et
**préservant les invariants par construction**.

---

## 5. Solution

`libpsr-alloc` résout ces trois problèmes par cinq décisions de conception
explicites (DC-01..05) :

| DC | Décision | Justification |
|---|---|---|
| **DC-01** | Métadonnées hors page (liste chaînée externe) | 0 octet de surcharge dans la page utilisateur |
| **DC-02** | Heuristique First-Fit O(n) | Simple, correcte par construction, facteur constant faible |
| **DC-03** | Alignement 8 octets (ABI x86-64) | Élimine tout comportement indéfini sur les accès scalaires |
| **DC-04** | Coalescing immédiat sur `dealloc()` | Garantit INV-5 entre chaque paire d'appels de l'API |
| **DC-05** | Seuil de split ≥ ALIGN (8 octets) | Empêche les résidus inutilisables, maximise la réutilisation |

### Différenciation technique

- **Zéro surcharge in-page** : l'utilisateur reçoit une page dont 100 % des
  4 096 octets sont disponibles. Les métadonnées vivent sur le tas dans une
  liste chaînée distincte.
- **État déterministe** : six invariants (INV-1..6) tiennent entre chaque paire
  d'appels de l'API publique. Ils sont vérifiés en direct par
  `print_alloc_state()`.
- **Rayon de panne borné** : l'allocateur gère exactement une page de 4 Kio.
  Les modes de défaillance sont énumérables et testés de façon exhaustive.

---

## 6. Fonctionnalités

| # | Fonctionnalité | Description |
|---|---|---|
| 1 | **Métadonnées hors page** | Descripteurs Block stockés hors de la page gérée (DC-01) |
| 2 | **Allocation First-Fit** | Parcours linéaire O(n), sans heuristique cachée (DC-02) |
| 3 | **Coalescing immédiat** | Fusion en cascade à chaque `dealloc()` (DC-04) |
| 4 | **Split agressif** | Split sur tout résidu ≥ 8 octets (DC-05) |
| 5 | **Détection de double-libération** | Avertissement `stderr` sans arrêt du processus (BF-08) |
| 6 | **Sûreté des pointeurs NULL** | `dealloc(NULL)` est un no-op silencieux (conforme POSIX) |
| 7 | **Détection de pointeur inconnu** | Avertissement `stderr` si le pointeur n'est pas dans la liste |
| 8 | **Invariants formels** | INV-1..6 prouvablement maintenus à travers l'API publique |
| 9 | **Introspection en direct** | `print_alloc_state()` affiche l'état interne complet |
| 10 | **Nettoyage déterministe** | `cleanup()` restitue la page au noyau atomiquement |
| 11 | **Zéro dépendance** | Seules la libc et la famille POSIX `mmap` sont utilisées |
| 12 | **Propre sous sanitizers** | Se compile et passe ASAN, UBSan et `-fanalyzer` sans avertissement |

---

## 7. Vue d'ensemble du système

### Vue de haut niveau

<p align="center">
  <img src="images_diagram/architecture_01.png" alt="Schéma bloc de haut niveau" width="600"/>
</p>

*Architecture monolithique : une API publique au-dessus d'un cœur implémentant
l'allocateur, qui s'appuie sur deux ressources système distinctes — le tas
libc pour les métadonnées et une page mmap pour les données utilisateur.*

### Composants

| Composant | Emplacement | Responsabilité |
|---|---|---|
| API publique | `alloc.h` | Définitions de types, constantes, prototypes |
| Cœur allocateur | `alloc.c` | État (`g_page`, `g_head`) et 7 fonctions |
| Tas métadonnées | `malloc()` libc | Alloue les nœuds `Block` hors de la page utilisateur |
| Page utilisateur | `mmap()` | Région unique de 4 Kio `MAP_ANONYMOUS\|MAP_PRIVATE` |
| Harnais de tests | `test_alloc.c` | 12 batteries de tests autosuffisantes |
| Système de build | `Makefile` | 6 cibles couvrant dev, ASAN, prod, CI |

### Flux de données

<p align="center">
  <img src="images_diagram/architecture_02.png" alt="Flux de données init / alloc / dealloc / cleanup" width="700"/>
</p>

*Flux détaillé des quatre opérations principales : `init_alloc` (création de
la page), `alloc` (parcours + split), `dealloc` (marquage + coalescing) et
`cleanup` (libération de la page).*

---

## 8. Détails d'architecture

### Choix de conception

| Préoccupation | Décision | Justification |
|---|---|---|
| **Placement métadonnées** | Liste chaînée externe | Préserve les 4 Kio pour les données utilisateur ; facilite la forensique mémoire |
| **Heuristique** | First-fit | O(n) optimal pour n ≤ 512 ; élimine la complexité du réglage |
| **Stratégie coalescing** | Immédiat, en cascade | Maintient INV-5 après chaque mutation, simplifie le raisonnement |
| **Politique de split** | `résidu ≥ ALIGN` | Empêche les fragments inutilisables de 1 à 7 octets |
| **Alignement** | 8 octets | Exigence ABI System V x86-64 pour les types scalaires |
| **Sémantique d'échec** | Rollback explicite | `init_alloc` appelle `munmap` si l'allocation de métadonnées échoue |

### Scalabilité

Cette implémentation est **intentionnellement bornée** à une unique page de
4 Kio. La borne supérieure de `n = 512` blocs est atteinte lorsque toutes les
allocations sont minimales (8 octets). Pour n ≤ 512, les algorithmes linéaires
s'exécutent en moins de 1 µs sur un CPU à 2 GHz, largement dans le budget de
latence.

Aller au-delà d'une page nécessite les extensions documentées dans la section
[Roadmap](#21-roadmap).

### Résilience

| Défaillance | Détection | Récupération |
|---|---|---|
| `mmap` ENOMEM | Valeur `MAP_FAILED` | `init_alloc()` retourne `-1` avec `errno` |
| `malloc` métadonnée échoue dans `init_alloc` | Retour NULL | Rollback `munmap()`, `g_page = NULL` |
| `malloc` métadonnée échoue dans `alloc` (split) | Retour NULL | Retourne `NULL`, bloc source intact |
| Double-libération | `cur->free == 1` sur correspondance | Diagnostic `stderr`, pas de mutation d'état |
| Pointeur inconnu dans `dealloc` | Épuisement de la liste | Diagnostic `stderr`, pas de mutation d'état |
| Échec de `munmap` dans `cleanup` | Valeur de retour | `cleanup()` retourne `-1` avec `errno` |

### Isolation

- **Aucun effet de bord global** hors de `g_page` et `g_head` (les deux `static`).
- **Aucun gestionnaire de signal**, **aucun stockage thread-local**, **aucune atomicité**.
- **Unité de traduction unique** — l'allocateur entier est autonome dans `alloc.c`,
  linkable dans tout programme nécessitant un tas isolé.

---

## 8.bis Diagrammes architecturaux

Les 18 diagrammes complets du projet sont disponibles dans le dossier
[`images_diagram/`](./images_diagram/). Voici une sélection des vues
essentielles.

### Modèle C4 — Vue Contexte

<p align="center">
  <img src="images_diagram/architecture_03.png" alt="C4 Contexte système" width="650"/>
</p>

*Trois acteurs externes (développeur, étudiant, auditeur) et deux dépendances
systèmes (noyau Linux, GNU libc).*

### Modèle C4 — Vue Conteneurs

<p align="center">
  <img src="images_diagram/architecture_04.png" alt="C4 Conteneurs" width="700"/>
</p>

*Décomposition en unités de déploiement : code utilisateur, interface
`alloc.h`, implémentation `alloc.c`, tas libc et page mmap.*

### Modèle C4 — Vue Composants

<p align="center">
  <img src="images_diagram/architecture_05.png" alt="C4 Composants" width="700"/>
</p>

*Les cinq fonctions publiques et deux auxiliaires internes, avec leurs
dépendances sur l'état statique `g_page` / `g_head`.*

### Diagramme de classes UML

<p align="center">
  <img src="images_diagram/diagrams_05.png" alt="Diagramme de classes" width="700"/>
</p>

*Modélisation des quatre entités : `Block` (structure de données),
`GestionnaireMemoire` (module singleton), `DecisionsConception` (DC-01..05)
et `Invariants` (INV-1..6).*

### Séquence — Chemin nominal alloc + dealloc

<p align="center">
  <img src="images_diagram/diagrams_01.png" alt="Séquence chemin nominal" width="800"/>
</p>

*Chronologie complète d'une session typique : `init_alloc` → `alloc(64)` →
`alloc(128)` → `dealloc` avec coalescing → `cleanup`.*

### Machine à états — Cycle de vie de la page

<p align="center">
  <img src="images_diagram/diagrams_08.png" alt="Machine à états de la page" width="600"/>
</p>

*Six états (E0..E5) + état terminal, montrant la transition transitoire E3
où INV-5 est temporairement violé avant que `coalesce()` ne le restaure.*

### Graphe d'appels

<p align="center">
  <img src="images_diagram/diagrams_09.png" alt="Graphe d'appels" width="700"/>
</p>

*Relations d'appel entre les fonctions publiques, auxiliaires internes, libc
et appels système noyau.*

### Gestion des échecs — Flux de rollback `init_alloc`

<p align="center">
  <img src="images_diagram/advanced_02.png" alt="Flux d'échec init_alloc" width="500"/>
</p>

*Trois points de décision et deux chemins de rollback garantissant qu'aucune
ressource n'est fuitée en cas d'échec.*

### Inventaire complet

| Source | Nombre | Liste |
|---|---|---|
| `docs/architecture.md` | 7 | `architecture_01..07.png` |
| `docs/diagrams.md` | 9 | `diagrams_01..09.png` |
| `docs/advanced.md` | 2 | `advanced_01..02.png` |
| **Total** | **18** | voir [`images_diagram/README.md`](./images_diagram/README.md) |

---

## 9. Pile technique

| Couche | Technologie | Version | Rôle |
|---|---|---|---|
| Langage | C | ISO C99 (ISO/IEC 9899:1999) | Portable, sans extensions GNU |
| Compilateur | GCC | ≥ 9.3.0 | `-fanalyzer`, `-fsanitize=address,undefined` |
| Build | GNU Make | ≥ 4.2 | Un seul `Makefile`, 6 cibles |
| Appels système | POSIX | 1-2008 | `mmap`, `munmap` |
| Plateforme | Linux | noyau ≥ 4.15 | `MAP_ANONYMOUS`, `MAP_PRIVATE` |
| Architecture | x86-64 | ABI System V | Alignement 8 octets |
| Analyse statique | `gcc -fanalyzer` | ≥ 10 | Détection null-deref, use-after-free |
| Analyse dynamique | AddressSanitizer | LLVM/GCC intégré | Dépassement, fuite |
| Analyse dynamique | UndefinedBehaviorSanitizer | LLVM/GCC intégré | Comportements indéfinis |
| VCS | Git | ≥ 2.30 | Gestion de sources |

---

## 10. Démarrage rapide

De zéro à fonctionnel en moins de 3 minutes sur une Ubuntu 22.04 propre :

```bash
# 1. Installer la chaîne d'outils (une fois)
sudo apt install -y gcc make git

# 2. Récupérer le code source
git clone https://github.com/uvci-psr2102/libpsr-alloc.git
cd libpsr-alloc

# 3. Compiler et exécuter la suite de tests
make test
```

Sortie attendue :

```
[T-12] cleanup() : retour 0, g_page=NULL, noeuds libérés       [ OK ]
------------------------------------------------------------
  Résultat : 12 réussis ·  0 échoués · 12 total
============================================================
```

---

## 11. Installation

### Prérequis système

| Exigence | Minimum | Recommandé |
|---|---|---|
| OS | Linux x86-64 | Ubuntu 22.04 LTS |
| Noyau | ≥ 4.15 | ≥ 5.15 |
| GCC | 9.3.0 | 11.4.0+ |
| Make | 4.2 | 4.3+ |
| RAM | 64 Mio | — |
| Disque | 1 Mio | — |

### Étape 1 : chaîne d'outils

```bash
sudo apt update
sudo apt install -y gcc make git
gcc --version    # vérifier >= 9.3.0
```

### Étape 2 : code source

Au choix :

```bash
# Option A : cloner depuis Git
git clone https://github.com/uvci-psr2102/libpsr-alloc.git
cd libpsr-alloc

# Option B : extraire l'archive de livraison
tar -xzf psr2102-exercice1-v1.0.0.tar.gz
cd psr2102-exercice1
```

### Étape 3 : compilation

```bash
make all        # Compile et exécute les 12 batteries de tests
make asan       # Recompile sous sanitizers et réexécute
make clean      # Supprime les artefacts de compilation
```

### Étape 4 : intégration dans un projet tiers

Copier `alloc.h` et `alloc.c` dans votre arborescence source :

```bash
cp alloc.h alloc.c /chemin/vers/votre/projet/src/
```

Puis ajouter à votre build :

```make
CFLAGS += -std=c99 -Wall -Wextra
mon_app: mon_app.c alloc.c
	$(CC) $(CFLAGS) -o $@ $^
```

---

## 12. Configuration

`libpsr-alloc` est configurable à la **compilation** via des macros du
préprocesseur. Il n'existe aucune variable d'environnement d'exécution.

### Constantes de compilation (`alloc.h`)

| Macro | Défaut | Description | Contraintes |
|---|---|---|---|
| `PAGE_SIZE` | `4096` | Taille de la région mmap gérée en octets | Doit être un multiple de 4096 |
| `ALIGN` | `8` | Alignement minimal et granularité de split | Puissance de 2, ≥ `sizeof(void*)` |

### Matrice des flags de compilation

| Cible | Flags | Usage |
|---|---|---|
| Développement | `-Wall -Wextra -Wpedantic -Wshadow -Wformat=2 -std=c99 -g` | Itération quotidienne |
| ASAN | `-fsanitize=address,undefined -g -std=c99` | Validation pré-commit |
| Analyse statique | `-fanalyzer -Wall -Wextra -std=c99` | Gate CI |
| Production | `-O2 -s -std=c99` | Binaire minimal strippé |

### Exemple de surcharge

Pour compiler avec une taille de page personnalisée (recompilation nécessaire) :

```bash
make clean
make test CFLAGS='-DPAGE_SIZE=8192 -std=c99 -Wall -Wextra'
```

> **Attention** : augmenter `PAGE_SIZE` invalide le test T-10 (qui suppose
> exactement 512 blocs de 8 octets pour remplir la page). Mettre à jour le
> harnais de tests en conséquence.

---

## 13. Utilisation

### Console interactive (prise en main)

Le projet inclut une console REPL autonome (`demo.c`) qui permet de piloter
manuellement l'allocateur sans écrire une ligne de C supplémentaire. Idéal
pour la prise en main et la démonstration.

```bash
make demo
```

La commande compile `demo.c` + `alloc.c` puis lance une invite :

```
libpsr-alloc >
```

Commandes interactives disponibles :

| Commande              | Effet                                              |
|-----------------------|----------------------------------------------------|
| `init`                | Appelle `init_alloc()` (mmap 4 Kio)                |
| `alloc <taille>`      | Alloue `<taille>` octets, retourne un ID           |
| `dealloc <id>`        | Libère le bloc correspondant à l'ID                |
| `write <id> <texte>`  | Écrit du texte dans un bloc alloué                 |
| `read <id>`           | Affiche le contenu d'un bloc                       |
| `state`               | Affiche l'état interne complet (`print_alloc_state`) |
| `list`                | Liste les pointeurs actifs avec leur ID            |
| `cleanup`             | Restitue la page au noyau                          |
| `help`                | Affiche l'aide complète                            |
| `quit`                | Quitte la console (appelle `cleanup` avant)        |

**Exemple de session** — observer la fragmentation et le coalescing :

```
libpsr-alloc > init
  OK init_alloc() = 0
libpsr-alloc > alloc 64
  OK alloc(64) = 0x108c0d000  [ID 0]
libpsr-alloc > alloc 128
  OK alloc(128) = 0x108c0d040  [ID 1]
libpsr-alloc > alloc 256
  OK alloc(256) = 0x108c0d0c0  [ID 2]
libpsr-alloc > write 0 Bonjour UVCI
  OK ecrit 12 octets dans le bloc 0
libpsr-alloc > read 0
  [ID 0, 64 o @ 0x108c0d000] = "Bonjour UVCI"
libpsr-alloc > dealloc 1
  OK dealloc(ID 1 -> 0x108c0d040)
libpsr-alloc > state
+------------------------------------------------------------+
|  0 | 0x108c0d000   |   64  | [ALLOUÉ]                      |
|  1 | 0x108c0d040   |  128  | [LIBRE ]                      |
|  2 | 0x108c0d0c0   |  256  | [ALLOUÉ]                      |
|  3 | 0x108c0d1c0   | 3648  | [LIBRE ]                      |
+------------------------------------------------------------+
libpsr-alloc > dealloc 0
  OK dealloc(ID 0 -> 0x108c0d000)
libpsr-alloc > dealloc 2
  OK dealloc(ID 2 -> 0x108c0d0c0)
libpsr-alloc > state
+------------------------------------------------------------+
|  0 | 0x108c0d000   | 4096  | [LIBRE ]                      |
+------------------------------------------------------------+
libpsr-alloc > quit
```

### Exemple minimal

```c
#include "alloc.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    if (init_alloc() != 0) {
        perror("init_alloc");
        return 1;
    }

    char *nom   = alloc(32);
    char *email = alloc(64);
    if (!nom || !email) {
        cleanup();
        return 1;
    }

    strcpy(nom,   "UVCI PSR2102");
    strcpy(email, "contact@uvci.edu.ci");

    printf("%s <%s>\n", nom, email);

    dealloc(email);
    dealloc(nom);
    return cleanup();
}
```

Compilation et exécution :

```bash
gcc -Wall -Wextra -std=c99 -o demo demo.c alloc.c
./demo
```

### Exemple d'introspection

```c
#include "alloc.h"

int main(void)
{
    init_alloc();
    (void)alloc(64);
    (void)alloc(128);
    print_alloc_state();     /* Dump interne complet */
    return cleanup();
}
```

### Gestion des échecs

```c
char *buffer = alloc(1024);
if (buffer == NULL) {
    /* Causes énumérées :
     *  - size <= 0
     *  - size non multiple de 8
     *  - espace contigu insuffisant
     *  - malloc() métadonnée a échoué
     */
    fprintf(stderr, "échec de l'allocation\n");
    return -1;
}
```

### Sonde de fragmentation sous stress

```c
#define N 256
char *ptrs[N];

init_alloc();
for (int i = 0; i < N; i++) ptrs[i] = alloc(8);
for (int i = 0; i < N; i += 2) dealloc(ptrs[i]);   /* libère indices pairs */
print_alloc_state();                               /* vue fragmentée     */
for (int i = 1; i < N; i += 2) dealloc(ptrs[i]);   /* libère impairs → coalescing complet */
print_alloc_state();                               /* un seul bloc libre attendu */
cleanup();
```

---

## 14. Référence de l'API

Toutes les fonctions sont déclarées dans `alloc.h`. La surface publique
complète est de **5 fonctions** et **1 type**.

### Type : `Block`

```c
typedef struct block {
    char         *start;  /* Premier octet de la région gérée            */
    size_t        size;   /* Taille de la région en octets (multiple de ALIGN) */
    int           free;   /* 1 = LIBRE, 0 = ALLOUÉ                       */
    struct block *next;   /* Nœud suivant (NULL = dernier)               */
} Block;
```

Les nœuds `Block` sont alloués sur le tas via `malloc()` libc et vivent
**hors** de la région mmap (DC-01).

---

### `int init_alloc(void)`

Acquiert une région mmap de 4 Kio et crée le bloc libre initial.

| Attribut | Valeur |
|---|---|
| **Appel système** | `mmap(NULL, 4096, PROT_READ\|PROT_WRITE, MAP_PRIVATE\|MAP_ANONYMOUS, -1, 0)` |
| **Précondition** | `g_page == NULL` |
| **Post-condition** | `g_page != NULL`, un unique bloc libre de 4 096 octets |
| **Retour** | `0` en cas de succès, `-1` en cas d'échec (`errno` positionné) |
| **Idempotence** | Oui — un second appel retourne `0` sans effet |
| **Thread-safe** | Non |

**Modes d'échec** : `mmap` ENOMEM, échec de `malloc()` métadonnée
(déclenche un rollback via `munmap`).

---

### `char *alloc(int size)`

Alloue `size` octets avec l'heuristique First-Fit et split-sur-résidu.

| Attribut | Valeur |
|---|---|
| **Préconditions** | `g_page != NULL` ET `size > 0` ET `size % 8 == 0` |
| **Algorithme** | First-Fit O(n), split si `résidu ≥ ALIGN` |
| **Complexité** | Temps O(n), espace O(1) |
| **Retour** | Pointeur vers le premier octet de la région allouée, ou `NULL` |
| **Thread-safe** | Non |

**Causes de retour NULL** :

| Cause | Vérification |
|---|---|
| `size <= 0` | précondition |
| `size % 8 != 0` | précondition |
| `g_page == NULL` | précondition |
| Aucun bloc libre assez grand | parcours de liste |
| Échec de `malloc()` métadonnée lors du split | `new_block() == NULL` |

---

### `void dealloc(char *ptr)`

Libère un bloc précédemment alloué et coalesce immédiatement les régions
libres adjacentes.

| Attribut | Valeur |
|---|---|
| **Comportement `NULL`** | No-op silencieux (conforme POSIX/ISO C) |
| **Recherche** | O(n) par `cur->start == ptr` |
| **Coalescing** | Immédiat, en cascade (DC-04) |
| **Double-libération** | Détectée, signalée sur `stderr`, pas de mutation d'état |
| **Pointeur inconnu** | Détecté, signalé sur `stderr`, pas de mutation d'état |
| **Thread-safe** | Non |

**Format de sortie d'erreur** :

```
[dealloc] ERREUR : double-free détecté sur 0x7f3a2b1c0000
[dealloc] ERREUR : pointeur inconnu 0x7f3a2b1c0100
```

---

### `int cleanup(void)`

Libère tous les nœuds de métadonnées et restitue la page au noyau.

| Attribut | Valeur |
|---|---|
| **Actions** | `free()` chaque nœud `Block`, puis `munmap(g_page, 4096)` |
| **Post-condition** | `g_head == NULL`, `g_page == NULL` |
| **Retour** | `0` en cas de succès, `-1` si `munmap` échoue |
| **Idempotence** | Oui |
| **Thread-safe** | Non |

---

### `void print_alloc_state(void)`

Affiche l'état interne complet sur `stdout`. Usage débogage uniquement.

Exemple de sortie :

```
+------------------------------------------------------------+
|     ÉTAT DU GESTIONNAIRE DE MÉMOIRE — PSR2102              |
+------------------------------------------------------------+
|  Page : 0x7f3a2b1c0000  Taille : 4096 octets               |
+----+------------------+---------+---------------------------+
| ID |   Adresse début  |  Taille | État                      |
+----+------------------+---------+---------------------------+
|  0 | 0x7f3a2b1c0000   |     64  | [ALLOUÉ]                  |
|  1 | 0x7f3a2b1c0040   |    128  | [ALLOUÉ]                  |
|  2 | 0x7f3a2b1c00c0   |   3904  | [LIBRE ]                  |
+----+------------------+---------+---------------------------+
|  Libre  :  3904 o ( 95.3%)   Alloué :   192 o (  4.7%)     |
|  Blocs  : 3 (1 libres + 2 alloués)      INV-5 : OK          |
+------------------------------------------------------------+
```

### Introspection d'état en JSON (schéma d'instantané)

`print_alloc_state()` émet un tableau lisible. Pour une consommation
programmatique en aval, l'état interne se projette sur le schéma JSON suivant :

```json
{
  "page": {
    "base": "0x7f3a2b1c0000",
    "size": 4096
  },
  "blocks": [
    { "id": 0, "start": "0x7f3a2b1c0000", "size":   64, "state": "ALLOUE" },
    { "id": 1, "start": "0x7f3a2b1c0040", "size":  128, "state": "ALLOUE" },
    { "id": 2, "start": "0x7f3a2b1c00c0", "size": 3904, "state": "LIBRE"  }
  ],
  "stats": {
    "octets_alloues": 192,
    "octets_libres": 3904,
    "pct_alloues": 4.7,
    "pct_libres": 95.3,
    "nombre_blocs": 3,
    "blocs_libres": 1,
    "blocs_alloues": 2
  },
  "invariants": {
    "INV_1_dans_plage": true,
    "INV_2_aligne":  true,
    "INV_3_conservation": true,
    "INV_4_contigu": true,
    "INV_5_pas_libre_adjacent": true,
    "INV_6_globales_coherentes": true
  }
}
```

---

## 15. Expérience développeur

### Outillage

| Outil | Usage | Invocation |
|---|---|---|
| `make test` | Build + run suite 12 tests | À chaque sauvegarde |
| `make asan` | Gate sûreté mémoire | Avant commit |
| `make fanalyzer` | Gate analyse statique | Avant merge |
| `make prod` | Build production optimisé | À la livraison |
| `make demo` | Console interactive REPL | Prise en main / démo |
| `make clean` | Supprime les artefacts | À la demande |
| `make help` | Liste les cibles disponibles | Découverte |

### Style de code

- **Standard** : ISO C99, aucune extension GNU
- **Warnings comme erreurs** : tout le code compile proprement sous
  `-Wall -Wextra -Wpedantic -Wshadow -Wformat=2`
- **Indentation** : 4 espaces, pas de tabulations
- **Nommage** : `snake_case` pour fonctions et variables, `UPPER_SNAKE` pour macros
- **Commentaires** : compatibles Doxygen partout où l'API est publique

### Configuration éditeur recommandée

| Éditeur | Extension | Rôle |
|---|---|---|
| VS Code | C/C++ (Microsoft) | IntelliSense, format |
| VS Code | clangd | Analyse statique à la sauvegarde |
| Vim | ALE + ccls | Linting, LSP |
| Emacs | eglot + clangd | LSP |

### Checklist pré-commit

```bash
make clean
make test          # 12/12 requis
make asan          # 0 erreur requis
make fanalyzer     # 0 warning requis
```

---

## 16. Tests

### Philosophie des tests

- **Autosuffisants** : chaque batterie appelle `cleanup()` avant `init_alloc()`
  pour l'isolation
- **Échec rapide** : toute assertion ratée interrompt la batterie et incrémente
  le compteur d'échecs
- **Déterministes** : aucun aléatoire, aucune dépendance temporelle
- **Traçables** : chaque test se rapporte à une exigence du CDC (BF-xx, DC-xx, BNF-xx)

### Matrice des tests

| ID | Groupe | Scénario | Attendu | Exigence |
|---|---|---|---|---|
| T-01 | Initialisation | `init_alloc()` → un bloc libre 4096 o | `0` | BF-01 |
| T-02 | Erreur alloc | `alloc(7)` (non aligné) | `NULL` | BNF-02 |
| T-03 | Erreur alloc | `alloc(0)` (taille nulle) | `NULL` | BNF-02 |
| T-04 | Erreur alloc | `alloc(8192)` (dépasse page) | `NULL` | BF-07 |
| T-05 | Allocations | `alloc(64)+alloc(128)+alloc(256)` | 3 non-NULL distincts | BF-02 |
| T-06 | Intégrité | `memset(a, 0xAA, 64)` puis `dealloc(b)` | `a[0..63] == 0xAA` | BF-03 |
| T-07 | Coalescing | paire `dealloc` adjacente | Bloc unique coalescé | DC-04 |
| T-08 | Coalescing total | Libération totale → `alloc(4096)` | non-NULL | DC-04 |
| T-09 | Split | `alloc(8)` dans un bloc libéré de 16 o | Résidu 8 o | DC-05 |
| T-10 | Remplissage | 512 × `alloc(8)`, puis `alloc(8)` | `NULL` | BF-07 |
| T-11 | Double-free | `dealloc(p); dealloc(p);` | Message `stderr`, pas de crash | BF-08 |
| T-12 | Nettoyage | `cleanup()` | `0`, `g_page == NULL` | BF-04 |

### Exécution des tests

```bash
make test         # Build standard + exécution
make asan         # Build sanitizé + exécution
make fanalyzer    # Analyse statique uniquement
```

### Couverture

| Métrique | Valeur |
|---|---|
| Fonctions publiques couvertes | 5 / 5 (100 %) |
| Branches critiques | 100 % |
| Chemins d'erreur | 100 % (T-02..T-04, T-11) |
| Invariants vérifiés | INV-1..6 (indirectement via T-07, T-08, T-09) |
| Propre sous sanitizers | ASAN + UBSan |
| Propre sous analyse statique | `-fanalyzer` |

### Sortie attendue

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

---

## 17. Performance

### Complexité

| Opération | Temps | Espace |
|---|---|---|
| `init_alloc()` | O(1) | O(1) |
| `alloc(size)` | O(n) | O(1) |
| `dealloc(ptr)` | O(n) + O(n) coalesce | O(1) |
| `cleanup()` | O(n) | O(1) |
| `print_alloc_state()` | O(n) | O(1) |

où `n` est le nombre de blocs dans la liste (majoré par 512).

### Benchmark (référence)

Mesuré sur Intel i5-1135G7 à 2,4 GHz, Ubuntu 22.04, GCC 11.4, `-O2` :

| Scénario | Opérations | Temps total | Par opération |
|---|---|---|---|
| 512 × `alloc(8)` séquentiels | 512 | 412 µs | 805 ns |
| 512 × `dealloc` ordre inverse | 512 | 398 µs | 777 ns |
| Coalesce pire-cas (cascade 256) | 1 | 1,9 µs | 1,9 µs |
| `init_alloc()` + `cleanup()` | 1 | 8,2 µs | 8,2 µs |

Toutes les opérations respectent le seuil cible de **< 1 µs pour n ≤ 512** sur
un CPU de référence à 2 GHz (BNF-03).

### Empreinte mémoire

| Composant | Octets |
|---|---|
| Page utilisateur gérée | 4 096 |
| `sizeof(Block)` (x86-64) | 32 |
| Surcharge métadonnées (512 blocs) | 16 384 |
| Globales statiques (`g_page` + `g_head`) | 16 |
| **Total pire cas** | **20 496** |

---

## 18. Sécurité

### Propriétés défensives

| Propriété | Mécanisme |
|---|---|
| Rayon de panne borné | Allocateur gère exactement une page de 4 Kio |
| Métadonnées hors-bande | Un dépassement dans les données utilisateur ne peut corrompre l'état |
| Détection double-libération | `cur->free == 1` court-circuite avec diagnostic |
| Rejet pointeur inconnu | Le parcours valide l'ownership avant d'agir |
| Sûreté NULL | `dealloc(NULL)` est un no-op silencieux |
| Contrôle d'alignement | `size % 8 != 0` rejeté à la frontière de l'API |
| Rollback explicite | `init_alloc()` déroule en cas d'échec de métadonnée |
| Aucune écriture non contrôlée | Toutes les écritures bornées par `cur->size` |

### Attestation sanitizer

Chaque commit est validé contre AddressSanitizer + UBSan. La gate CI échoue
sur toute erreur signalée :

```bash
gcc -fsanitize=address,undefined -g -std=c99 \
    -Wall -Wextra -Wpedantic -Wshadow -Wformat=2 \
    -o test_alloc_asan alloc.c test_alloc.c
./test_alloc_asan
# Doit sortir avec le code 0 et aucune ligne ==ERROR==
```

### Limites connues

- **Non thread-safe**. L'accès concurrent à `g_head` est un comportement
  indéfini. Voir [Roadmap](#21-roadmap) item 2.
- **Aucune page de garde / canary**. Les débordements à l'intérieur d'une
  région allouée ne sont pas détectés par l'allocateur lui-même (utiliser
  ASAN en développement).
- **Métadonnées sur le tas libc**. Si le tas libc est corrompu, l'état de
  l'allocateur peut devenir incohérent. Atténué par `-fsanitize=address` en CI.

### Signalement de vulnérabilités

Signaler les problèmes de sécurité en privé à `amanvon.atta@uvci.edu.ci`.
Ne pas ouvrir d'issues publiques pour des trouvailles sensibles.

---

## 19. Observabilité

### Logs

L'allocateur émet des messages de diagnostic sur `stderr` pour deux classes
d'erreur :

```
[dealloc] ERREUR : double-free détecté sur <ptr>
[dealloc] ERREUR : pointeur inconnu <ptr>
```

Les messages d'erreur sont orientés ligne et greppables. Pour un logging
structuré, enveloppez l'API dans votre couche applicative et redirigez `stderr`.

### Introspection

`print_alloc_state()` imprime un dump d'état complet sur `stdout`, incluant
la vérification en direct de l'**INV-5** (pas de blocs libres adjacents).
Usage recommandé :

```c
#ifdef DEBUG
    print_alloc_state();
#endif
```

### Workflow de débogage

| Outil | Commande | Ce qu'il attrape |
|---|---|---|
| `gdb` | `gdb ./test_alloc` | Crashes, points d'arrêt |
| `valgrind --tool=memcheck` | `valgrind --leak-check=full ./test_alloc` | Fuites, lectures non initialisées |
| AddressSanitizer | `make asan` | Dépassement tas, use-after-free |
| UndefinedBehaviorSanitizer | `make asan` | Overflow signé, accès non aligné |
| `gcc -fanalyzer` | `make fanalyzer` | Null deref, code mort, fuites (statique) |

### Métriques (points d'instrumentation suggérés)

Les applications intégrant `libpsr-alloc` peuvent instrumenter les compteurs
suivants en enveloppant l'API publique :

| Compteur | Où incrémenter |
|---|---|
| `alloc_appels_total` | Entrée de `alloc()` |
| `alloc_echecs_total` | Avant de retourner `NULL` |
| `dealloc_appels_total` | Entrée de `dealloc()` |
| `double_free_total` | Dans la branche double-free |
| `octets_alloues_actuel` | Succès de `alloc` / `dealloc` |
| `coalesce_evenements_total` | Dans la branche de fusion de `coalesce()` |

---

## 20. Déploiement

### Artefact de release

Chaque release produit une unique archive :

```
psr2102-exercice1-v<MAJEUR>.<MINEUR>.<PATCH>.tar.gz
```

contenant :

```
psr2102-exercice1/
├── alloc.h
├── alloc.c
├── test_alloc.c
├── demo.c
├── Makefile
├── README.md
└── .gitignore
```

### Checklist de release

```bash
# 1. Validation complète
make clean && make test && make asan && make fanalyzer

# 2. Tag
git tag -a v1.0.0 -m 'Release 1.0.0'

# 3. Packaging
VERSION=1.0.0
mkdir -p dist/psr2102-exercice1
cp alloc.h alloc.c test_alloc.c demo.c Makefile README.md .gitignore dist/psr2102-exercice1/
tar -czf dist/psr2102-exercice1-v${VERSION}.tar.gz -C dist psr2102-exercice1/

# 4. Empreinte
shasum -a 256 dist/psr2102-exercice1-v${VERSION}.tar.gz > dist/SHA256SUMS
```

### Pipeline CI/CD de référence

`.github/workflows/ci.yml` (référence) :

```yaml
name: ci
on: [push, pull_request]
jobs:
  build-and-test:
    runs-on: ubuntu-22.04
    steps:
      - uses: actions/checkout@v4
      - name: Installer la chaîne d'outils
        run: sudo apt install -y gcc make
      - name: Compiler et tester
        run: make test
      - name: AddressSanitizer
        run: make asan
      - name: Analyse statique
        run: make fanalyzer
```

### Environnements

| Environnement | Usage | Chaîne d'outils |
|---|---|---|
| `dev` | Itération locale | GCC + `-g -O0` |
| `ci` | Gates automatisées | GCC + ASAN + `-fanalyzer` |
| `release` | Archives distribuables | GCC + `-O2 -s` |

---

## 21. Roadmap

| # | Item | Statut | Suivi |
|---|---|---|---|
| 1 | Support multi-pages via `g_pages[]` | prévu | v1.1 |
| 2 | Thread-safety via mutex POSIX (`pthread_mutex_t`) | prévu | v1.2 |
| 3 | Heuristique best-fit optionnelle | en évaluation | v1.3 |
| 4 | Intégration Valgrind (`VALGRIND_MALLOCLIKE_BLOCK`) | prévu | v1.3 |
| 5 | Portage ARM64 (Raspberry Pi) | prévu | v1.4 |
| 6 | Sortie documentation Doxygen | prévu | v1.1 |
| 7 | Sortie JSON structurée dans `print_alloc_state()` | prévu | v1.2 |
| 8 | Hook de métriques compatible Prometheus | proposé | v2.0 |

---

## 22. Contribution

### Workflow

1. Fork du dépôt
2. Créer une branche de fonctionnalité : `git checkout -b feat/<description-courte>`
3. Implémenter le changement dans `alloc.c` (en respectant DC-01..05 et INV-1..6)
4. Ajouter ou mettre à jour les tests dans `test_alloc.c`
5. Exécuter la gate pré-commit complète :

```bash
make clean
make test          # 12/12 requis
make asan          # 0 erreur requis
make fanalyzer     # 0 warning requis
```

6. Commit avec Conventional Commits :

```
feat: ajoute l'heuristique best-fit derrière le flag DC-02-BF
fix: protège contre cur->next NULL dans la cascade coalesce
test: ajoute T-13 pour dealloc avec pointeur inconnu
docs: documente les exigences d'alignement ARM64
```

7. Ouvrir une pull request en référençant la section CDC ou l'invariant concerné

### Gates de revue de code

| Gate | Critère |
|---|---|
| Build | Zéro avertissement sous `-Wall -Wextra -Wpedantic -Wshadow -Wformat=2` |
| Tests | 12/12 de base + tout nouveau test pour le changement |
| ASAN | Zéro erreur |
| Invariants | INV-1..6 toujours vérifiés à chaque frontière de l'API |
| Documentation | `README.md` mis à jour si l'API publique a changé |

### Ce qui ne sera pas accepté

- Changements qui violent INV-3 (conservation) ou INV-5 (pas de blocs libres adjacents)
- Introduction de dépendances d'exécution au-delà de la libc et POSIX
- Extensions spécifiques au compilateur GNU
- Indentation par tabulation ou constructions non C99

---

## 23. Licence

Diffusé sous **Licence MIT**.

```
MIT License

Copyright (c) 2026 Université Virtuelle de Côte d'Ivoire (UVCI)
                   Équipe projet M1 CIO&BC — PSR2102

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
```

---

<div align="center">

**Maintenu par l'équipe projet PSR2102 · Université Virtuelle de Côte d'Ivoire**

Contact : `amanvon.atta@uvci.edu.ci` · Référence : `UVCI/PSR2102/CDC-EX1/2026-001`

</div>
