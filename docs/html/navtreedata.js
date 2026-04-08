/*
 @licstart  The following is the entire license notice for the JavaScript code in this file.

 The MIT License (MIT)

 Copyright (C) 1997-2020 by Dimitri van Heesch

 Permission is hereby granted, free of charge, to any person obtaining a copy of this software
 and associated documentation files (the "Software"), to deal in the Software without restriction,
 including without limitation the rights to use, copy, modify, merge, publish, distribute,
 sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all copies or
 substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING
 BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM,
 DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

 @licend  The above is the entire license notice for the JavaScript code in this file
*/
var NAVTREE =
[
  [ "libpsr-alloc", "index.html", [
    [ "libpsr-alloc — Référence technique", "index.html", "index" ],
    [ "Architecture", "architecture.html", [
      [ "1. Architecture du système", "architecture.html#autotoc_md47", [
        [ "1.1 Schéma bloc de haut niveau", "architecture.html#autotoc_md48", null ],
        [ "1.2 Composants", "architecture.html#autotoc_md49", null ],
        [ "1.3 Flux de données", "architecture.html#autotoc_md50", null ]
      ] ],
      [ "2. Vues du modèle C4", "architecture.html#autotoc_md52", [
        [ "2.1 C4 Niveau 1 — Contexte système", "architecture.html#autotoc_md53", null ],
        [ "2.2 C4 Niveau 2 — Conteneurs", "architecture.html#autotoc_md54", null ],
        [ "2.3 C4 Niveau 3 — Composants", "architecture.html#autotoc_md55", null ]
      ] ],
      [ "3. Interactions des modules", "architecture.html#autotoc_md57", [
        [ "3.1 Invariants à la frontière du module", "architecture.html#autotoc_md58", null ],
        [ "3.2 Propriété des ressources", "architecture.html#autotoc_md59", null ],
        [ "3.3 Frontière d'isolation", "architecture.html#autotoc_md60", null ]
      ] ],
      [ "4. Vue de déploiement", "architecture.html#autotoc_md62", null ]
    ] ],
    [ "Diagrammes techniques", "diagrams.html", [
      [ "1. Diagrammes de séquence", "diagrams.html#autotoc_md63", [
        [ "1.1 Chemin nominal — alloc + dealloc", "diagrams.html#autotoc_md64", null ],
        [ "1.2 Chemin d'erreur — détection de double-libération", "diagrams.html#autotoc_md65", null ],
        [ "1.3 Chemin d'échec — mmap ENOMEM", "diagrams.html#autotoc_md66", null ],
        [ "1.4 Cascade de coalescing (T-08)", "diagrams.html#autotoc_md67", null ]
      ] ],
      [ "2. Diagramme de classes / structures de données", "diagrams.html#autotoc_md69", [
        [ "2.1 Sémantique des champs de Block", "diagrams.html#autotoc_md70", null ],
        [ "2.2 État du module", "diagrams.html#autotoc_md71", null ]
      ] ],
      [ "3. Diagramme de flux de données", "diagrams.html#autotoc_md73", [
        [ "3.1 Flux de données inter-composants", "diagrams.html#autotoc_md74", null ],
        [ "3.2 Disposition mémoire (vue octet)", "diagrams.html#autotoc_md75", null ]
      ] ],
      [ "4. Machine à états — cycle de vie de la page", "diagrams.html#autotoc_md77", null ],
      [ "5. Graphe d'appels", "diagrams.html#autotoc_md79", null ]
    ] ],
    [ "Conception avancée", "advanced.html", [
      [ "1. Décisions de conception", "advanced.html#autotoc_md80", [
        [ "1.1 DC-01 — Métadonnées hors-bande", "advanced.html#autotoc_md81", null ],
        [ "1.2 DC-02 — Heuristique First-Fit", "advanced.html#autotoc_md82", null ],
        [ "1.3 DC-03 — Alignement 8 octets", "advanced.html#autotoc_md83", null ],
        [ "1.4 DC-04 — Coalescing immédiat", "advanced.html#autotoc_md84", null ],
        [ "1.5 DC-05 — Seuil de split = ALIGN", "advanced.html#autotoc_md85", null ]
      ] ],
      [ "2. Compromis (trade-offs)", "advanced.html#autotoc_md87", [
        [ "2.1 Simplicité vs. performance", "advanced.html#autotoc_md88", null ],
        [ "2.2 Correction vs. débit", "advanced.html#autotoc_md89", null ],
        [ "2.3 Flexibilité vs. déterminisme", "advanced.html#autotoc_md90", null ]
      ] ],
      [ "3. Stratégie de scalabilité", "advanced.html#autotoc_md92", [
        [ "3.1 Limites actuelles", "advanced.html#autotoc_md93", null ],
        [ "3.2 Chemins d'évolution", "advanced.html#autotoc_md94", [
          [ "3.2.1 Extension multi-pages (v1.1)", "advanced.html#autotoc_md95", null ],
          [ "3.2.2 Thread-safety (v1.2)", "advanced.html#autotoc_md96", null ],
          [ "3.2.3 Flag best-fit (v1.3)", "advanced.html#autotoc_md97", null ],
          [ "3.2.4 ARM64 (v1.4)", "advanced.html#autotoc_md98", null ]
        ] ]
      ] ],
      [ "4. Gestion des échecs", "advanced.html#autotoc_md100", [
        [ "4.1 Taxonomie des échecs", "advanced.html#autotoc_md101", null ],
        [ "4.2 Exemple de rollback — init_alloc", "advanced.html#autotoc_md102", null ],
        [ "4.3 Diagramme de flux d'échec", "advanced.html#autotoc_md103", null ],
        [ "4.4 Surface de diagnostic", "advanced.html#autotoc_md104", null ],
        [ "4.5 Invariants sous échec", "advanced.html#autotoc_md105", null ]
      ] ]
    ] ],
    [ "Guide d'exploitation", "operations.html", [
      [ "1. Observabilité", "operations.html#autotoc_md106", [
        [ "1.1 Logs", "operations.html#autotoc_md107", [
          [ "Rediriger les diagnostics", "operations.html#autotoc_md108", null ],
          [ "Intégration avec un logging structuré", "operations.html#autotoc_md109", null ]
        ] ],
        [ "1.2 Introspection", "operations.html#autotoc_md110", null ],
        [ "1.3 Métriques de monitoring", "operations.html#autotoc_md111", [
          [ "Exemple d'exposition au format Prometheus", "operations.html#autotoc_md112", null ]
        ] ],
        [ "1.4 Traçage / débogage", "operations.html#autotoc_md113", [
          [ "Session strace de référence", "operations.html#autotoc_md114", null ]
        ] ]
      ] ],
      [ "2. Sécurité", "operations.html#autotoc_md116", [
        [ "2.1 Propriétés défensives", "operations.html#autotoc_md117", null ],
        [ "2.2 Contrôle d'accès", "operations.html#autotoc_md118", null ],
        [ "2.3 Attestation sanitizer", "operations.html#autotoc_md119", null ],
        [ "2.4 Limites connues", "operations.html#autotoc_md120", null ],
        [ "2.5 Modèle de menace", "operations.html#autotoc_md121", null ],
        [ "2.6 Divulgation responsable", "operations.html#autotoc_md122", null ]
      ] ],
      [ "3. Tests", "operations.html#autotoc_md124", [
        [ "3.1 Philosophie des tests", "operations.html#autotoc_md125", null ],
        [ "3.2 Matrice des tests", "operations.html#autotoc_md126", null ],
        [ "3.3 Exécution", "operations.html#autotoc_md127", null ],
        [ "3.4 Couverture", "operations.html#autotoc_md128", null ],
        [ "3.5 Ajout d'un nouveau test", "operations.html#autotoc_md129", null ]
      ] ],
      [ "4. Déploiement", "operations.html#autotoc_md131", [
        [ "4.1 Artefact de release", "operations.html#autotoc_md132", null ],
        [ "4.2 Checklist de release", "operations.html#autotoc_md133", null ],
        [ "4.3 Pipeline CI/CD", "operations.html#autotoc_md134", [
          [ "Référence GitHub Actions (<span class=\"tt\">.github/workflows/ci.yml</span>)", "operations.html#autotoc_md135", null ]
        ] ],
        [ "4.4 Environnements", "operations.html#autotoc_md136", null ],
        [ "4.5 Conteneurisation", "operations.html#autotoc_md137", null ]
      ] ],
      [ "5. Bonnes pratiques", "operations.html#autotoc_md139", [
        [ "5.1 Pour les utilisateurs de la bibliothèque", "operations.html#autotoc_md140", null ],
        [ "5.2 Pour les contributeurs", "operations.html#autotoc_md141", null ],
        [ "5.3 Pour les relecteurs", "operations.html#autotoc_md142", null ]
      ] ]
    ] ],
    [ "Ressources visuelles", "visuals.html", [
      [ "1. Sorties console", "visuals.html#autotoc_md143", [
        [ "1.1 Suite de tests — tout vert", "visuals.html#autotoc_md144", null ],
        [ "1.2 <span class=\"tt\">print_alloc_state()</span> — scénario à trois blocs", "visuals.html#autotoc_md145", null ],
        [ "1.3 Diagnostic de double-libération", "visuals.html#autotoc_md146", null ],
        [ "1.4 Trace des appels système (<span class=\"tt\">strace</span>)", "visuals.html#autotoc_md147", null ],
        [ "1.5 AddressSanitizer — sortie propre", "visuals.html#autotoc_md148", null ]
      ] ],
      [ "2. Vues de tableau de bord simulées", "visuals.html#autotoc_md150", [
        [ "2.1 État du pipeline CI", "visuals.html#autotoc_md151", null ],
        [ "2.2 Tableau de bord métriques (style Prometheus simulé)", "visuals.html#autotoc_md152", null ],
        [ "2.3 Carte de chaleur de couverture (simulée)", "visuals.html#autotoc_md153", null ],
        [ "2.4 Visualisation de la disposition mémoire", "visuals.html#autotoc_md154", null ],
        [ "2.5 Visualisation de la fragmentation", "visuals.html#autotoc_md155", [
          [ "Avant coalescing (INV-5 violé)", "visuals.html#autotoc_md156", null ],
          [ "Après coalescing immédiat (INV-5 restauré)", "visuals.html#autotoc_md157", null ]
        ] ]
      ] ],
      [ "3. Palette de couleurs (identité UVCI)", "visuals.html#autotoc_md159", [
        [ "3.1 Accessibilité", "visuals.html#autotoc_md160", null ]
      ] ],
      [ "4. Captures de référence (descriptives)", "visuals.html#autotoc_md162", null ]
    ] ],
    [ "Structures de données", "annotated.html", [
      [ "Structures de données", "annotated.html", "annotated_dup" ],
      [ "Index des structures de données", "classes.html", null ],
      [ "Champs de donnée", "functions.html", [
        [ "Tout", "functions.html", null ],
        [ "Variables", "functions_vars.html", null ]
      ] ]
    ] ],
    [ "Fichiers", "files.html", [
      [ "Liste des fichiers", "files.html", "files_dup" ],
      [ "Variables globale", "globals.html", [
        [ "Tout", "globals.html", null ],
        [ "Fonctions", "globals_func.html", null ],
        [ "Variables", "globals_vars.html", null ],
        [ "Définitions de type", "globals_type.html", null ],
        [ "Macros", "globals_defs.html", null ]
      ] ]
    ] ]
  ] ]
];

var NAVTREEINDEX =
[
"advanced.html"
];

var SYNCONMSG = 'cliquez pour désactiver la synchronisation du panel';
var SYNCOFFMSG = 'cliquez pour activer la synchronisation du panel';
var LISTOFALLMEMBERS = 'Liste de tous les membres';