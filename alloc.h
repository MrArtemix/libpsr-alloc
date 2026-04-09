/*
 * alloc.h - Gestionnaire de memoire personnalise (PSR2102 Exercice 1)
 *
 * Interface publique : declare le type Block, les constantes et les
 * prototypes des 5 fonctions qui constituent l'allocateur.
 *
 * Auteur  : Equipe projet M1 CIO&BC - UVCI
 * Cours   : PSR2102 - Programmation Systeme & Reseau
 * Annee   : 2025-2026
 */

#ifndef ALLOC_H
#define ALLOC_H

#include <stddef.h>

/* Taille de la page geree par l'allocateur (une page systeme x86-64). */
#define PAGE_SIZE 4096

/* Alignement minimal des allocations : impose par l'ABI x86-64. */
#define ALIGN 8

/*
 * Descripteur d'un bloc de memoire dans la page.
 * Les descripteurs vivent HORS de la page mmap (alloues via malloc libc).
 * Ils sont chaines dans une liste simplement chainee ordonnee par adresse.
 */
typedef struct block {
    char         *start;  /* debut du bloc dans la page           */
    size_t        size;   /* taille en octets (multiple de ALIGN) */
    int           free;   /* 1 = libre, 0 = alloue                */
    struct block *next;   /* bloc suivant, NULL si dernier        */
} Block;

/* Initialise l'allocateur : demande une page de 4 Ko via mmap.
   Retourne 0 en cas de succes, -1 sinon (errno positionne). */
int init_alloc(void);

/* Alloue size octets et retourne un pointeur sur le debut du bloc.
   size doit etre strictement positif et multiple de 8.
   Retourne NULL si la taille est invalide ou s'il n'y a pas assez de place. */
char *alloc(int size);

/* Libere un bloc precedemment alloue par alloc().
   ptr == NULL est ignore silencieusement.
   Les blocs libres adjacents sont fusionnes automatiquement. */
void dealloc(char *ptr);

/* Libere toutes les metadonnees et rend la page au noyau via munmap.
   Retourne 0 en cas de succes, -1 sinon. */
int cleanup(void);

/* Affiche l'etat interne de l'allocateur (utile pour le debogage). */
void print_alloc_state(void);

#endif /* ALLOC_H */
