@page visuals Ressources visuelles

@tableofcontents

# 1. Sorties console

## 1.1 Suite de tests — tout vert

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

## 1.2 `print_alloc_state()` — scénario à trois blocs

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

## 1.3 Diagnostic de double-libération

```
[dealloc] ERREUR : double-free détecté sur 0x7f3a2b1c0000
```

## 1.4 Trace des appels système (`strace`)

```
$ strace -e mmap,munmap ./test_alloc 2>&1 | grep -E 'mmap|munmap' | tail -5
mmap(NULL, 4096, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0) = 0x7f3a2b1c0000
munmap(0x7f3a2b1c0000, 4096)            = 0
mmap(NULL, 4096, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0) = 0x7f3a2b1c0000
munmap(0x7f3a2b1c0000, 4096)            = 0
+++ exited with 0 +++
```

Un `mmap` et un `munmap` par cycle init/cleanup. Aucun appel système
pendant `alloc` / `dealloc`.

## 1.5 AddressSanitizer — sortie propre

```
$ make asan
...
  Résultat : 12 réussis ·  0 échoués · 12 total
============================================================
$ echo $?
0
```

Aucune ligne `==ERROR==`, code de sortie `0`.

---

# 2. Vues de tableau de bord simulées

## 2.1 État du pipeline CI

```
╔══════════════════════════════════════════════════════════════════════════╗
║                        libpsr-alloc — Pipeline CI                        ║
║                        Build #124 · branche main                         ║
╠══════════════════════════════════════════════════════════════════════════╣
║                                                                          ║
║   [✓] Checkout                                           0.8 s           ║
║   [✓] Installation chaîne d'outils                       4.2 s           ║
║   [✓] Build développement                                1.1 s           ║
║   [✓] Exécution suite de tests         (12/12 réussis)   0.3 s           ║
║   [✓] AddressSanitizer                 (0 erreur)        0.9 s           ║
║   [✓] UBSan                            (0 erreur)        0.0 s           ║
║   [✓] Analyse statique -fanalyzer      (0 warning)       2.4 s           ║
║   [✓] Génération doc Doxygen                             6.7 s           ║
║   [✓] Upload artefact                                    1.5 s           ║
║                                                                          ║
║   Total : 17.9 s                                         STATUT : OK     ║
╚══════════════════════════════════════════════════════════════════════════╝
```

## 2.2 Tableau de bord métriques (style Prometheus simulé)

```
┌──────────────────────── métriques libpsr-alloc ──────────────────────────┐
│                                                                          │
│  Activité allocateur (dernière minute)                                   │
│  ─────────────────────────────────────                                   │
│  psr_alloc_appels_total           .........................:  1 527     │
│  psr_alloc_echecs_total           .........................:      3     │
│  psr_dealloc_appels_total         .........................:  1 524     │
│  psr_coalesce_fusions_total       .........................:    612     │
│  psr_double_free_total            .........................:      0     │
│  psr_pointeur_inconnu_total       .........................:      0     │
│                                                                          │
│  État courant                                                            │
│  ────────────                                                            │
│  psr_octets_alloues (jauge)       .........................:    192 o   │
│  psr_octets_libres  (jauge)       .........................:  3 904 o   │
│  psr_blocs_libres   (jauge)       .........................:      1     │
│  psr_blocs_alloues  (jauge)       .........................:      2     │
│                                                                          │
│  Santé                                                                   │
│  ─────                                                                   │
│  Violations INV-5 (dernière minute) .......................:      0     │
│  Dernière erreur                    .......................:  aucune    │
│                                                                          │
└──────────────────────────────────────────────────────────────────────────┘
```

## 2.3 Carte de chaleur de couverture (simulée)

```
Fichier          | Lignes couvertes | Branches | Fonctions | Statut
-----------------|------------------|----------|-----------|--------
alloc.h          |       100 %      |    —     |    —      |  ✓
alloc.c          |        98 %      |   96 %   |   7 / 7   |  ✓
test_alloc.c     |       100 %      |  100 %   |  13 / 13  |  ✓
-----------------|------------------|----------|-----------|--------
TOTAL            |        99 %      |   98 %   |  20 / 20  |  ✓
```

## 2.4 Visualisation de la disposition mémoire

```
          Page mmap — 4096 octets au total
          ════════════════════════════════

    0      64     192                      4096
    │      │      │                         │
    ├──────┼──────┼─────────────────────────┤
    │ A:64 │A:128 │    LIBRE : 3904 octets  │
    ├──────┼──────┼─────────────────────────┤
    │      │      │                         │
    │  ▓   │  ▓   │  ░░░░░░░░░░░░░░░░░░░░░  │
    │      │      │                         │
    └──────┴──────┴─────────────────────────┘

    Block[0]  Block[1]            Block[2]

    Légende :
      ▓  alloué
      ░  libre
```

## 2.5 Visualisation de la fragmentation

### Avant coalescing (INV-5 violé)

```
    0      64    128    256          4096
    ├──────┼──────┼──────┼─────────────┤
    │ A:64 │ L:64 │ L:128│  L:3840     │
    ├──────┼──────┼──────┼─────────────┤
    │  ▓   │  ░   │  ░   │     ░       │
    └──────┴──────┴──────┴─────────────┘
                 ▲      ▲
                 └──────┘
            deux blocs libres adjacents
            INV-5 VIOLÉ temporairement
```

### Après coalescing immédiat (INV-5 restauré)

```
    0      64                         4096
    ├──────┼─────────────────────────────┤
    │ A:64 │        L:4032               │
    ├──────┼─────────────────────────────┤
    │  ▓   │          ░                  │
    └──────┴─────────────────────────────┘

                INV-5 OK
```

---

# 3. Palette de couleurs (identité UVCI)

Le projet suit l'identité visuelle UVCI pour toute documentation rendue.

| Nom                | Hex       | Usage                                       |
|--------------------|-----------|---------------------------------------------|
| UVCI Vert primaire | `#1B5E20` | Blocs libres, indicateurs positifs          |
| UVCI Vert secondaire | `#2E7D32` | Titres de sections, succès, tests OK      |
| UVCI Vert clair    | `#E8F5E9` | Fonds zones libres, lignes alternées        |
| UVCI Teal          | `#00695C` | Informations système, invariants, notes     |
| UVCI Navy          | `#0D2137` | En-têtes tableaux, titres principaux         |
| UVCI Or            | `#F9A825` | Avertissements, priorité élevée, accents     |
| UVCI Rouge         | `#B71C1C` | Erreurs, double-free, chemins d'échec        |

## 3.1 Accessibilité

Toutes les paires de couleurs respectent les ratios de contraste **WCAG AA**
sur fond blanc ; les variantes primaire, secondaire et navy atteignent
**AAA**. La couleur n'est jamais utilisée comme seul indicateur d'état —
des étiquettes textuelles (`LIBRE`, `ALLOUÉ`, `OK`, `VIOLÉ`) accompagnent
chaque marqueur coloré.

---

# 4. Captures de référence (descriptives)

`libpsr-alloc` n'ayant aucune interface graphique, les références visuelles
sont textuelles. Pour l'intégration à des tableaux de bord graphiques, la
correspondance suggérée est :

| Élément visuel             | Source de données                             |
|----------------------------|------------------------------------------------|
| Barre de carte mémoire     | Parcours liste `Block`, taille proportionnelle |
| Tableau de blocs           | Sortie de `print_alloc_state()`                |
| Jauge de fragmentation     | Ratio `blocs_libres / total_blocs`             |
| Voyant d'état INV-5        | Vérification en direct pendant le parcours    |
| Chronologie d'allocation   | Compteurs instrumentés `alloc`/`dealloc`      |
| Compteur d'appels système  | Sortie de `strace -c`                          |
```
