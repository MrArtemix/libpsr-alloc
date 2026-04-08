@page diagrams Diagrammes techniques

@tableofcontents

# 1. Diagrammes de séquence

## 1.1 Chemin nominal — alloc + dealloc

Scénario : initialisation, allocation de deux blocs, libération d'un,
nettoyage.

```mermaid
sequenceDiagram
    participant App as Application
    participant API as API publique
    participant Core as alloc.c
    participant Libc as malloc libc
    participant Kern as Noyau mmap

    App->>+API: init_alloc()
    API->>+Core: init_alloc
    Core->>+Kern: mmap(4096, ANON|PRIVATE)
    Kern-->>-Core: g_page = 0x7f...000
    Core->>+Libc: malloc(sizeof(Block))
    Libc-->>-Core: Block{start,4096,free=1,next=NULL}
    Core-->>-API: 0
    API-->>-App: 0

    App->>+API: alloc(64)
    API->>+Core: alloc(64)
    Note over Core: parcourt g_head, first-fit trouvé
    Core->>+Libc: malloc(sizeof(Block)) [split]
    Libc-->>-Core: Block split{+64,4032,free=1}
    Note over Core: cur.free = 0, retourne cur.start
    Core-->>-API: 0x7f...000
    API-->>-App: 0x7f...000

    App->>+API: alloc(128)
    API->>+Core: alloc(128)
    Core->>+Libc: malloc(sizeof(Block)) [split]
    Libc-->>-Core: Block split{+192,3904,free=1}
    Core-->>-API: 0x7f...040
    API-->>-App: 0x7f...040

    App->>+API: dealloc(0x7f...040)
    API->>+Core: dealloc
    Note over Core: marque free=1
    Core->>Core: coalesce()
    Note over Core: fusion avec bloc adjacent 3904
    Core->>+Libc: free(Block absorbé)
    Libc-->>-Core: ok
    Core-->>-API: void
    API-->>-App: void

    App->>+API: cleanup()
    API->>+Core: cleanup
    Core->>+Libc: free tous les nœuds Block
    Libc-->>-Core: ok
    Core->>+Kern: munmap(g_page, 4096)
    Kern-->>-Core: 0
    Core-->>-API: 0
    API-->>-App: 0
```
![diagrams diagram 1](diagrams_01.png)


## 1.2 Chemin d'erreur — détection de double-libération

```mermaid
sequenceDiagram
    participant App as Application
    participant API as API publique
    participant Core as alloc.c
    participant Err as stderr

    App->>+API: init_alloc()
    API-->>-App: 0

    App->>+API: alloc(64)
    API-->>-App: p = 0x7f...000

    App->>+API: dealloc(p)
    API->>Core: cur.start == p, cur.free == 0
    Note over Core: cur.free = 1, coalesce
    API-->>-App: void

    App->>+API: dealloc(p)
    API->>Core: cur.start == p, cur.free == 1
    Core->>Err: [dealloc] ERREUR : double-free sur 0x7f...000
    Note over Core: pas de mutation d'état
    API-->>-App: void

    App->>+API: cleanup()
    API-->>-App: 0
```
![diagrams diagram 2](diagrams_02.png)


## 1.3 Chemin d'échec — mmap ENOMEM

```mermaid
sequenceDiagram
    participant App as Application
    participant API as API publique
    participant Core as alloc.c
    participant Kern as Noyau

    App->>+API: init_alloc()
    API->>+Core: init_alloc
    Core->>+Kern: mmap(4096, ...)
    Kern-->>-Core: MAP_FAILED (errno=ENOMEM)
    Note over Core: errno préservé
    Core-->>-API: -1
    API-->>-App: -1

    App->>App: perror("init_alloc")
```
![diagrams diagram 3](diagrams_03.png)


## 1.4 Cascade de coalescing (T-08)

Scénario : allouer quatre blocs adjacents, tout libérer, observer la cascade
de coalescing produisant une page libre unique.

```mermaid
sequenceDiagram
    participant App as Harnais de test
    participant Core as alloc.c
    participant Head as liste g_head

    App->>Core: alloc(8)  -> a
    Core-->>Head: [A:8 | L:4088]
    App->>Core: alloc(16) -> b
    Core-->>Head: [A:8 | A:16 | L:4072]
    App->>Core: alloc(32) -> c
    Core-->>Head: [A:8 | A:16 | A:32 | L:4040]
    App->>Core: alloc(64) -> d
    Core-->>Head: [A:8 | A:16 | A:32 | A:64 | L:3976]

    App->>Core: dealloc(a)
    Core-->>Head: [L:8 | A:16 | A:32 | A:64 | L:3976]
    App->>Core: dealloc(b)
    Note over Core: coalesce L:8 + L:16 -> L:24
    Core-->>Head: [L:24 | A:32 | A:64 | L:3976]
    App->>Core: dealloc(c)
    Note over Core: coalesce L:24 + L:32 -> L:56
    Core-->>Head: [L:56 | A:64 | L:3976]
    App->>Core: dealloc(d)
    Note over Core: cascade : L:56+L:64+L:3976 -> L:4096
    Core-->>Head: [L:4096]

    App->>Core: alloc(4096)
    Core-->>App: non-NULL (page entière réutilisée)
```
![diagrams diagram 4](diagrams_04.png)


---

# 2. Diagramme de classes / structures de données

```mermaid
classDiagram
    class Block {
        +char* start
        +size_t size
        +int free
        +Block* next
    }

    class GestionnaireMemoire {
        -static char* g_page
        -static Block* g_head
        +PAGE_SIZE = 4096
        +ALIGN = 8
        +init_alloc() int
        +alloc(size int) char*
        +dealloc(ptr char*) void
        +cleanup() int
        +print_alloc_state() void
        -new_block(start char*, size size_t, is_free int) Block*
        -coalesce() void
    }

    class DecisionsConception {
        <<documentation>>
        DC-01 métadonnées hors-bande
        DC-02 first-fit
        DC-03 alignement 8 octets
        DC-04 coalescing immédiat
        DC-05 seuil de split >= ALIGN
    }

    class Invariants {
        <<documentation>>
        INV-1 start dans plage
        INV-2 taille alignée
        INV-3 somme = PAGE_SIZE
        INV-4 contigu
        INV-5 pas de libre adjacent
        INV-6 globales cohérentes
    }

    GestionnaireMemoire "1" o-- "0..*" Block : possède
    DecisionsConception ..> GestionnaireMemoire : guide
    Invariants ..> GestionnaireMemoire : contraint
```
![diagrams diagram 5](diagrams_05.png)


## 2.1 Sémantique des champs de Block

| Champ   | Type            | Sémantique                                   |
|---------|-----------------|----------------------------------------------|
| `start` | `char *`        | Premier octet de la région dans la page     |
| `size`  | `size_t`        | Longueur de la région en octets (multiple de `ALIGN`) |
| `free`  | `int`           | `1` = LIBRE, `0` = ALLOUÉ                    |
| `next`  | `struct block*` | Descripteur suivant dans la liste, `NULL` en queue |

## 2.2 État du module

```mermaid
stateDiagram-v2
    [*] --> NonInitialise : démarrage programme
    NonInitialise --> Initialise : init_alloc() = 0
    NonInitialise --> NonInitialise : init_alloc() = -1 (rollback)
    Initialise --> Initialise : alloc / dealloc / print_alloc_state
    Initialise --> NonInitialise : cleanup() = 0
    Initialise --> Erreur : cleanup() = -1 (munmap échoue)
    Erreur --> [*]
    NonInitialise --> [*]
```
![diagrams diagram 6](diagrams_06.png)


---

# 3. Diagramme de flux de données

## 3.1 Flux de données inter-composants

```mermaid
flowchart LR
    Caller[Appelant]

    subgraph Req[Données de requête]
        R1[size : int]
        R2[ptr : char*]
    end

    subgraph API[Entrée API publique]
        F1[alloc]
        F2[dealloc]
    end

    subgraph Core[Moteur central]
        T[Parcours liste Block]
        S[Décision de split]
        M[Marque libre/alloué]
        C[Cascade coalesce]
    end

    subgraph State[État du module]
        GH[g_head]
        GP[g_page]
    end

    subgraph Heap[Tas métadonnées]
        BN[nœuds Block]
    end

    subgraph Page[Page mmap]
        Region[4096 octets]
    end

    Caller -->|size| R1
    Caller -->|ptr| R2
    R1 --> F1
    R2 --> F2
    F1 --> T
    F2 --> T
    T --> GH
    T --> S
    S --> M
    M --> BN
    M --> C
    C --> BN
    F1 -->|char*| Caller
    Region -.->|adresses| Caller
    GH --> BN
    GP --> Region
```
![diagrams diagram 7](diagrams_07.png)


## 3.2 Disposition mémoire (vue octet)

```
Page mmap (g_page) — 4096 octets
┌─────────┬─────────────────┬──────────────────────────────────────────────┐
│  64 o   │     128 o       │                  3904 o                      │
│  ALLOUÉ │     ALLOUÉ      │                   LIBRE                      │
├─────────┴─────────────────┴──────────────────────────────────────────────┤
│                                                                          │
└──────────────────────────────────────────────────────────────────────────┘
     ^                ^                   ^
     |                |                   |
  Block[0]        Block[1]            Block[2]
 (tas, 32 o)    (tas, 32 o)         (tas, 32 o)
     |                |                   |
     +----next--------+----next-----------+----next---> NULL

g_head --> Block[0]
g_page --> début de page
```

---

# 4. Machine à états — cycle de vie de la page

```mermaid
stateDiagram-v2
    [*] --> E0 : init_alloc()
    note right of E0 : 1 bloc libre de 4096 o
    E0 --> E1 : alloc(64)
    note right of E1 : [A:64 | L:4032]
    E1 --> E2 : alloc(128)
    note right of E2 : [A:64 | A:128 | L:3904]
    E2 --> E3 : dealloc(milieu)
    note right of E3 : INV-5 temporairement violé<br/>[A:64 | L:128 | L:3904]
    E3 --> E4 : coalesce()
    note right of E4 : INV-5 restauré<br/>[A:64 | L:4032]
    E4 --> E5 : dealloc(premier) + coalesce()
    note right of E5 : [L:4096]
    E5 --> E1 : alloc(X)
    E5 --> [*] : cleanup()
```
![diagrams diagram 8](diagrams_08.png)


---

# 5. Graphe d'appels

```mermaid
flowchart TD
    init[init_alloc] --> nb1[new_block]
    alloc[alloc] --> nb2[new_block]
    dealloc[dealloc] --> coal[coalesce]
    cleanup[cleanup] --> free[free libc]
    cleanup --> munmap[munmap noyau]
    init --> mmap[mmap noyau]
    init --> munmap_rb[munmap noyau rollback]
    coal --> free
    nb1 --> malloc[malloc libc]
    nb2 --> malloc
    print[print_alloc_state] --> gh[parcours g_head]
```
![diagrams diagram 9](diagrams_09.png)

