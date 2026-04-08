/* ========================================================================
 * test_alloc.c — 12 batteries de tests (T-01 à T-12)
 * ------------------------------------------------------------------------
 * Projet      : PSR2102 — Exercice 1
 * Réf. CDC    : §15 Plan de Tests Complet
 * Couverture  : DC-01..05 · BF-01..09 · BNF-02/04/05/08
 * ------------------------------------------------------------------------
 * Exécution   : make test           (compilation standard + run)
 *               make asan           (AddressSanitizer — BNF-04)
 *               make fanalyzer      (analyse statique — BNF-05)
 * ======================================================================== */

#include "alloc.h"
#include <stdio.h>
#include <string.h>

/* ------------------------------------------------------------------------ */
/*  Framework minimal de test                                               */
/* ------------------------------------------------------------------------ */
static int g_tests_passed = 0;
static int g_tests_failed = 0;

#define TEST(id, desc)                                                     \
    do { printf("[%-4s] %-54s ", (id), (desc)); } while (0)

#define PASS()                                                             \
    do { printf("[ OK ]\n"); g_tests_passed++; return; } while (0)

#define FAIL(msg)                                                          \
    do { printf("[ KO ] %s\n", (msg)); g_tests_failed++; cleanup(); return; } while (0)

/* ======================================================================== */
/*  Batteries T-01 à T-12                                                   */
/* ======================================================================== */

/* T-01 : Initialisation — BF-01 ------------------------------------------ */
static void t01_initialisation(void)
{
    TEST("T-01", "init_alloc() -> 1 bloc libre 4096 o, retour 0");
    cleanup();
    if (init_alloc() != 0)    FAIL("init_alloc != 0");
    /* Vérification indirecte : un unique bloc de 4096 → alloc(4096) OK */
    char *p = alloc(PAGE_SIZE);
    if (p == NULL)            FAIL("alloc(4096) a échoué");
    cleanup();
    PASS();
}

/* T-02 : alloc non-multiple de 8 — BNF-02 -------------------------------- */
static void t02_alloc_non_multiple(void)
{
    TEST("T-02", "alloc(7) non-multiple de 8 -> NULL");
    cleanup();
    if (init_alloc() != 0)    FAIL("init");
    if (alloc(7) != NULL)     FAIL("alloc(7) n'a pas renvoyé NULL");
    cleanup();
    PASS();
}

/* T-03 : alloc taille nulle — BNF-02 ------------------------------------- */
static void t03_alloc_zero(void)
{
    TEST("T-03", "alloc(0) taille nulle -> NULL");
    cleanup();
    if (init_alloc() != 0)    FAIL("init");
    if (alloc(0) != NULL)     FAIL("alloc(0) n'a pas renvoyé NULL");
    cleanup();
    PASS();
}

/* T-04 : alloc dépasse page — BF-07 -------------------------------------- */
static void t04_alloc_oversize(void)
{
    TEST("T-04", "alloc(8192) dépasse page -> NULL");
    cleanup();
    if (init_alloc() != 0)    FAIL("init");
    if (alloc(8192) != NULL)  FAIL("alloc(8192) n'a pas renvoyé NULL");
    cleanup();
    PASS();
}

/* T-05 : allocations multiples — BF-02 ----------------------------------- */
static void t05_alloc_multiple(void)
{
    TEST("T-05", "alloc(64)+alloc(128)+alloc(256) -> 3 ptr distincts");
    cleanup();
    if (init_alloc() != 0)    FAIL("init");
    char *a = alloc(64);
    char *b = alloc(128);
    char *c = alloc(256);
    if (!a || !b || !c)       FAIL("allocation NULL");
    if (a == b || b == c || a == c) FAIL("pointeurs identiques");
    cleanup();
    PASS();
}

/* T-06 : intégrité des données — BF-03 ----------------------------------- */
static void t06_integrite(void)
{
    TEST("T-06", "memset(a,0xAA,64) : intégrité après dealloc(b)");
    cleanup();
    if (init_alloc() != 0)    FAIL("init");
    char *a = alloc(64);
    char *b = alloc(64);
    if (!a || !b)             FAIL("alloc");
    memset(a, 0xAA, 64);
    dealloc(b);
    for (int i = 0; i < 64; i++) {
        if ((unsigned char)a[i] != 0xAA) FAIL("corruption détectée");
    }
    cleanup();
    PASS();
}

/* T-07 : coalescing adjacent — DC-04 ------------------------------------- */
static void t07_coalescing(void)
{
    TEST("T-07", "dealloc(b)+dealloc(a) : blocs adjacents fusionnés");
    cleanup();
    if (init_alloc() != 0)    FAIL("init");
    char *a = alloc(64);
    char *b = alloc(128);
    if (!a || !b)             FAIL("alloc");
    dealloc(b);
    dealloc(a);
    /* Après coalescing complet, la page doit redevenir un unique bloc */
    char *big = alloc(PAGE_SIZE);
    if (big == NULL)          FAIL("alloc(4096) échoué après fusion");
    cleanup();
    PASS();
}

/* T-08 : coalescing total — DC-04 ---------------------------------------- */
static void t08_coalescing_total(void)
{
    TEST("T-08", "dealloc all -> alloc(4096) != NULL");
    cleanup();
    if (init_alloc() != 0)    FAIL("init");
    char *a = alloc(8);
    char *b = alloc(16);
    char *c = alloc(32);
    char *d = alloc(64);
    if (!a || !b || !c || !d) FAIL("alloc");
    dealloc(a); dealloc(b); dealloc(c); dealloc(d);
    char *big = alloc(PAGE_SIZE);
    if (big == NULL)          FAIL("alloc(4096) échoué");
    cleanup();
    PASS();
}

/* T-09 : split — DC-05 --------------------------------------------------- */
static void t09_split(void)
{
    TEST("T-09", "alloc(8) dans bloc de 16 libéré -> résidu 8 o");
    cleanup();
    if (init_alloc() != 0)    FAIL("init");
    /* Crée un trou central de 16 o entre blocs alloués (pas de coalescing) */
    char *a = alloc(8);
    char *b = alloc(16);
    char *c = alloc(8);
    if (!a || !b || !c)       FAIL("alloc setup");
    dealloc(b);               /* bloc 16o libre, entouré d'alloués        */
    /* First-fit trouve le trou de 16, split en 8A + 8L */
    char *x = alloc(8);
    if (x != b)               FAIL("first-fit n'a pas repris le trou");
    /* Le résidu de 8 o doit être réutilisable */
    char *y = alloc(8);
    if (y == NULL)            FAIL("résidu 8o non réutilisé");
    if (y != b + 8)           FAIL("résidu n'est pas à b+8");
    cleanup();
    PASS();
}

/* T-10 : remplissage complet — BF-07 ------------------------------------- */
static void t10_remplissage(void)
{
    TEST("T-10", "512 alloc(8) puis alloc(8) sur page pleine -> NULL");
    cleanup();
    if (init_alloc() != 0)    FAIL("init");
    for (int i = 0; i < 512; i++) {
        if (alloc(8) == NULL) FAIL("allocation prématurée NULL");
    }
    if (alloc(8) != NULL)     FAIL("allocation sur page pleine");
    cleanup();
    PASS();
}

/* T-11 : double-free — BF-08 --------------------------------------------- */
static void t11_double_free(void)
{
    TEST("T-11", "dealloc(p) x2 : message stderr, pas de crash");
    cleanup();
    if (init_alloc() != 0)    FAIL("init");
    char *p = alloc(64);
    if (!p)                   FAIL("alloc");
    dealloc(p);
    dealloc(p);               /* Doit afficher message stderr sans crash   */
    cleanup();
    PASS();
}

/* T-12 : cleanup — BF-04 ------------------------------------------------- */
static void t12_cleanup(void)
{
    TEST("T-12", "cleanup() : retour 0, g_page=NULL, noeuds libérés");
    cleanup();
    if (init_alloc() != 0)    FAIL("init");
    char *p = alloc(128);
    if (!p)                   FAIL("alloc");
    if (cleanup() != 0)       FAIL("cleanup != 0");
    /* Vérif indirecte g_page == NULL : alloc doit renvoyer NULL */
    if (alloc(8) != NULL)     FAIL("alloc fonctionne après cleanup");
    /* Vérif cycle complet : re-init doit marcher */
    if (init_alloc() != 0)    FAIL("re-init échoué");
    cleanup();
    PASS();
}

/* ======================================================================== */
/*  Entrée principale                                                       */
/* ======================================================================== */
int main(void)
{
    printf("\n");
    printf("============================================================\n");
    printf("  PSR2102 — Exercice 1 : Tests du gestionnaire mémoire      \n");
    printf("  Plan de tests §15 — 12 batteries T-01..T-12               \n");
    printf("============================================================\n");

    t01_initialisation();
    t02_alloc_non_multiple();
    t03_alloc_zero();
    t04_alloc_oversize();
    t05_alloc_multiple();
    t06_integrite();
    t07_coalescing();
    t08_coalescing_total();
    t09_split();
    t10_remplissage();
    t11_double_free();
    t12_cleanup();

    printf("------------------------------------------------------------\n");
    printf("  Résultat : %2d réussis · %2d échoués · %2d total\n",
           g_tests_passed, g_tests_failed,
           g_tests_passed + g_tests_failed);
    printf("============================================================\n\n");

    /* Démonstration finale : tableau de bord développeur */
    printf("Démonstration print_alloc_state() après init + 2 allocs :\n");
    init_alloc();
    (void)alloc(64);
    (void)alloc(128);
    print_alloc_state();
    cleanup();

    return (g_tests_failed == 0) ? 0 : 1;
}
