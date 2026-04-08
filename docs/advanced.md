@page advanced Conception avancée

@tableofcontents

# 1. Décisions de conception

Cette page documente les cinq décisions structurantes (DC-01..05) qui
encadrent l'implémentation, ainsi que le raisonnement qui les a rendues
préférables aux alternatives.

## 1.1 DC-01 — Métadonnées hors-bande

**Décision.** Les descripteurs Block sont alloués sur le tas libc, hors de
la page mmap gérée, et chaînés via une liste simplement chaînée dont la
racine est `g_head`.

**Alternatives considérées**

| Option                          | Surcharge | Complexité | Rejetée car                                             |
|---------------------------------|-----------|------------|---------------------------------------------------------|
| En-tête in-band par bloc        | 16–24 o   | Faible     | Viole BNF-01 (zéro métadonnée in-page)                  |
| Boundary tags (Knuth)           | 16 o      | Moyenne    | Consomme toujours des octets dans la page               |
| Bitmap dans une page d'en-tête  | ~32 o     | Moyenne    | Nécessite un second mmap ; disproportionné pour 4 Kio   |
| **Liste chaînée externe**       | **0 o**   | **Faible** | **Retenue — satisfait toutes les contraintes**          |

**Conséquence.** 100 % des 4 Kio de la page est disponible pour
l'utilisateur. La forensique mémoire sur la région utilisateur voit
exactement les données que l'utilisateur y a écrites.

## 1.2 DC-02 — Heuristique First-Fit

**Décision.** Parcours linéaire de la liste de blocs, arrêt au premier bloc
tel que `free == 1 && size >= requested`.

**Alternatives**

| Heuristique   | Temps | Fragmentation        | Rejetée car                                         |
|---------------|-------|----------------------|-----------------------------------------------------|
| Best-fit      | O(n)  | Légèrement moindre   | Gain marginal pour `n ≤ 512` ; code plus complexe   |
| Worst-fit     | O(n)  | Plus élevée          | Mauvaise réputation pratique                        |
| Next-fit      | O(n)  | Moyenne              | Économise un pointeur mais réduit la localité       |
| **First-fit** | **O(n)** | **Neutralisée par DC-04** | **Retenue — baseline correcte la plus simple** |

**Conséquence.** Grâce au coalescing immédiat (DC-04), la fragmentation ne
peut pas s'accumuler et l'avantage de best-fit en matière de fragmentation
disparaît en pratique.

## 1.3 DC-03 — Alignement 8 octets

**Décision.** Toutes les allocations et tous les décalages internes sont
des multiples de `ALIGN = 8`. L'API rejette tout `size` non multiple de 8.

**Justification.** L'ABI System V x86-64 exige un alignement 8 octets pour
les scalaires. Imposer la contrainte à la frontière de l'API prévient les
accès non alignés dans le code utilisateur.

**Compromis.** Les appelants doivent arrondir leur taille de requête. Pour
une demande de 3 octets, ils doivent appeler `alloc(8)`. Documenté dans
@ref mainpage.md §6.

## 1.4 DC-04 — Coalescing immédiat

**Décision.** `dealloc()` invoque `coalesce()` de manière synchrone avant
de retourner.

**Alternatives**

| Stratégie                      | Latence | Fragmentation  | Rejetée car                                        |
|--------------------------------|---------|----------------|----------------------------------------------------|
| Différée (prochain alloc)      | Faible  | Temporaire     | Rompt INV-5 entre les appels de l'API              |
| Compaction périodique          | Faible  | Bornée         | Nécessite un ordonnanceur ; hors périmètre         |
| Jamais de coalescing           | Nulle   | Non bornée     | Inacceptable sur allocateur page unique            |
| **Cascade immédiate**          | **O(n)**| **Nulle stable** | **Retenue — préserve INV-5 à chaque frontière**  |

**Conséquence.** Entre toute paire d'appels de l'API publique, la page ne
contient aucun couple de blocs libres adjacents. Ce qui fait d'INV-5 une
post-condition vérifiable.

## 1.5 DC-05 — Seuil de split = ALIGN

**Décision.** `alloc()` scinde un bloc libre dès que `résidu ≥ ALIGN`.

**Justification.** Un résidu de 1 à 7 octets ne peut pas être utilisé (non
aligné, trop petit). Créer un descripteur pour ce résidu gaspillerait de la
mémoire de métadonnées et violerait INV-2.

**Compromis.** Un résidu exactement égal à 8 octets déclenche tout de même
un split, produisant un nœud Block rarement utilisé. C'est acceptable car
le coalescing le réabsorbe immédiatement après la libération du voisin.

---

# 2. Compromis (trade-offs)

## 2.1 Simplicité vs. performance

| Choix retenu    | Écarté                        | Car                                             |
|-----------------|-------------------------------|-------------------------------------------------|
| Recherche linéaire | Listes libres segrégées    | n ≤ 512 rend O(n) trivialement suffisant        |
| Liste unique    | Index en arbre équilibré      | Clarté du code > gains asymptotiques            |
| `malloc` libc   | Slab custom pour Block        | Réduit la surface d'implémentation              |
| API synchrone   | Coalescing asynchrone/batch   | Moins de modes d'échec, raisonnement simplifié  |

## 2.2 Correction vs. débit

L'allocateur privilégie la correction sur tous les axes :

| Axe                      | Coût de correction                                  |
|--------------------------|-----------------------------------------------------|
| Coalesce immédiat        | Parcours O(n) supplémentaire à chaque dealloc       |
| Split sur tout résidu    | Petits résidus potentiels                           |
| Pas de cache             | Chaque `alloc` re-parcourt depuis la tête           |
| Ni bins ni tcache        | Parcours linéaire uniforme quelle que soit la taille|

C'est un choix délibéré : **nous optimisons pour l'auditabilité, pas pour
les gains en µs**.

## 2.3 Flexibilité vs. déterminisme

| Nous acceptons                      | Pour obtenir                                |
|-------------------------------------|---------------------------------------------|
| Unique page de taille fixe          | Modes d'échec bornés                        |
| Aucune politique de croissance      | Couverture de tests exhaustive possible     |
| Aucune optimisation par classe      | Un seul chemin de code, un modèle mental    |
| Mono-thread uniquement              | Pas de complexité lock-free, pas d'ABA      |

---

# 3. Stratégie de scalabilité

## 3.1 Limites actuelles

| Métrique                 | Limite actuelle       | Goulot                                        |
|--------------------------|-----------------------|-----------------------------------------------|
| Allocations maximales    | 512 × blocs de 8 o    | `PAGE_SIZE / ALIGN`                           |
| Taille de bloc maximale  | 4096 octets           | `PAGE_SIZE`                                   |
| Temps par op (n = 512)   | < 1 µs @ 2 GHz        | Parcours linéaire                             |
| Surcharge métadonnées    | 32 o × n (≤ 16 Kio)   | `sizeof(Block) * n`                           |
| Appelants concurrents    | 1                     | Aucune synchronisation                        |

## 3.2 Chemins d'évolution

```mermaid
flowchart LR
    V1[v1.0<br/>1 page · 1 thread] --> V11[v1.1<br/>Multi-pages]
    V11 --> V12[v1.2<br/>Thread-safe]
    V12 --> V13[v1.3<br/>Flag best-fit]
    V13 --> V14[v1.4<br/>Portage ARM64]
    V14 --> V20[v2.0<br/>Export métriques]
```
![advanced diagram 1](advanced_01.png)


### 3.2.1 Extension multi-pages (v1.1)

Remplacer `g_page` par `g_pages[]`, un tableau dynamique de pages mmap.
Chaque page maintient sa propre liste de blocs. Une allocation supérieure à
une page déclenche un mmap multi-pages. Impact sur les invariants : INV-3
devient per-page.

### 3.2.2 Thread-safety (v1.2)

Ajouter un `pthread_mutex_t g_mutex` protégeant les mutations de `g_head`.
Utiliser `PTHREAD_MUTEX_NORMAL` pour minimiser la surcharge. Option pour des
verrous par page afin de réduire la contention.

### 3.2.3 Flag best-fit (v1.3)

Introduire un `-DUSE_BEST_FIT` à la compilation qui swap l'heuristique tout
en préservant les invariants. Permet une comparaison empirique sur des
charges à forte fragmentation.

### 3.2.4 ARM64 (v1.4)

Le portage nécessite uniquement de revoir `ALIGN` (toujours 8 sur AArch64
LP64) et de tester la disponibilité de `MAP_ANONYMOUS`. Aucun changement
architectural attendu.

---

# 4. Gestion des échecs

Chaque chemin d'erreur est **énumérable**, **déterministe** et
**testable**. La bibliothèque n'abort jamais, ne récursive jamais dans la
gestion d'erreur et ne fuit jamais de ressources en cas d'échec.

## 4.1 Taxonomie des échecs

| ID     | Défaillance                            | Détection               | Récupération                                  |
|--------|----------------------------------------|-------------------------|-----------------------------------------------|
| F-01   | `mmap` retourne `MAP_FAILED`           | Test valeur de retour   | Retourne `-1`, `errno` propagé de `mmap`      |
| F-02   | `malloc` échoue dans `init_alloc`      | Retour NULL             | Rollback `munmap`, `g_page = NULL`, ret `-1`  |
| F-03   | `malloc` échoue dans `alloc` (split)   | Retour NULL             | Retourne `NULL`, bloc source intact           |
| F-04   | `size <= 0`                            | Précondition            | Retourne `NULL`                                |
| F-05   | `size % ALIGN != 0`                    | Précondition            | Retourne `NULL`                                |
| F-06   | Espace contigu insuffisant             | Parcours épuisé         | Retourne `NULL`                                |
| F-07   | Gestionnaire non initialisé            | Test `g_page == NULL`   | Retourne `NULL`                                |
| F-08   | `dealloc(NULL)`                        | Test NULL               | No-op silencieux (conforme POSIX)              |
| F-09   | Double-libération                      | `cur->free == 1`        | Diagnostic `stderr`, pas de mutation d'état    |
| F-10   | Pointeur inconnu dans `dealloc`        | Parcours épuisé         | Diagnostic `stderr`, pas de mutation d'état    |
| F-11   | `munmap` échoue dans `cleanup`         | Test valeur de retour   | Retourne `-1` avec `errno`                     |

## 4.2 Exemple de rollback — init_alloc

```c
int init_alloc(void) {
    if (g_page != NULL) return 0;                       /* F-idempotent */

    void *p = mmap(NULL, PAGE_SIZE, PROT_READ|PROT_WRITE,
                   MAP_PRIVATE|MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) return -1;                     /* F-01 */
    g_page = (char *)p;

    g_head = new_block(g_page, PAGE_SIZE, 1);
    if (g_head == NULL) {                               /* F-02 */
        munmap(g_page, PAGE_SIZE);                      /* rollback */
        g_page = NULL;
        return -1;
    }
    return 0;
}
```

## 4.3 Diagramme de flux d'échec

```mermaid
flowchart TD
    Start[init_alloc appelé] --> Chk1{g_page NULL?}
    Chk1 -->|non| Ret0[retour 0]
    Chk1 -->|oui| Call[mmap]
    Call --> Chk2{mmap OK?}
    Chk2 -->|non F-01| RetErr1[retour -1<br/>errno du noyau]
    Chk2 -->|oui| Assign[g_page = p]
    Assign --> NewBlk[new_block]
    NewBlk --> Chk3{malloc OK?}
    Chk3 -->|non F-02| Roll[munmap rollback<br/>g_page = NULL]
    Roll --> RetErr2[retour -1]
    Chk3 -->|oui| Ret1[retour 0]

    classDef err fill:#ffebee,stroke:#c62828;
    class RetErr1,RetErr2,Roll err;
```
![advanced diagram 2](advanced_02.png)


## 4.4 Surface de diagnostic

Tous les diagnostics d'exécution utilisent `stderr` et le préfixe `[dealloc]`
pour faciliter le grep :

```
[dealloc] ERREUR : double-free détecté sur 0x7f3a2b1c0000
[dealloc] ERREUR : pointeur inconnu 0x7f3a2b1c0100
```

Aucun canal de diagnostic n'est utilisé sur le chemin de succès. Aucun
`printf` n'est appelé par les fonctions publiques autres que
`print_alloc_state()`.

## 4.5 Invariants sous échec

Lorsqu'un échec survient, les garanties suivantes restent valides :

| Garantie                | Description                                                     |
|-------------------------|-----------------------------------------------------------------|
| **Pas de fuite**        | Toute ressource allouée pendant un appel en échec est libérée avant le retour |
| **Pas d'état partiel**  | La liste de blocs n'est jamais observable dans une forme intermédiaire |
| **Pas d'UB**            | Aucune déréférence de mémoire non initialisée ou libérée        |
| **Fidélité d'errno**    | `errno` est préservé depuis l'appel système ayant échoué        |
| **Répétabilité**        | Appeler la même API à nouveau après un échec est sûr            |
