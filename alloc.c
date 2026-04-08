/**
 * @file    alloc.c
 * @brief   Implémentation centrale de libpsr-alloc.
 *
 * @details
 * Ce fichier contient l'implémentation complète des sept fonctions qui
 * constituent libpsr-alloc : les cinq points d'entrée publics déclarés dans
 * `alloc.h` plus deux auxiliaires internes (`new_block` et `coalesce`) à
 * liaison statique.
 *
 * L'implémentation respecte les cinq décisions de conception (DC-01..05) et
 * préserve les six invariants (INV-1..6) entre chaque paire d'appels de
 * l'API publique.
 *
 * @see alloc.h
 * @see docs/architecture.md
 * @see docs/advanced.md
 */

/* ------------------------------------------------------------------------ */
/*  1. Includes et définitions                                              */
/* ------------------------------------------------------------------------ */
#include "alloc.h"
#include <sys/mman.h>   /* mmap munmap PROT_* MAP_*                        */
#include <stdlib.h>     /* malloc free                                     */
#include <stdio.h>      /* fprintf stderr printf                           */
#include <errno.h>      /* errno                                           */

/* ------------------------------------------------------------------------ */
/*  2. État du module — deux globales statiques                             */
/* ------------------------------------------------------------------------ */

/**
 * @var g_page
 * @brief Adresse de base de la page utilisateur gérée par mmap.
 *
 * `NULL` lorsque l'allocateur n'est pas initialisé. Positionné par
 * `init_alloc()` et remis à NULL par `cleanup()`. Toujours maintenu
 * cohérent avec `g_head` conformément à INV-6.
 */
static char *g_page = NULL;

/**
 * @var g_head
 * @brief Tête de la liste externe des descripteurs Block.
 *
 * `NULL` lorsque l'allocateur n'est pas initialisé. Positionné par
 * `init_alloc()` et remis à NULL par `cleanup()`. La liste est maintenue
 * dans l'ordre croissant de `start` et les descripteurs sont physiquement
 * contigus (INV-4).
 */
static Block *g_head = NULL;

/* ------------------------------------------------------------------------ */
/*  3. Auxiliaires internes — déclarations anticipées                       */
/* ------------------------------------------------------------------------ */

/**
 * @brief   Alloue un descripteur `Block` sur le tas libc (DC-01).
 * @param[in] start    Premier octet de la région décrite dans la page.
 * @param[in] size     Taille de la région en octets (multiple de `ALIGN`).
 * @param[in] is_free  `1` pour un bloc libre, `0` pour un bloc alloué.
 * @return  Pointeur sur le descripteur nouvellement alloué, ou `NULL` si OOM.
 */
static Block *new_block(char *start, size_t size, int is_free);

/**
 * @brief   Fusionne tous les blocs libres adjacents en cascade (DC-04).
 * @details Appelé par `dealloc()` après avoir marqué un bloc comme libre.
 *          Rétablit l'invariant INV-5 — après l'appel, aucune paire de
 *          blocs consécutifs dans la liste n'est simultanément libre.
 */
static void coalesce(void);

/* ======================================================================== */
/*  4. Interface publique                                                   */
/* ======================================================================== */

/**
 * @brief   Initialise l'allocateur en acquérant une page de 4 Kio via `mmap()`.
 * @see     alloc.h
 * @details Implémente BF-01 (§4.1 du CDC). En cas de succès, un unique bloc
 *          libre couvrant l'intégralité de la page est créé. Si l'allocation
 *          de métadonnée échoue après un `mmap` réussi, la fonction déroule
 *          un rollback via `munmap()` et remet `g_page` à `NULL`.
 */
int init_alloc(void)
{
    /* Idempotent : déjà initialisé → succès silencieux */
    if (g_page != NULL) {
        return 0;
    }

    void *p = mmap(NULL, PAGE_SIZE,
                   PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS,
                   -1, 0);
    if (p == MAP_FAILED) {
        return -1;                            /* errno positionné par mmap */
    }
    g_page = (char *)p;

    g_head = new_block(g_page, (size_t)PAGE_SIZE, 1 /* LIBRE */);
    if (g_head == NULL) {
        /* Rollback propre — §2.4 risque mmap ENOMEM */
        munmap(g_page, PAGE_SIZE);
        g_page = NULL;
        return -1;
    }
    return 0;
}

/**
 * @brief   Alloue `size` octets dans la page gérée selon First-Fit.
 * @see     alloc.h
 * @details Implémente BF-02 (§4.2 et §5.1 du CDC). La fonction parcourt la
 *          liste de blocs dans l'ordre d'insertion et s'arrête au premier
 *          bloc libre assez grand pour satisfaire la requête. Si l'espace
 *          restant est d'au moins `ALIGN` octets, le bloc source est
 *          scindé via `new_block()` (DC-05).
 */
char *alloc(int size)
{
    /* Pré-conditions DC-03 + BNF-02 */
    if (g_page == NULL)         return NULL;  /* non initialisé            */
    if (size <= 0)              return NULL;  /* taille invalide           */
    if ((size % ALIGN) != 0)    return NULL;  /* non aligné                */

    Block *cur = g_head;
    while (cur != NULL) {
        if (cur->free == 1 && cur->size >= (size_t)size) {
            /* DC-02 : First-Fit trouvé */
            size_t reste = cur->size - (size_t)size;

            /* DC-05 : split si reste utilisable (>= ALIGN) */
            if (reste >= (size_t)ALIGN) {
                Block *split = new_block(cur->start + size, reste, 1);
                if (split == NULL) {
                    return NULL;              /* malloc métadonnée échoué  */
                }
                split->next = cur->next;
                cur->next   = split;
                cur->size   = (size_t)size;
            }

            cur->free = 0;                    /* marque ALLOUÉ             */
            return cur->start;                /* POST : INV-2,3,4,5 ok     */
        }
        cur = cur->next;
    }
    return NULL;                              /* espace insuffisant        */
}

/**
 * @brief   Libère un bloc précédemment alloué et coalesce immédiatement.
 * @see     alloc.h
 * @details Implémente BF-03 et BF-08 (§4.3 du CDC). Gère trois classes
 *          d'erreurs sans modifier l'état : pointeur `NULL` (silencieux),
 *          double-libération (diagnostic stderr) et pointeur inconnu
 *          (diagnostic stderr).
 */
void dealloc(char *ptr)
{
    /* Garde NULL : conforme free(NULL) POSIX/ISO C */
    if (ptr == NULL) {
        return;
    }

    Block *cur = g_head;
    while (cur != NULL) {
        if (cur->start == ptr) {
            /* BF-08 : détection double-free */
            if (cur->free == 1) {
                fprintf(stderr,
                        "[dealloc] ERREUR : double-free détecté sur %p\n",
                        (void *)ptr);
                return;                       /* retour sans modification  */
            }
            cur->free = 1;                    /* marque LIBRE              */
            coalesce();                       /* DC-04 : immédiat — INV-5  */
            return;
        }
        cur = cur->next;
    }

    /* Liste exhaustée : pointeur inconnu */
    fprintf(stderr,
            "[dealloc] ERREUR : pointeur inconnu %p\n",
            (void *)ptr);
}

/**
 * @brief   Libère toutes les métadonnées et restitue la page au noyau.
 * @see     alloc.h
 * @details Implémente BF-04 (§4.4 du CDC). Parcourt la liste de blocs et
 *          libère chaque descripteur, puis invoque `munmap()` sur la page
 *          utilisateur. Idempotent : appeler `cleanup()` lorsque
 *          `g_page == NULL` est un no-op qui retourne `0`.
 */
int cleanup(void)
{
    /* Idempotent : rien à faire */
    if (g_page == NULL) {
        return 0;
    }

    /* Libère chaque nœud Block du tas système */
    Block *cur = g_head;
    while (cur != NULL) {
        Block *next = cur->next;
        free(cur);
        cur = next;
    }
    g_head = NULL;

    /* Restitue la page au kernel */
    if (munmap(g_page, PAGE_SIZE) != 0) {
        return -1;                            /* errno positionné          */
    }
    g_page = NULL;
    return 0;
}

/**
 * @brief   Affiche un instantané complet de l'état sur stdout pour le débogage.
 * @see     alloc.h
 * @details Implémente BF-09 (§8.2 du CDC). En lecture seule : n'effectue ni
 *          appel système ni allocation. Affiche chaque bloc avec son index,
 *          son adresse de début, sa taille et son état, ainsi que des
 *          statistiques agrégées et une vérification en direct de
 *          l'invariant INV-5.
 */
void print_alloc_state(void)
{
    printf("\n");
    printf("+------------------------------------------------------------+\n");
    printf("|     ÉTAT DU GESTIONNAIRE DE MÉMOIRE — PSR2102              |\n");
    printf("+------------------------------------------------------------+\n");

    if (g_page == NULL) {
        printf("|  Gestionnaire NON INITIALISÉ (g_page == NULL)              |\n");
        printf("+------------------------------------------------------------+\n\n");
        return;
    }

    printf("|  Page : %-14p  Taille : %d octets             |\n",
           (void *)g_page, PAGE_SIZE);
    printf("+----+------------------+---------+---------------------------+\n");
    printf("| ID |   Adresse début  |  Taille | État                      |\n");
    printf("+----+------------------+---------+---------------------------+\n");

    int    id          = 0;
    size_t total_libre = 0;
    size_t total_alloc = 0;
    int    n_libre     = 0;
    int    n_alloue    = 0;
    int    inv5_ok     = 1;

    Block *cur = g_head;
    while (cur != NULL) {
        const char *etat = (cur->free == 1) ? "LIBRE " : "ALLOUÉ";
        printf("| %2d | %-16p | %6zu  | [%s]                  |\n",
               id, (void *)cur->start, cur->size, etat);

        if (cur->free == 1) {
            total_libre += cur->size;
            n_libre++;
        } else {
            total_alloc += cur->size;
            n_alloue++;
        }

        /* Vérification live INV-5 : deux libres adjacents interdits */
        if (cur->next != NULL
            && cur->free == 1
            && cur->next->free == 1) {
            inv5_ok = 0;
        }

        cur = cur->next;
        id++;
    }

    printf("+----+------------------+---------+---------------------------+\n");

    size_t total = total_libre + total_alloc;
    double pct_libre = (total > 0) ? (100.0 * (double)total_libre / (double)total) : 0.0;
    double pct_alloc = (total > 0) ? (100.0 * (double)total_alloc / (double)total) : 0.0;

    printf("|  Libre  : %5zu o (%5.1f%%)   Alloué : %5zu o (%5.1f%%)     |\n",
           total_libre, pct_libre, total_alloc, pct_alloc);
    printf("|  Blocs  : %d (%d libres + %d alloués)      INV-5 : %-5s       |\n",
           id, n_libre, n_alloue, inv5_ok ? "OK" : "VIOLÉ");
    printf("+------------------------------------------------------------+\n\n");
}

/* ======================================================================== */
/*  5. Implémentations internes                                             */
/* ======================================================================== */

/**
 * @brief   Alloue un descripteur `Block` sur le tas libc.
 * @param[in] start    Premier octet de la région décrite dans la page.
 * @param[in] size     Taille de la région en octets (multiple de `ALIGN`).
 * @param[in] is_free  `1` pour LIBRE, `0` pour ALLOUÉ.
 * @return  Pointeur sur le descripteur nouvellement alloué, ou `NULL` si OOM.
 * @details DC-01 : les descripteurs vivent hors de la page mmap gérée. Le
 *          champ `next` est initialisé à `NULL` — l'appelant est responsable
 *          de l'insertion du descripteur dans la liste.
 */
static Block *new_block(char *start, size_t size, int is_free)
{
    Block *b = (Block *)malloc(sizeof(Block));
    if (b == NULL) {
        return NULL;
    }
    b->start = start;
    b->size  = size;
    b->free  = is_free;
    b->next  = NULL;
    return b;
}

/**
 * @brief   Fusionne les blocs libres adjacents en cascade (§5.2 du CDC).
 * @details DC-04 — invoqué par `dealloc()` immédiatement après avoir marqué
 *          un bloc comme libre. La boucle n'avance pas après une fusion
 *          réussie afin que les adjacences chaînées soient absorbées en un
 *          seul passage.
 *
 * ### Précondition
 * INV-1..4 sont satisfaits ; INV-5 peut être violé.
 *
 * ### Post-condition
 * INV-5 est satisfait — aucune paire de blocs consécutifs dans la liste
 * n'est simultanément libre.
 */
static void coalesce(void)
{
    Block *cur = g_head;
    while (cur != NULL && cur->next != NULL) {
        Block *nxt = cur->next;

        if (cur->free == 1
            && nxt->free == 1
            && (cur->start + cur->size) == nxt->start) {   /* INV-4 */
            /* Fusion : absorbe nxt dans cur */
            cur->size += nxt->size;                        /* INV-3 préservé */
            cur->next  = nxt->next;
            free(nxt);                                     /* libère méta    */
            /* pas d'avance : cascade possible sur le nouveau cur->next */
        } else {
            cur = cur->next;
        }
    }
    /* POST : INV-5 satisfait */
}
