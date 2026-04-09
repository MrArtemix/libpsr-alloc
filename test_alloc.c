/*
 * test_alloc.c - Tests du gestionnaire de memoire (PSR2102 Exercice 1)
 *
 * Ce programme exerce les fonctions init_alloc, alloc, dealloc et cleanup
 * dans une serie de scenarios typiques : initialisation, erreurs de taille,
 * allocations multiples, integrite des donnees, coalescing, split,
 * remplissage complet, double-free et nettoyage final.
 *
 * Compilation : voir Makefile, ou directement :
 *     gcc -Wall -Wextra -std=c99 -o test_alloc alloc.c test_alloc.c
 */

#include "alloc.h"
#include <stdio.h>
#include <string.h>

/* Petit framework minimal pour afficher les resultats des tests. */
static int g_tests_passed = 0;
static int g_tests_failed = 0;

#define TEST(id, desc) \
    do { printf("[%-4s] %-54s ", (id), (desc)); } while (0)

#define PASS() \
    do { printf("[ OK ]\n"); g_tests_passed++; return; } while (0)

#define FAIL(msg) \
    do { printf("[ KO ] %s\n", (msg)); g_tests_failed++; cleanup(); return; } while (0)


/* ------------------------------------------------------------------------ */
/* Les tests                                                                */
/* ------------------------------------------------------------------------ */

/* Apres init_alloc, on doit pouvoir allouer toute la page d'un coup. */
static void t01_initialisation(void)
{
    TEST("T-01", "init_alloc() -> 1 bloc libre 4096 o, retour 0");
    cleanup();
    if (init_alloc() != 0) FAIL("init_alloc != 0");
    char *p = alloc(PAGE_SIZE);
    if (p == NULL) FAIL("alloc(4096) a echoue");
    cleanup();
    PASS();
}

/* Les tailles non multiples de 8 doivent etre rejetees. */
static void t02_alloc_non_multiple(void)
{
    TEST("T-02", "alloc(7) non-multiple de 8 -> NULL");
    cleanup();
    if (init_alloc() != 0) FAIL("init");
    if (alloc(7) != NULL) FAIL("alloc(7) n'a pas renvoye NULL");
    cleanup();
    PASS();
}

/* alloc(0) est une taille invalide : on doit obtenir NULL. */
static void t03_alloc_zero(void)
{
    TEST("T-03", "alloc(0) taille nulle -> NULL");
    cleanup();
    if (init_alloc() != 0) FAIL("init");
    if (alloc(0) != NULL) FAIL("alloc(0) n'a pas renvoye NULL");
    cleanup();
    PASS();
}

/* Demander plus que la taille de la page doit echouer. */
static void t04_alloc_oversize(void)
{
    TEST("T-04", "alloc(8192) depasse la page -> NULL");
    cleanup();
    if (init_alloc() != 0) FAIL("init");
    if (alloc(8192) != NULL) FAIL("alloc(8192) n'a pas renvoye NULL");
    cleanup();
    PASS();
}

/* Trois allocations successives doivent donner trois pointeurs distincts. */
static void t05_alloc_multiple(void)
{
    TEST("T-05", "alloc(64)+alloc(128)+alloc(256) -> 3 ptr distincts");
    cleanup();
    if (init_alloc() != 0) FAIL("init");
    char *a = alloc(64);
    char *b = alloc(128);
    char *c = alloc(256);
    if (!a || !b || !c) FAIL("allocation NULL");
    if (a == b || b == c || a == c) FAIL("pointeurs identiques");
    cleanup();
    PASS();
}

/* On ecrit dans un bloc, on libere son voisin, et le contenu doit rester
   intact. Cela verifie qu'on ne stocke rien d'important dans la page. */
static void t06_integrite(void)
{
    TEST("T-06", "memset(a,0xAA,64) : integrite apres dealloc(b)");
    cleanup();
    if (init_alloc() != 0) FAIL("init");
    char *a = alloc(64);
    char *b = alloc(64);
    if (!a || !b) FAIL("alloc");
    memset(a, 0xAA, 64);
    dealloc(b);
    for (int i = 0; i < 64; i++) {
        if ((unsigned char)a[i] != 0xAA) FAIL("corruption detectee");
    }
    cleanup();
    PASS();
}

/* Apres avoir libere deux blocs adjacents, on doit pouvoir reallouer
   toute la page. C'est le test du coalescing. */
static void t07_coalescing(void)
{
    TEST("T-07", "dealloc(b)+dealloc(a) : blocs adjacents fusionnes");
    cleanup();
    if (init_alloc() != 0) FAIL("init");
    char *a = alloc(64);
    char *b = alloc(128);
    if (!a || !b) FAIL("alloc");
    dealloc(b);
    dealloc(a);
    char *big = alloc(PAGE_SIZE);
    if (big == NULL) FAIL("alloc(4096) echoue apres fusion");
    cleanup();
    PASS();
}

/* Meme idee avec plusieurs allocations : on libere tout et on doit pouvoir
   reallouer toute la page grace a la fusion en cascade. */
static void t08_coalescing_total(void)
{
    TEST("T-08", "dealloc all -> alloc(4096) != NULL");
    cleanup();
    if (init_alloc() != 0) FAIL("init");
    char *a = alloc(8);
    char *b = alloc(16);
    char *c = alloc(32);
    char *d = alloc(64);
    if (!a || !b || !c || !d) FAIL("alloc");
    dealloc(a); dealloc(b); dealloc(c); dealloc(d);
    char *big = alloc(PAGE_SIZE);
    if (big == NULL) FAIL("alloc(4096) echoue");
    cleanup();
    PASS();
}

/* On cree un trou libre de 16 octets entre deux blocs alloues, puis on
   alloue 8 octets dedans. Le residu de 8 octets doit rester utilisable. */
static void t09_split(void)
{
    TEST("T-09", "alloc(8) dans bloc de 16 libere -> residu 8 o");
    cleanup();
    if (init_alloc() != 0) FAIL("init");
    char *a = alloc(8);
    char *b = alloc(16);
    char *c = alloc(8);
    if (!a || !b || !c) FAIL("alloc setup");
    dealloc(b);  /* trou central de 16 o, entoure d'alloues */
    char *x = alloc(8);
    if (x != b) FAIL("first-fit n'a pas repris le trou");
    char *y = alloc(8);
    if (y == NULL) FAIL("residu 8o non reutilise");
    if (y != b + 8) FAIL("residu n'est pas a b+8");
    cleanup();
    PASS();
}

/* On remplit completement la page avec 512 allocations de 8 octets.
   La 513e doit echouer. */
static void t10_remplissage(void)
{
    TEST("T-10", "512 alloc(8) puis alloc(8) sur page pleine -> NULL");
    cleanup();
    if (init_alloc() != 0) FAIL("init");
    for (int i = 0; i < 512; i++) {
        if (alloc(8) == NULL) FAIL("allocation prematuree NULL");
    }
    if (alloc(8) != NULL) FAIL("allocation sur page pleine");
    cleanup();
    PASS();
}

/* Liberer deux fois le meme pointeur doit afficher un message d'erreur
   mais ne doit PAS planter le programme. */
static void t11_double_free(void)
{
    TEST("T-11", "dealloc(p) x2 : message stderr, pas de crash");
    cleanup();
    if (init_alloc() != 0) FAIL("init");
    char *p = alloc(64);
    if (!p) FAIL("alloc");
    dealloc(p);
    dealloc(p);  /* doit afficher un message sans crash */
    cleanup();
    PASS();
}

/* Apres cleanup, toute allocation doit echouer jusqu'a la prochaine init. */
static void t12_cleanup(void)
{
    TEST("T-12", "cleanup() : retour 0, page liberee, re-init possible");
    cleanup();
    if (init_alloc() != 0) FAIL("init");
    char *p = alloc(128);
    if (!p) FAIL("alloc");
    if (cleanup() != 0) FAIL("cleanup != 0");
    if (alloc(8) != NULL) FAIL("alloc fonctionne apres cleanup");
    if (init_alloc() != 0) FAIL("re-init echoue");
    cleanup();
    PASS();
}


/* ------------------------------------------------------------------------ */
/* Programme principal                                                      */
/* ------------------------------------------------------------------------ */

int main(void)
{
    printf("\n");
    printf("============================================================\n");
    printf("  PSR2102 - Exercice 1 : Tests du gestionnaire memoire\n");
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
    printf("  Resultat : %2d reussis / %2d echoues / %2d total\n",
           g_tests_passed, g_tests_failed,
           g_tests_passed + g_tests_failed);
    printf("============================================================\n\n");

    /* Petite demo visuelle : on alloue 2 blocs et on affiche l'etat. */
    printf("Demo print_alloc_state() apres init + 2 allocs :\n");
    init_alloc();
    (void)alloc(64);
    (void)alloc(128);
    print_alloc_state();
    cleanup();

    return (g_tests_failed == 0) ? 0 : 1;
}
