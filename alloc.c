/*
 * alloc.c - Implementation du gestionnaire de memoire (PSR2102 Exercice 1)
 *
 * On gere une unique page de 4 Ko obtenue via mmap. Les metadonnees (liste
 * chainee des blocs) vivent sur le tas libc, pas dans la page elle-meme,
 * ce qui permet de laisser les 4 Ko entierement disponibles a l'utilisateur.
 *
 * Heuristique d'allocation : first-fit.
 * Les blocs libres adjacents sont fusionnes immediatement apres dealloc().
 */

#include "alloc.h"
#include <sys/mman.h>   /* mmap, munmap, PROT_*, MAP_* */
#include <stdlib.h>     /* malloc, free                */
#include <stdio.h>      /* fprintf, stderr, printf     */
#include <errno.h>      /* errno                       */

/* Etat global de l'allocateur.
   g_page : adresse de base de la page mmap (NULL si non initialise).
   g_head : tete de la liste chainee des blocs. */
static char  *g_page = NULL;
static Block *g_head = NULL;

/* Auxiliaires internes. */
static Block *new_block(char *start, size_t size, int is_free);
static void   coalesce(void);


/* ------------------------------------------------------------------------ */
/* Fonctions publiques                                                      */
/* ------------------------------------------------------------------------ */

int init_alloc(void)
{
    /* Si deja initialise, on ne fait rien. */
    if (g_page != NULL) {
        return 0;
    }

    /* Demande d'une page de 4 Ko au noyau. */
    void *p = mmap(NULL, PAGE_SIZE,
                   PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS,
                   -1, 0);
    if (p == MAP_FAILED) {
        return -1;
    }
    g_page = (char *)p;

    /* Creation du bloc initial : un seul bloc libre couvrant la page. */
    g_head = new_block(g_page, (size_t)PAGE_SIZE, 1);
    if (g_head == NULL) {
        /* Si on n'arrive pas a allouer le descripteur, on libere la page. */
        munmap(g_page, PAGE_SIZE);
        g_page = NULL;
        return -1;
    }
    return 0;
}

char *alloc(int size)
{
    /* Verification des preconditions. */
    if (g_page == NULL)      return NULL;  /* pas initialise   */
    if (size <= 0)           return NULL;  /* taille invalide  */
    if ((size % ALIGN) != 0) return NULL;  /* pas aligne sur 8 */

    /* Parcours de la liste : on prend le premier bloc libre assez grand. */
    Block *cur = g_head;
    while (cur != NULL) {
        if (cur->free == 1 && cur->size >= (size_t)size) {
            size_t reste = cur->size - (size_t)size;

            /* Si le reste est utilisable, on scinde le bloc en deux. */
            if (reste >= (size_t)ALIGN) {
                Block *split = new_block(cur->start + size, reste, 1);
                if (split == NULL) {
                    return NULL;
                }
                split->next = cur->next;
                cur->next = split;
                cur->size = (size_t)size;
            }

            cur->free = 0;
            return cur->start;
        }
        cur = cur->next;
    }

    /* Aucun bloc libre assez grand. */
    return NULL;
}

void dealloc(char *ptr)
{
    /* free(NULL) doit etre un no-op (conforme POSIX). */
    if (ptr == NULL) {
        return;
    }

    /* Recherche du bloc correspondant dans la liste. */
    Block *cur = g_head;
    while (cur != NULL) {
        if (cur->start == ptr) {
            /* Detection du double-free : le bloc est deja libre. */
            if (cur->free == 1) {
                fprintf(stderr,
                        "[dealloc] ERREUR : double-free detecte sur %p\n",
                        (void *)ptr);
                return;
            }
            cur->free = 1;
            coalesce();  /* fusion immediate des blocs libres adjacents */
            return;
        }
        cur = cur->next;
    }

    /* Pointeur inconnu : on previent l'utilisateur mais on ne plante pas. */
    fprintf(stderr,
            "[dealloc] ERREUR : pointeur inconnu %p\n",
            (void *)ptr);
}

int cleanup(void)
{
    /* Rien a faire si on n'est pas initialise. */
    if (g_page == NULL) {
        return 0;
    }

    /* On libere tous les descripteurs de la liste chainee. */
    Block *cur = g_head;
    while (cur != NULL) {
        Block *next = cur->next;
        free(cur);
        cur = next;
    }
    g_head = NULL;

    /* On rend la page au noyau. */
    if (munmap(g_page, PAGE_SIZE) != 0) {
        return -1;
    }
    g_page = NULL;
    return 0;
}

void print_alloc_state(void)
{
    printf("\n");
    printf("+------------------------------------------------------------+\n");
    printf("|     ETAT DU GESTIONNAIRE DE MEMOIRE - PSR2102              |\n");
    printf("+------------------------------------------------------------+\n");

    if (g_page == NULL) {
        printf("|  Gestionnaire NON INITIALISE (g_page == NULL)              |\n");
        printf("+------------------------------------------------------------+\n\n");
        return;
    }

    printf("|  Page : %-14p  Taille : %d octets             |\n",
           (void *)g_page, PAGE_SIZE);
    printf("+----+------------------+---------+---------------------------+\n");
    printf("| ID |   Adresse debut  |  Taille | Etat                      |\n");
    printf("+----+------------------+---------+---------------------------+\n");

    int    id          = 0;
    size_t total_libre = 0;
    size_t total_alloc = 0;
    int    n_libre     = 0;
    int    n_alloue    = 0;
    int    adjacents_libres = 0;

    /* Parcours de la liste et affichage de chaque bloc. */
    Block *cur = g_head;
    while (cur != NULL) {
        const char *etat = (cur->free == 1) ? "LIBRE " : "ALLOUE";
        printf("| %2d | %-16p | %6zu  | [%s]                  |\n",
               id, (void *)cur->start, cur->size, etat);

        if (cur->free == 1) {
            total_libre += cur->size;
            n_libre++;
        } else {
            total_alloc += cur->size;
            n_alloue++;
        }

        /* Detecte deux blocs libres adjacents (signe d'un bug de coalesce). */
        if (cur->next != NULL
            && cur->free == 1
            && cur->next->free == 1) {
            adjacents_libres = 1;
        }

        cur = cur->next;
        id++;
    }

    printf("+----+------------------+---------+---------------------------+\n");

    size_t total = total_libre + total_alloc;
    double pct_libre = (total > 0) ? (100.0 * (double)total_libre / (double)total) : 0.0;
    double pct_alloc = (total > 0) ? (100.0 * (double)total_alloc / (double)total) : 0.0;

    printf("|  Libre  : %5zu o (%5.1f%%)   Alloue : %5zu o (%5.1f%%)     |\n",
           total_libre, pct_libre, total_alloc, pct_alloc);
    printf("|  Blocs  : %d (%d libres + %d alloues)      Coalesce : %-5s   |\n",
           id, n_libre, n_alloue, adjacents_libres ? "KO" : "OK");
    printf("+------------------------------------------------------------+\n\n");
}


/* ------------------------------------------------------------------------ */
/* Auxiliaires internes                                                     */
/* ------------------------------------------------------------------------ */

/* Cree un nouveau descripteur Block sur le tas libc.
   Retourne NULL si malloc echoue. */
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

/* Fusionne tous les couples de blocs libres adjacents dans la liste.
   La boucle ne progresse pas apres une fusion reussie, ce qui permet de
   traiter les cascades en un seul passage. */
static void coalesce(void)
{
    Block *cur = g_head;
    while (cur != NULL && cur->next != NULL) {
        Block *nxt = cur->next;

        /* Deux blocs libres physiquement contigus -> on fusionne. */
        if (cur->free == 1
            && nxt->free == 1
            && (cur->start + cur->size) == nxt->start) {
            cur->size += nxt->size;
            cur->next  = nxt->next;
            free(nxt);
            /* on ne fait pas cur = cur->next : il peut encore y avoir
               une fusion avec le nouveau cur->next */
        } else {
            cur = cur->next;
        }
    }
}
