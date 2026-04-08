@page diagrams Diagrammes techniques

@tableofcontents

# 1. Diagrammes de séquence

## 1.1 Chemin nominal - alloc + dealloc

Scénario : initialisation, allocation de deux blocs, libération d'un,
nettoyage.

![diagrams diagram 1](diagrams_01.png)

## 1.2 Chemin d'erreur - détection de double-libération

![diagrams diagram 2](diagrams_02.png)

## 1.3 Chemin d'échec - mmap ENOMEM

![diagrams diagram 3](diagrams_03.png)

## 1.4 Cascade de coalescing (T-08)

Scénario : allouer quatre blocs adjacents, tout libérer, observer la cascade
de coalescing produisant une page libre unique.

![diagrams diagram 4](diagrams_04.png)

---

# 2. Diagramme de classes / structures de données

![diagrams diagram 5](diagrams_05.png)

## 2.1 Sémantique des champs de Block

| Champ | Type | Sémantique |
|---------|-----------------|----------------------------------------------|
| `start` | `char *` | Premier octet de la région dans la page |
| `size` | `size_t` | Longueur de la région en octets (multiple de `ALIGN`) |
| `free` | `int` | `1` = LIBRE, `0` = ALLOUÉ |
| `next` | `struct block*` | Descripteur suivant dans la liste, `NULL` en queue |

## 2.2 État du module

![diagrams diagram 6](diagrams_06.png)

---

# 3. Diagramme de flux de données

## 3.1 Flux de données inter-composants

![diagrams diagram 7](diagrams_07.png)

## 3.2 Disposition mémoire (vue octet)

```
Page mmap (g_page) - 4096 octets
┌─────────┬─────────────────┬──────────────────────────────────────────────┐
│ 64 o │ 128 o │ 3904 o │
│ ALLOUÉ │ ALLOUÉ │ LIBRE │
├─────────┴─────────────────┴──────────────────────────────────────────────┤
│ │
└──────────────────────────────────────────────────────────────────────────┘
 ^ ^ ^
 | | |
 Block[0] Block[1] Block[2]
 (tas, 32 o) (tas, 32 o) (tas, 32 o)
 | | |
 +----next--------+----next-----------+----next---> NULL

g_head --> Block[0]
g_page --> début de page
```

---

# 4. Machine à états - cycle de vie de la page

![diagrams diagram 8](diagrams_08.png)

---

# 5. Graphe d'appels

![diagrams diagram 9](diagrams_09.png)

