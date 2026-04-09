@page architecture Architecture

@tableofcontents

# 1. Architecture du système

`libpsr-alloc` est une bibliothèque monolithique en unité de traduction
unique, qui expose une API C de 5 fonctions au-dessus de deux auxiliaires
internes. Trois principes guident l'implémentation :

1. minimiser la surface (un en-tête, un fichier d'implémentation, deux variables globales) ;
2. séparer les métadonnées et les données utilisateur (descripteurs sur le tas libc, octets utilisateur dans une région mmap dédiée) ;
3. rétablir les invariants INV-1..6 sur chaque chemin de mutation avant de redonner la main à l'appelant.

## 1.1 Schéma bloc de haut niveau

![architecture diagram 1](architecture_01.png)

## 1.2 Composants

| Composant | Emplacement | Responsabilité |
|----------------------|---------------------------|--------------------------------------------------------|
| **API publique** | `alloc.h` | Types, constantes, prototypes |
| **Cœur** | `alloc.c` | État global, corps des fonctions publiques |
| **`new_block()`** | `alloc.c` (statique) | Alloue un descripteur Block sur le tas libc (DC-01) |
| **`coalesce()`** | `alloc.c` (statique) | Fusion en cascade des blocs libres adjacents (DC-04) |
| **`g_page`** | `alloc.c` (statique) | Adresse de base de la région mmap |
| **`g_head`** | `alloc.c` (statique) | Tête de la liste externe de Blocks |
| **Page utilisateur** | Noyau (mmap) | Région de 4 Kio `MAP_ANONYMOUS\|MAP_PRIVATE` |
| **Tas métadonnées** | Tas libc (malloc) | Stockage des nœuds descripteurs `Block` |

## 1.3 Flux de données

![architecture diagram 2](architecture_02.png)

---

# 2. Vues du modèle C4

Le projet est modélisé selon la [notation C4](https://c4model.com/) à trois
niveaux : Contexte, Conteneur et Composant.

## 2.1 C4 Niveau 1 - Contexte système

![architecture diagram 3](architecture_03.png)

**Acteurs**

| Acteur | Interaction |
|---------------------|------------------------------------------------------------|
| Développeur | Intègre la bibliothèque via `alloc.h` et lie `alloc.c` |
| Étudiant | Lit et étudie le code source comme référence |
| Auditeur sécurité | Exécute `make asan`, `make fanalyzer`, revoit les invariants|
| Noyau Linux | Fournit les appels système `mmap` / `munmap` |
| GNU libc | Fournit `malloc` / `free` pour les nœuds Block descripteurs |

## 2.2 C4 Niveau 2 - Conteneurs

![architecture diagram 4](architecture_04.png)

**Conteneurs**

| Conteneur | Technologie| Rôle |
|-------------------|------------|---------------------------------------------|
| Code utilisateur | C | Application cliente appelant l'API |
| `alloc.h` | En-tête C | Contrat d'interface publique |
| `alloc.c` | C99 | Implémentation des 7 fonctions |
| Tas libc | POSIX | Stockage des nœuds Block |
| Page mmap | Linux | Région utilisateur gérée de 4 Kio |
| mmap / munmap | Appels système | Interface noyau du cycle de vie de la page|
| malloc / free | Libc | Allocation des descripteurs Block |

## 2.3 C4 Niveau 3 - Composants

![architecture diagram 5](architecture_05.png)

**Composants**

| Composant | Type | Interaction |
|----------------------|----------------|---------------------------------------------|
| `init_alloc` | Public | Crée l'état, invoque `new_block` |
| `alloc` | Public | Parcourt `g_head`, invoque `new_block` |
| `dealloc` | Public | Parcourt `g_head`, invoque `coalesce` |
| `cleanup` | Public | Réinitialise l'état, dénmappe la page |
| `print_alloc_state` | Public | Parcours en lecture seule de `g_head` |
| `new_block` | Auxiliaire | Alloue un nœud Block sur le tas libc |
| `coalesce` | Auxiliaire | Fusion en cascade sur la liste de blocs |
| `g_page` | État statique | Adresse de base de la page gérée |
| `g_head` | État statique | Tête de la liste externe de blocs |

---

# 3. Interactions des modules

## 3.1 Invariants à la frontière du module

Chaque appel de l'API publique préserve **six invariants** entre l'entrée et
la sortie :

| ID | Invariant | Garanti par |
|-------|--------------------------------------------------------------|--------------------------------------|
| INV-1 | `b.start ∈ [g_page, g_page + PAGE_SIZE[` | Bornes dans `new_block` côté appelant|
| INV-2 | `b.size > 0 ∧ b.size mod 8 = 0` | Précondition de `alloc`, split aligné|
| INV-3 | `∑ b.size = PAGE_SIZE` | Arithmétique split et coalesce |
| INV-4 | `b[i].start + b[i].size = b[i+1].start` | Construction monotone |
| INV-5 | Aucun bloc libre adjacent | `coalesce` après chaque `dealloc` |
| INV-6 | `g_head ≠ NULL ⟺ g_page ≠ NULL` | Rollback `init_alloc` + `cleanup` |

## 3.2 Propriété des ressources

![architecture diagram 6](architecture_06.png)

**Règles de propriété**

1. La bibliothèque **possède** la région mmap et tous les descripteurs Block.
2. L'application **reçoit** des pointeurs `char*` dans la région mmap mais
 **n'en possède pas** la propriété ; celle-ci est récupérée via `dealloc()`
 ou `cleanup()`.
3. Un pointeur retourné par `alloc()` est valide jusqu'au premier des
 événements suivants :
 - un appel explicite à `dealloc(ptr)`,
 - l'invocation de `cleanup()`, ou
 - le bloc gérant est scindé et la signification du pointeur change (cela
 n'arrive jamais : le pointeur retourné se réfère toujours au début de
 son allocation d'origine).

## 3.3 Frontière d'isolation

| Aspect | Stratégie d'isolation |
|---------------------------|-------------------------------------------------------|
| **Métadonnées vs données**| Séparées par espace d'adressage (tas vs mmap) |
| **État du module** | Deux globales `static`, aucune liaison externe |
| **Propagation d'échec** | Chaque appel d'API est atomique pour la mutation d'état|
| **Frontière thread** | Mono-thread (voir @ref advanced.md scalabilité) |
| **Frontière signal** | Non async-signal-safe |

---

# 4. Vue de déploiement

![architecture diagram 7](architecture_07.png)

Voir @ref operations.md "Exploitation" pour le pipeline de déploiement complet.
