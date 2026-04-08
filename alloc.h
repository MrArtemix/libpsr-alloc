/**
 * @file    alloc.h
 * @brief   Interface publique de libpsr-alloc — un allocateur mémoire
 *          personnalisé déterministe pour Linux x86-64.
 *
 * @author  Équipe projet PSR2102 — Université Virtuelle de Côte d'Ivoire
 * @version 1.0.0
 * @date    2026-04
 *
 * @copyright
 * Copyright (c) 2026 UVCI — M1 CIO&BC. Diffusé sous licence MIT.
 *
 * @details
 * `libpsr-alloc` remplace `malloc()` / `free()` de la libc par un allocateur
 * rigoureusement spécifié reposant directement sur l'appel système `mmap()`
 * du noyau Linux. L'allocateur gère une unique page de 4 Kio, utilise une
 * heuristique First-Fit avec coalescing immédiat, et stocke toutes les
 * métadonnées **hors** de la page gérée (hors-bande, DC-01).
 *
 * ### Décisions de conception
 * - **DC-01** métadonnées en liste chaînée externe (0 octet de surcharge in-page)
 * - **DC-02** heuristique d'allocation First-Fit
 * - **DC-03** alignement 8 octets (ABI System V x86-64)
 * - **DC-04** coalescing immédiat en cascade à chaque `dealloc()`
 * - **DC-05** seuil de split égal à `ALIGN` (8 octets)
 *
 * ### Invariants (INV-1..6)
 * Maintenus entre chaque paire d'appels de l'API publique :
 *  1. `b.start ∈ [g_page, g_page + PAGE_SIZE[`
 *  2. `b.size > 0 ∧ b.size mod ALIGN = 0`
 *  3. `∑ b.size = PAGE_SIZE`
 *  4. `b[i].start + b[i].size = b[i+1].start`
 *  5. aucune paire de blocs libres adjacents
 *  6. `g_head ≠ NULL ⟺ g_page ≠ NULL`
 *
 * ### Thread-safety
 * Cet allocateur n'est **pas** thread-safe. L'accès concurrent à l'état du
 * module depuis plusieurs threads entraîne un comportement indéfini. Voir la
 * roadmap dans @ref advanced.md pour l'extension thread-safe prévue.
 *
 * ### Exemple
 * @code
 * #include "alloc.h"
 *
 * int main(void) {
 *     if (init_alloc() != 0) return 1;
 *     char *p = alloc(64);
 *     if (p == NULL) { cleanup(); return 1; }
 *     // ... utilisation de p ...
 *     dealloc(p);
 *     return cleanup();
 * }
 * @endcode
 *
 * @see alloc.c
 * @see test_alloc.c
 * @see mainpage.md
 */

#ifndef ALLOC_H
#define ALLOC_H

#include <stddef.h>

/* ======================================================================== */
/*  Constantes de compilation                                               */
/* ======================================================================== */

/**
 * @def PAGE_SIZE
 * @brief Taille en octets de la région mmap gérée.
 *
 * Doit être un multiple de la taille de page système. L'implémentation de
 * référence est calibrée pour exactement une page système x86-64
 * (4 096 octets).
 */
#define PAGE_SIZE 4096

/**
 * @def ALIGN
 * @brief Alignement minimal (en octets) et seuil de résidu pour le split.
 *
 * Doit être une puissance de deux, au moins `sizeof(void*)`. Positionné à 8
 * sur x86-64 pour respecter l'exigence de l'ABI System V sur les types
 * scalaires (DC-03).
 */
#define ALIGN 8

/* ======================================================================== */
/*  Types                                                                   */
/* ======================================================================== */

/**
 * @struct block
 * @brief  Descripteur hors-bande d'une région contiguë de la page gérée.
 *
 * @details
 * Un descripteur `Block` est alloué sur le tas libc (via `malloc()`) et vit
 * **hors** de la région mmap gérée. Il référence une région contiguë dans
 * la page et indique si cette région est libre ou allouée. Les descripteurs
 * sont chaînés via le pointeur `next`, formant une liste simplement chaînée
 * ordonnée enracinée dans la globale statique `g_head` de `alloc.c`.
 *
 * #### Ordre
 * La liste est maintenue dans l'**ordre croissant de `start`**, et les nœuds
 * consécutifs sont **physiquement contigus** (INV-4) : pour tout `i`,
 * `b[i].start + b[i].size == b[i+1].start`.
 *
 * #### Durée de vie
 * Les descripteurs sont créés par `new_block()` dans `init_alloc()`, dans
 * `alloc()` lors d'un split, et libérés par `dealloc()` via `coalesce()`
 * ou par `cleanup()` au démontage.
 *
 * @note Le champ `free` est un `int` et non un `bool` car le standard cible
 *       est C99 et le code évite `<stdbool.h>` pour minimiser les dépendances
 *       d'en-têtes.
 */
typedef struct block {
    char         *start;  /**< Premier octet de la région gérée dans la page.        */
    size_t        size;   /**< Taille de la région en octets ; toujours multiple de ALIGN. */
    int           free;   /**< Drapeau d'état : `1` = LIBRE, `0` = ALLOUÉ.           */
    struct block *next;   /**< Nœud suivant dans l'ordre croissant, ou NULL.          */
} Block;

/* ======================================================================== */
/*  API publique                                                            */
/* ======================================================================== */

/**
 * @brief Initialise l'allocateur en acquérant une page de 4 Kio du noyau.
 *
 * @details
 * Invoque `mmap(NULL, PAGE_SIZE, PROT_READ|PROT_WRITE,
 * MAP_PRIVATE|MAP_ANONYMOUS, -1, 0)` pour obtenir une page anonyme fraîche,
 * puis crée un unique descripteur `Block` libre couvrant l'intégralité de
 * la page.
 *
 * Si l'allocation de métadonnée (`malloc(sizeof(Block))`) échoue, la page
 * est restituée via `munmap()` (rollback) et l'état global est remis à
 * `NULL`.
 *
 * ### Préconditions
 * Aucune. La fonction est **idempotente** : si l'allocateur est déjà
 * initialisé (`g_page != NULL`), la fonction retourne `0` sans effet de
 * bord.
 *
 * ### Post-conditions (en cas de succès)
 * - `g_page != NULL`
 * - `g_head` pointe sur un unique `Block` libre de taille `PAGE_SIZE`
 * - Les invariants INV-1..6 sont satisfaits
 *
 * @return
 *  - `0` en cas de succès
 *  - `-1` en cas d'échec ; `errno` est positionné par l'appel système ayant
 *    échoué (`mmap` ou `munmap`) ou par `malloc`
 *
 * @note Non thread-safe.
 *
 * @par Exemple
 * @code
 * if (init_alloc() != 0) {
 *     perror("init_alloc");
 *     exit(EXIT_FAILURE);
 * }
 * @endcode
 *
 * @see cleanup()
 * @see alloc()
 */
int init_alloc(void);

/**
 * @brief Alloue `size` octets dans la page gérée selon First-Fit.
 *
 * @details
 * Parcourt la liste de blocs et retourne un pointeur sur le premier bloc
 * libre assez grand pour satisfaire la requête. Si l'espace restant après
 * l'allocation est au moins égal à `ALIGN` octets, le bloc source est
 * scindé en deux : une partie allouée de la taille demandée et une partie
 * libre résiduelle (DC-05).
 *
 * ### Algorithme (§5.1 du CDC)
 * @verbatim
 * cur <- g_head
 * tant que cur != NULL :
 *     si cur.free && cur.size >= size :
 *         reste = cur.size - size
 *         si reste >= ALIGN :
 *             scinder cur en [size | reste]
 *         cur.free = 0
 *         retourner cur.start
 *     cur = cur.next
 * retourner NULL
 * @endverbatim
 *
 * ### Préconditions
 * - `g_page != NULL` (allocateur initialisé)
 * - `size > 0`
 * - `size % ALIGN == 0`
 *
 * Toute précondition violée provoque le retour de `NULL` sans modification
 * d'état.
 *
 * ### Complexité
 * Temps `O(n)`, espace `O(1)`, où `n` est le nombre courant de blocs
 * (majoré par `PAGE_SIZE / ALIGN = 512`).
 *
 * @param[in] size  Nombre d'octets demandés ; doit satisfaire `size > 0` et
 *                  `size % ALIGN == 0`.
 *
 * @return
 *  - Pointeur sur le premier octet de la région allouée en cas de succès
 *  - `NULL` en cas de : taille invalide, taille non alignée, allocateur
 *    non initialisé, aucun bloc libre assez grand, échec d'allocation
 *    de métadonnée
 *
 * @note Non thread-safe.
 * @warning Le pointeur retourné doit être libéré via `dealloc()` ou
 *          récupéré en bloc par `cleanup()`. Le passer à `free()` de la
 *          libc est un comportement indéfini.
 *
 * @par Exemple
 * @code
 * char *buf = alloc(128);
 * if (buf == NULL) {
 *     fprintf(stderr, "allocation échouée\n");
 *     return -1;
 * }
 * memset(buf, 0, 128);
 * dealloc(buf);
 * @endcode
 *
 * @see dealloc()
 */
char *alloc(int size);

/**
 * @brief Libère un bloc précédemment alloué et coalesce immédiatement.
 *
 * @details
 * Recherche dans la liste un `Block` dont le champ `start` correspond au
 * pointeur fourni. En cas de correspondance, le bloc est marqué libre et
 * `coalesce()` est invoqué de manière synchrone (DC-04) pour fusionner
 * tout bloc libre adjacent — potentiellement en cascade.
 *
 * ### Gestion des erreurs
 * - **`ptr == NULL`** — no-op silencieux (conforme à la sémantique de
 *   `free(NULL)` en POSIX et ISO C).
 * - **Double-libération** (`cur->free == 1` à la correspondance) — émet un
 *   diagnostic sur `stderr` et retourne sans modifier l'état.
 * - **Pointeur inconnu** (liste épuisée sans correspondance) — émet un
 *   diagnostic sur `stderr` et retourne sans modifier l'état.
 *
 * ### Post-condition (en cas de libération réussie)
 * L'invariant INV-5 est vérifié : aucune paire de blocs adjacents dans la
 * liste n'est simultanément libre.
 *
 * @param[in] ptr  Pointeur précédemment retourné par `alloc()`, ou `NULL`.
 *
 * @note Non thread-safe.
 * @warning `ptr` doit pointer sur le **premier octet** d'une allocation
 *          retournée par `alloc()`. Passer un pointeur intérieur, un
 *          pointeur issu de `malloc()` libc ou toute autre valeur est un
 *          comportement indéfini — le pointeur sera soit rejeté
 *          (diagnostic de pointeur inconnu), soit silencieusement ignoré.
 *
 * @par Exemple
 * @code
 * char *p = alloc(64);
 * dealloc(p);       // libération valide
 * dealloc(p);       // affiche un diagnostic de double-free, pas de crash
 * dealloc(NULL);    // no-op silencieux
 * @endcode
 *
 * @see alloc()
 * @see cleanup()
 */
void dealloc(char *ptr);

/**
 * @brief Libère toutes les métadonnées et restitue la page gérée au noyau.
 *
 * @details
 * Parcourt la liste de blocs et libère chaque descripteur `Block`, puis
 * invoque `munmap(g_page, PAGE_SIZE)` pour restituer la page utilisateur.
 * Au retour, le module est de nouveau dans son état non initialisé et un
 * appel ultérieur à `init_alloc()` repartira de zéro.
 *
 * ### Idempotence
 * Appeler `cleanup()` lorsque `g_page == NULL` est sûr et retourne `0`.
 *
 * ### Post-conditions (en cas de succès)
 * - `g_head == NULL`
 * - `g_page == NULL`
 * - L'invariant INV-6 est vérifié
 *
 * @return
 *  - `0` en cas de succès
 *  - `-1` si `munmap()` échoue ; `errno` est positionné par le noyau
 *
 * @note Non thread-safe.
 *
 * @par Exemple
 * @code
 * if (cleanup() != 0) perror("cleanup");
 * @endcode
 *
 * @see init_alloc()
 */
int cleanup(void);

/**
 * @brief Affiche un instantané lisible de l'état de l'allocateur sur stdout.
 *
 * @details
 * Parcourt la liste de blocs et imprime un tableau formaté contenant
 * l'adresse de base de la page gérée, la liste des blocs (index, adresse
 * de début, taille, état), les statistiques agrégées (octets libres /
 * alloués et pourcentages), et une vérification en direct de l'invariant
 * INV-5.
 *
 * La fonction est **en lecture seule** : elle n'effectue ni allocation, ni
 * libération, ni appel système autre que `printf`.
 *
 * Cette fonction est destinée au débogage et est classée comme exigence
 * BF-09 avec priorité BASSE dans le CDC.
 *
 * ### Exemple de sortie
 * @verbatim
 * +------------------------------------------------------------+
 * |     ÉTAT DU GESTIONNAIRE DE MÉMOIRE — PSR2102              |
 * +------------------------------------------------------------+
 * |  Page : 0x7f...  Taille : 4096 octets                      |
 * +----+------------------+---------+---------------------------+
 * | ID |   Adresse début  |  Taille | État                      |
 * +----+------------------+---------+---------------------------+
 * |  0 | 0x7f...000       |     64  | [ALLOUÉ]                  |
 * |  1 | 0x7f...040       |    128  | [ALLOUÉ]                  |
 * |  2 | 0x7f...0c0       |   3904  | [LIBRE ]                  |
 * +----+------------------+---------+---------------------------+
 * |  Libre  :  3904 o   Alloué :   192 o                        |
 * |  Blocs  : 3                       INV-5 : OK                |
 * +------------------------------------------------------------+
 * @endverbatim
 *
 * @note Non thread-safe (lit `g_head` sans synchronisation).
 */
void print_alloc_state(void);

#endif /* ALLOC_H */
