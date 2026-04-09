/*
 * demo.c - Petite console interactive pour jouer avec l'allocateur
 *
 * Permet de piloter le gestionnaire de memoire a la main en tapant des
 * commandes (init, alloc, dealloc, write, read, state, list, cleanup).
 * On maintient une table de pointeurs indexes par un petit entier ID
 * pour que l'utilisateur puisse facilement designer les blocs alloues.
 *
 * Compilation : make demo
 *            ou gcc -Wall -Wextra -std=c99 -o demo_cli alloc.c demo.c
 */

#include "alloc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_SLOTS 64

/* Table de pointeurs indexes par ID utilisateur */
static char *slots[MAX_SLOTS];
static int slot_size[MAX_SLOTS];

/* ------------------------------------------------------------------------ */
static void afficher_banniere(void)
{
    printf("\n");
    printf("+==========================================================+\n");
    printf("| libpsr-alloc - Console interactive PSR2102 |\n");
    printf("| Tape 'help' pour la liste des commandes |\n");
    printf("+==========================================================+\n\n");
}

static void afficher_aide(void)
{
    printf("\nCommandes disponibles :\n");
    printf(" init initialise l'allocateur (mmap 4 Kio)\n");
    printf(" alloc <taille> alloue <taille> octets (multiple de 8)\n");
    printf(" -> retourne un ID reutilisable\n");
    printf(" dealloc <id> libere le bloc d'ID <id>\n");
    printf(" write <id> <texte> ecrit <texte> dans le bloc <id>\n");
    printf(" read <id> affiche le contenu du bloc <id>\n");
    printf(" state affiche l'etat interne complet\n");
    printf(" list liste les pointeurs actifs\n");
    printf(" cleanup restitue la page au noyau\n");
    printf(" help affiche cette aide\n");
    printf(" quit quitte (appelle cleanup avant)\n\n");
    printf("Exemples :\n");
    printf(" > init\n");
    printf(" > alloc 64\n");
    printf(" > alloc 128\n");
    printf(" > write 0 Bonjour UVCI\n");
    printf(" > read 0\n");
    printf(" > state\n");
    printf(" > dealloc 0\n");
    printf(" > cleanup\n");
    printf(" > quit\n\n");
}

/* ------------------------------------------------------------------------ */
static int trouver_slot_libre(void)
{
    for (int i = 0; i < MAX_SLOTS; i++) {
        if (slots[i] == NULL) return i;
    }
    return -1;
}

static void cmd_init(void)
{
    int r = init_alloc();
    if (r == 0) printf(" OK init_alloc() = 0\n");
    else printf(" KO init_alloc() = %d\n", r);
}

static void cmd_alloc(const char *arg)
{
    if (!arg) { printf(" usage: alloc <taille>\n"); return; }
    int taille = atoi(arg);
    char *p = alloc(taille);
    if (p == NULL) {
        printf(" KO alloc(%d) = NULL\n", taille);
        return;
    }
    int id = trouver_slot_libre();
    if (id < 0) {
        printf(" KO plus de slot disponible (max %d)\n", MAX_SLOTS);
        dealloc(p);
        return;
    }
    slots[id] = p;
    slot_size[id] = taille;
    printf(" OK alloc(%d) = %p [ID %d]\n", taille, (void*)p, id);
}

static void cmd_dealloc(const char *arg)
{
    if (!arg) { printf(" usage: dealloc <id>\n"); return; }
    int id = atoi(arg);
    if (id < 0 || id >= MAX_SLOTS || slots[id] == NULL) {
        printf(" KO aucun bloc a l'ID %d\n", id);
        return;
    }
    dealloc(slots[id]);
    printf(" OK dealloc(ID %d -> %p)\n", id, (void*)slots[id]);
    slots[id] = NULL;
    slot_size[id] = 0;
}

static void cmd_write(int id, const char *texte)
{
    if (id < 0 || id >= MAX_SLOTS || slots[id] == NULL) {
        printf(" KO aucun bloc a l'ID %d\n", id);
        return;
    }
    size_t len = strlen(texte);
    if ((int)len + 1 > slot_size[id]) {
        printf(" KO texte trop long (%zu) pour bloc %d (%d o)\n",
        len + 1, id, slot_size[id]);
        return;
    }
    strcpy(slots[id], texte);
    printf(" OK ecrit %zu octets dans le bloc %d\n", len, id);
}

static void cmd_read(const char *arg)
{
    if (!arg) { printf(" usage: read <id>\n"); return; }
    int id = atoi(arg);
    if (id < 0 || id >= MAX_SLOTS || slots[id] == NULL) {
        printf(" KO aucun bloc a l'ID %d\n", id);
        return;
    }
    printf(" [ID %d, %d o @ %p] = \"%s\"\n",
    id, slot_size[id], (void*)slots[id], slots[id]);
}

static void cmd_list(void)
{
    printf(" Pointeurs actifs :\n");
    int actifs = 0;
    for (int i = 0; i < MAX_SLOTS; i++) {
        if (slots[i] != NULL) {
            printf(" [ID %d] %p (%d octets)\n",
            i, (void*)slots[i], slot_size[i]);
            actifs++;
        }
    }
    if (actifs == 0) printf(" (aucun)\n");
}

static void cmd_cleanup(void)
{
    int r = cleanup();
    /* On vide la table de slots (les pointeurs sont devenus invalides) */
    for (int i = 0; i < MAX_SLOTS; i++) {
        slots[i] = NULL;
        slot_size[i] = 0;
    }
    if (r == 0) printf(" OK cleanup() = 0\n");
    else printf(" KO cleanup() = %d\n", r);
}

/* ------------------------------------------------------------------------ */
/* Decoupe la ligne en mots simples pour analyse */
static char *strtrim(char *s)
{
    while (*s && isspace((unsigned char)*s)) s++;
    char *end = s + strlen(s);
    while (end > s && isspace((unsigned char)*(end - 1))) end--;
    *end = '\0';
    return s;
}

/* ------------------------------------------------------------------------ */
int main(void)
{
    char ligne[256];

    afficher_banniere();
    afficher_aide();

    for (;;) {
        printf("libpsr-alloc > ");
        fflush(stdout);

        if (fgets(ligne, sizeof(ligne), stdin) == NULL) {
            printf("\n");
            break;
        }

        char *cmd = strtrim(ligne);
        if (*cmd == '\0') continue;

        /* Extraction du premier mot */
        char *mot = cmd;
        char *arg = strchr(cmd, ' ');
        if (arg) { *arg = '\0'; arg++; while (*arg == ' ') arg++; }

        if (strcmp(mot, "help") == 0 || strcmp(mot, "?") == 0) {
            afficher_aide();
        }
        else if (strcmp(mot, "init") == 0) {
            cmd_init();
        }
        else if (strcmp(mot, "alloc") == 0) {
            cmd_alloc(arg);
        }
        else if (strcmp(mot, "dealloc") == 0 || strcmp(mot, "free") == 0) {
            cmd_dealloc(arg);
        }
        else if (strcmp(mot, "write") == 0) {
            if (!arg) { printf(" usage: write <id> <texte>\n"); continue; }
            char *sep = strchr(arg, ' ');
            if (!sep) { printf(" usage: write <id> <texte>\n"); continue; }
            *sep = '\0';
            int id = atoi(arg);
            const char *texte = sep + 1;
            while (*texte == ' ') texte++;
            cmd_write(id, texte);
        }
        else if (strcmp(mot, "read") == 0) {
            cmd_read(arg);
        }
        else if (strcmp(mot, "state") == 0 || strcmp(mot, "dump") == 0) {
            print_alloc_state();
        }
        else if (strcmp(mot, "list") == 0 || strcmp(mot, "ls") == 0) {
            cmd_list();
        }
        else if (strcmp(mot, "cleanup") == 0) {
            cmd_cleanup();
        }
        else if (strcmp(mot, "quit") == 0 || strcmp(mot, "exit") == 0
        || strcmp(mot, "q") == 0) {
            printf(" Appel de cleanup() avant de quitter...\n");
            (void)cleanup();
            printf(" Au revoir.\n");
            break;
        }
        else {
            printf(" Commande inconnue : '%s' - tape 'help' pour l'aide\n", mot);
        }
    }

    return 0;
}
