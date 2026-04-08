@page architecture Architecture

@tableofcontents

# 1. Architecture du système

`libpsr-alloc` est une **bibliothèque monolithique en unité de traduction
unique** exposant une API C de 5 fonctions au-dessus de deux auxiliaires
internes. Sa thèse architecturale est que la correction d'un allocateur
s'obtient au mieux par :

1. **La minimisation de la surface** — un en-tête, un fichier d'implémentation,
   deux variables globales.
2. **La séparation des métadonnées et des données utilisateur** — descripteurs
   sur le tas libc, octets utilisateur dans une région mmap dédiée.
3. **La préservation des invariants par construction** — chaque chemin de
   mutation rétablit INV-1..6 avant de redonner la main à l'appelant.

## 1.1 Schéma bloc de haut niveau

```mermaid
flowchart TB
    App[Code de l'application]

    subgraph LIB[libpsr-alloc]
        API[API publique<br/>alloc.h]
        CORE[Implémentation centrale<br/>alloc.c]
        STATE[(État statique<br/>g_page · g_head)]
        NEW[new_block]
        COAL[coalesce]
    end

    LIBC[(Tas malloc libc)]
    KERN[Noyau Linux<br/>mmap · munmap]

    App -->|include| API
    API --> CORE
    CORE --> STATE
    CORE --> NEW
    CORE --> COAL
    NEW -->|nœuds métadonnées| LIBC
    CORE -->|appels système| KERN
```
![architecture diagram 1](architecture_01.png)


## 1.2 Composants

| Composant            | Emplacement               | Responsabilité                                         |
|----------------------|---------------------------|--------------------------------------------------------|
| **API publique**     | `alloc.h`                 | Types, constantes, prototypes                          |
| **Cœur**             | `alloc.c`                 | État global, corps des fonctions publiques             |
| **`new_block()`**    | `alloc.c` (statique)      | Alloue un descripteur Block sur le tas libc (DC-01)    |
| **`coalesce()`**     | `alloc.c` (statique)      | Fusion en cascade des blocs libres adjacents (DC-04)   |
| **`g_page`**         | `alloc.c` (statique)      | Adresse de base de la région mmap                      |
| **`g_head`**         | `alloc.c` (statique)      | Tête de la liste externe de Blocks                     |
| **Page utilisateur** | Noyau (mmap)              | Région de 4 Kio `MAP_ANONYMOUS\|MAP_PRIVATE`           |
| **Tas métadonnées**  | Tas libc (malloc)         | Stockage des nœuds descripteurs `Block`                |

## 1.3 Flux de données

```mermaid
flowchart LR
    subgraph Init[init_alloc]
        I1[mmap 4 Kio] --> I2[new_block racine]
        I2 --> I3[g_head = racine]
    end

    subgraph Alloc[alloc size]
        A1[parcourt g_head] --> A2{libre && taille >= N?}
        A2 -->|oui| A3{reste >= ALIGN?}
        A3 -->|oui| A4[split via new_block]
        A3 -->|non| A5[marque alloué]
        A4 --> A5
        A5 --> A6[retourne cur.start]
        A2 -->|non| A1
    end

    subgraph Dealloc[dealloc ptr]
        D1[parcourt g_head] --> D2{cur.start == ptr?}
        D2 -->|oui| D3{cur.free == 1?}
        D3 -->|non| D4[cur.free = 1]
        D3 -->|oui| D5[stderr double-free]
        D4 --> D6[coalesce en cascade]
        D2 -->|non| D1
    end

    subgraph Cleanup[cleanup]
        C1[libère tous les Block] --> C2[munmap g_page]
        C2 --> C3[g_head = NULL<br/>g_page = NULL]
    end
```
![architecture diagram 2](architecture_02.png)


---

# 2. Vues du modèle C4

Le projet est modélisé selon la [notation C4](https://c4model.com/) à trois
niveaux : Contexte, Conteneur et Composant.

## 2.1 C4 Niveau 1 — Contexte système

```mermaid
flowchart LR
    Dev([Développeur<br/>intégrant libpsr-alloc])
    Auditor([Auditeur sécurité])
    Student([Étudiant informatique])

    subgraph Sys[Système libpsr-alloc]
        LIB[libpsr-alloc]
    end

    Kernel[(Noyau Linux<br/>x86-64)]
    Libc[(GNU libc)]

    Dev -->|appels API C| LIB
    Student -->|lit le code source| LIB
    Auditor -->|audite, exécute sanitizers| LIB
    LIB -->|mmap munmap| Kernel
    LIB -->|malloc free| Libc
```
![architecture diagram 3](architecture_03.png)


**Acteurs**

| Acteur              | Interaction                                                |
|---------------------|------------------------------------------------------------|
| Développeur         | Intègre la bibliothèque via `alloc.h` et lie `alloc.c`     |
| Étudiant            | Lit et étudie le code source comme référence               |
| Auditeur sécurité   | Exécute `make asan`, `make fanalyzer`, revoit les invariants|
| Noyau Linux         | Fournit les appels système `mmap` / `munmap`               |
| GNU libc            | Fournit `malloc` / `free` pour les nœuds Block descripteurs |

## 2.2 C4 Niveau 2 — Conteneurs

```mermaid
flowchart TB
    subgraph App[Processus applicatif]
        Code[Code utilisateur]
        subgraph Lib[libpsr-alloc]
            Hdr[alloc.h<br/>Interface]
            Src[alloc.c<br/>Implémentation]
        end

        subgraph Runtime[Mémoire d'exécution]
            HeapL[(Tas libc<br/>nœuds Block)]
            MmapP[(Page mmap<br/>4096 octets)]
        end
    end

    subgraph OS[Système d'exploitation]
        Syscalls[mmap · munmap]
        LibcMalloc[malloc · free]
    end

    Code -->|#include| Hdr
    Hdr -.-> Src
    Src -->|alloue Block| HeapL
    Src -->|pointeurs dans| MmapP
    Src -->|invoque| Syscalls
    Src -->|invoque| LibcMalloc
    Syscalls --> MmapP
    LibcMalloc --> HeapL
```
![architecture diagram 4](architecture_04.png)


**Conteneurs**

| Conteneur         | Technologie| Rôle                                       |
|-------------------|------------|---------------------------------------------|
| Code utilisateur  | C          | Application cliente appelant l'API          |
| `alloc.h`         | En-tête C  | Contrat d'interface publique                |
| `alloc.c`         | C99        | Implémentation des 7 fonctions              |
| Tas libc          | POSIX      | Stockage des nœuds Block                    |
| Page mmap         | Linux      | Région utilisateur gérée de 4 Kio           |
| mmap / munmap     | Appels système | Interface noyau du cycle de vie de la page|
| malloc / free     | Libc       | Allocation des descripteurs Block           |

## 2.3 C4 Niveau 3 — Composants

```mermaid
flowchart TB
    subgraph Public[API publique — alloc.h]
        I[init_alloc]
        A[alloc]
        D[dealloc]
        C[cleanup]
        P[print_alloc_state]
    end

    subgraph Internal[Auxiliaires internes — alloc.c static]
        NB[new_block]
        CO[coalesce]
    end

    subgraph State[État du module]
        GP[g_page : char*]
        GH[g_head : Block*]
    end

    I --> NB
    I --> GP
    I --> GH
    A --> NB
    A --> GH
    D --> CO
    D --> GH
    C --> GH
    C --> GP
    P --> GH
    P --> GP
    CO --> GH
```
![architecture diagram 5](architecture_05.png)


**Composants**

| Composant            | Type           | Interaction                                 |
|----------------------|----------------|---------------------------------------------|
| `init_alloc`         | Public         | Crée l'état, invoque `new_block`            |
| `alloc`              | Public         | Parcourt `g_head`, invoque `new_block`      |
| `dealloc`            | Public         | Parcourt `g_head`, invoque `coalesce`       |
| `cleanup`            | Public         | Réinitialise l'état, dénmappe la page       |
| `print_alloc_state`  | Public         | Parcours en lecture seule de `g_head`       |
| `new_block`          | Auxiliaire     | Alloue un nœud Block sur le tas libc        |
| `coalesce`           | Auxiliaire     | Fusion en cascade sur la liste de blocs     |
| `g_page`             | État statique  | Adresse de base de la page gérée            |
| `g_head`             | État statique  | Tête de la liste externe de blocs           |

---

# 3. Interactions des modules

## 3.1 Invariants à la frontière du module

Chaque appel de l'API publique préserve **six invariants** entre l'entrée et
la sortie :

| ID    | Invariant                                                    | Garanti par                          |
|-------|--------------------------------------------------------------|--------------------------------------|
| INV-1 | `b.start ∈ [g_page, g_page + PAGE_SIZE[`                     | Bornes dans `new_block` côté appelant|
| INV-2 | `b.size > 0 ∧ b.size mod 8 = 0`                              | Précondition de `alloc`, split aligné|
| INV-3 | `∑ b.size = PAGE_SIZE`                                       | Arithmétique split et coalesce       |
| INV-4 | `b[i].start + b[i].size = b[i+1].start`                      | Construction monotone                |
| INV-5 | Aucun bloc libre adjacent                                    | `coalesce` après chaque `dealloc`    |
| INV-6 | `g_head ≠ NULL ⟺ g_page ≠ NULL`                              | Rollback `init_alloc` + `cleanup`    |

## 3.2 Propriété des ressources

```mermaid
flowchart LR
    subgraph Owner[libpsr-alloc possède]
        gp[pointeur g_page]
        gh[liste g_head]
        mp[région mmap]
        bn[nœuds Block]
    end

    App[Application] -->|reçoit char*| Users[Pointeurs utilisateur<br/>dans la région mmap]
    Users -.->|doivent revenir via| Owner

    classDef owned fill:#e8f5e9,stroke:#2e7d32;
    class gp,gh,mp,bn owned;
```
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

| Aspect                    | Stratégie d'isolation                                 |
|---------------------------|-------------------------------------------------------|
| **Métadonnées vs données**| Séparées par espace d'adressage (tas vs mmap)         |
| **État du module**        | Deux globales `static`, aucune liaison externe        |
| **Propagation d'échec**   | Chaque appel d'API est atomique pour la mutation d'état|
| **Frontière thread**      | Mono-thread (voir @ref advanced.md scalabilité)       |
| **Frontière signal**      | Non async-signal-safe                                 |

---

# 4. Vue de déploiement

```mermaid
flowchart TB
    subgraph Dev[Machine développeur]
        Src[Source : alloc.c alloc.h]
        Build[make test]
        Bin[binaire test_alloc]
    end

    subgraph CI[Pipeline CI/CD]
        Check1[make test]
        Check2[make asan]
        Check3[make fanalyzer]
        Tag[git tag v1.0.0]
        Tar[artefact tar.gz]
    end

    subgraph Release[Distribution de la release]
        Archive[psr2102-exercice1-v1.0.0.tar.gz]
        Hash[empreinte SHA256]
    end

    Src --> Build
    Build --> Bin
    Src --> Check1
    Check1 --> Check2
    Check2 --> Check3
    Check3 --> Tag
    Tag --> Tar
    Tar --> Archive
    Archive --> Hash
```
![architecture diagram 7](architecture_07.png)


Voir @ref operations.md "Exploitation" pour le pipeline de déploiement complet.
