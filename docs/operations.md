@page operations Guide d'exploitation

@tableofcontents

# 1. Observabilité

## 1.1 Logs

La bibliothèque émet des diagnostics orientés ligne sur `stderr` pour deux
classes d'erreurs d'exécution. Toutes les lignes sont greppables via le
préfixe `[dealloc]`.

| Événement          | Format                                                         |
|--------------------|----------------------------------------------------------------|
| Double-libération  | `[dealloc] ERREUR : double-free détecté sur 0x7f...`           |
| Pointeur inconnu   | `[dealloc] ERREUR : pointeur inconnu 0x7f...`                  |

### Rediriger les diagnostics

```bash
./mon_app 2> erreurs_allocateur.log
./mon_app 2>&1 | grep '^\[dealloc\]'
```

### Intégration avec un logging structuré

La bibliothèque n'émet pas de JSON directement. Les applications en aval
peuvent envelopper l'API publique et émettre des événements structurés :

```c
void mon_dealloc(char *p) {
    dealloc(p);    /* peut écrire sur stderr en cas d'erreur */
    /* Ajouter ici le logging JSON applicatif */
}
```

## 1.2 Introspection

`print_alloc_state()` affiche l'état interne complet sur `stdout`. En
lecture seule, sans appel système autre que `printf`, sans allocation.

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

La ligne **INV-5** fournit une vérification en direct qu'aucune paire de
blocs libres adjacents n'existe — c'est le principal indicateur de santé à
l'exécution.

## 1.3 Métriques de monitoring

Les applications intégrant `libpsr-alloc` devraient instrumenter l'API
publique au point d'appel. Compteurs suggérés :

| Métrique                          | Type     | Emplacement d'incrémentation |
|-----------------------------------|----------|------------------------------|
| `psr_alloc_appels_total`          | compteur | Entrée de `alloc()`          |
| `psr_alloc_echecs_total`          | compteur | Avant retour de `NULL`       |
| `psr_dealloc_appels_total`        | compteur | Entrée de `dealloc()`        |
| `psr_double_free_total`           | compteur | Branche double-free          |
| `psr_pointeur_inconnu_total`      | compteur | Branche pointeur inconnu     |
| `psr_octets_alloues`              | jauge    | Succès `alloc` / `dealloc`   |
| `psr_blocs_libres`                | jauge    | Post-coalesce                |
| `psr_coalesce_fusions_total`      | compteur | Boucle de `coalesce()`       |

### Exemple d'exposition au format Prometheus

```
# HELP psr_alloc_appels_total Nombre d'appels a alloc()
# TYPE psr_alloc_appels_total counter
psr_alloc_appels_total 1527

# HELP psr_octets_alloues Octets actuellement alloues
# TYPE psr_octets_alloues gauge
psr_octets_alloues 192

# HELP psr_double_free_total Evenements double-free detectes
# TYPE psr_double_free_total counter
psr_double_free_total 0
```

## 1.4 Traçage / débogage

| Outil                           | Commande                                         | Ce qu'il attrape                       |
|---------------------------------|--------------------------------------------------|----------------------------------------|
| GDB                             | `gdb ./test_alloc`                               | Crashes, points d'arrêt, traces       |
| Valgrind memcheck               | `valgrind --leak-check=full ./test_alloc`        | Fuites, lectures non initialisées     |
| AddressSanitizer                | `make asan`                                      | Dépassement tas, use-after-free        |
| UndefinedBehaviorSanitizer      | `make asan`                                      | Overflow signé, accès non aligné       |
| `gcc -fanalyzer`                | `make fanalyzer`                                 | Null deref, code mort (statique)       |
| `strace`                        | `strace -e mmap,munmap ./test_alloc`             | Séquence d'appels système              |
| `ltrace`                        | `ltrace -e 'alloc*+dealloc*' ./test_alloc`       | Traçage d'appels de bibliothèque       |

### Session strace de référence

```bash
$ strace -e mmap,munmap ./test_alloc 2>&1 | grep -E 'mmap|munmap'
mmap(NULL, 4096, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0) = 0x7f3a2b1c0000
munmap(0x7f3a2b1c0000, 4096)            = 0
```

Un `mmap` et un `munmap` par session — conformité BNF-03 visible au niveau
des appels système.

---

# 2. Sécurité

## 2.1 Propriétés défensives

| Propriété                      | Mécanisme                                        |
|--------------------------------|--------------------------------------------------|
| Rayon de panne borné           | Unique page de 4 Kio ; défaillance contenable    |
| Métadonnées hors-bande         | Un dépassement utilisateur ne corrompt pas l'état|
| Détection double-libération    | `cur->free == 1` court-circuite avec diagnostic  |
| Rejet pointeur inconnu         | Le parcours valide l'ownership avant action      |
| Sûreté NULL                    | `dealloc(NULL)` est un no-op silencieux          |
| Contrôle d'alignement          | `size % 8 != 0` rejeté à la frontière de l'API   |
| Rollback explicite             | `init_alloc` déroule en cas d'échec métadonnée   |
| Aucune écriture non contrôlée  | Toutes les écritures bornées par `cur->size`     |
| Aucun gestionnaire de signal   | Élimine les interactions non async-signal-safe   |
| Aucun stockage thread-local    | Élimine les vecteurs de corruption TLS           |

## 2.2 Contrôle d'accès

La bibliothèque n'a aucune notion d'authentification ni d'autorisation — il
s'agit d'une primitive mono-processus, mono-utilisateur. Le contrôle
d'accès est délégué à l'application hôte.

Si la bibliothèque est utilisée dans un contexte privilégié :

- S'assurer que la page mmap n'est pas partagée entre frontières de
  privilèges (ce n'est pas le cas, car `MAP_PRIVATE` est utilisé).
- Ne pas exposer les pointeurs retournés par `alloc()` à du code non fiable.
- Envisager une compilation avec
  `-D_FORTIFY_SOURCE=2 -fstack-protector-strong` pour la défense en profondeur.

## 2.3 Attestation sanitizer

Chaque commit est validé contre AddressSanitizer + UBSan. La gate CI échoue
sur toute erreur signalée :

```bash
gcc -fsanitize=address,undefined -g -std=c99 \
    -Wall -Wextra -Wpedantic -Wshadow -Wformat=2 \
    -o test_alloc_asan alloc.c test_alloc.c
./test_alloc_asan
# Doit sortir avec code 0 et aucune ligne ==ERROR==
```

## 2.4 Limites connues

| Limite                 | Atténuation                                          |
|------------------------|------------------------------------------------------|
| Non thread-safe        | Documenté dans l'API ; futur mutex v1.2              |
| Aucune page de garde   | Utiliser ASAN en développement ; futures red-zones   |
| Métadonnées sur tas libc| Un tas libc corrompu se propage ; atténué par ASAN  |
| Aucun octet canary     | Utiliser mprotect OS autour des régions critiques    |

## 2.5 Modèle de menace

| Menace                                        | Dans le périmètre | Atténuation                         |
|-----------------------------------------------|:-----------------:|-------------------------------------|
| Dépassement de tas dans une région utilisateur | Oui              | Métadonnées hors-bande limitent les dégâts |
| Double-libération par un appelant buggé       | Oui              | Détection + diagnostic              |
| Use-after-free                                | Non              | Responsabilité de l'appelant (ASAN) |
| Condition de course inter-threads             | Non              | Mono-thread par conception          |
| Réentrance de gestionnaire de signal          | Non              | Non async-signal-safe               |
| ROP / corruption d'adresse de retour          | Non              | Préoccupation orthogonale (flags compilo) |
| Spectre / exécution spéculative               | Non              | Hors périmètre pour un allocateur user|

## 2.6 Divulgation responsable

Signaler les problèmes de sécurité en privé à `amanvon.atta@uvci.edu.ci`.
Ne pas ouvrir d'issues publiques.

---

# 3. Tests

## 3.1 Philosophie des tests

- **Autosuffisants** — chaque batterie appelle `cleanup()` avant `init_alloc()`
- **Échec rapide** — la première assertion échouée avorte la batterie
- **Déterministes** — aucun aléatoire, aucune dépendance temporelle
- **Traçables** — chaque test renvoie à une exigence CDC (BF / DC / BNF)

## 3.2 Matrice des tests

| ID   | Groupe             | Scénario                                           | Exigence |
|------|--------------------|----------------------------------------------------|----------|
| T-01 | Initialisation     | `init_alloc()` → bloc libre 4096 o                 | BF-01    |
| T-02 | Erreur alloc       | `alloc(7)` non aligné                              | BNF-02   |
| T-03 | Erreur alloc       | `alloc(0)`                                         | BNF-02   |
| T-04 | Erreur alloc       | `alloc(8192)` surdimensionné                       | BF-07    |
| T-05 | Allocations        | `alloc(64)+alloc(128)+alloc(256)`                  | BF-02    |
| T-06 | Intégrité          | memset + dealloc                                   | BF-03    |
| T-07 | Coalescing         | dealloc adjacents                                  | DC-04    |
| T-08 | Coalescing total   | dealloc complet + alloc(4096)                      | DC-04    |
| T-09 | Split              | alloc(8) dans bloc libre 16 o                      | DC-05    |
| T-10 | Remplissage        | 512 × alloc(8)                                     | BF-07    |
| T-11 | Double-free        | dealloc deux fois                                  | BF-08    |
| T-12 | Nettoyage          | `cleanup()` → 0                                    | BF-04    |

## 3.3 Exécution

```bash
make test         # Compilation standard + exécution
make asan         # Build AddressSanitizer + UBSan + exécution
make fanalyzer    # Analyse statique uniquement
make clean        # Supprime les artefacts
```

## 3.4 Couverture

| Dimension                     | Couverture |
|-------------------------------|------------|
| Fonctions publiques           | 5 / 5 (100 %) |
| Chemins d'erreur              | 100 % (T-02..T-04, T-11) |
| Branches critiques            | 100 %      |
| Invariants exercés            | INV-1..6 (indirectement via T-07, T-08, T-09) |
| Couverture sanitizer          | ASAN + UBSan propres |
| Analyse statique              | `gcc -fanalyzer` propre |

## 3.5 Ajout d'un nouveau test

1. Ajouter une fonction `tXX_nom()` statique dans `test_alloc.c`.
2. Commencer par `cleanup()` pour réinitialiser l'état global.
3. Appeler `init_alloc()` et vérifier la mise en place.
4. Piloter le scénario via l'API publique.
5. Vérifier les valeurs attendues avec `FAIL("message")` ou `PASS()`.
6. Enregistrer la fonction dans `main()` entre les appels existants.
7. Mettre à jour la matrice des tests ci-dessus.

---

# 4. Déploiement

## 4.1 Artefact de release

Une release produit une unique archive :

```
psr2102-exercice1-v<MAJEUR>.<MINEUR>.<PATCH>.tar.gz
```

Contenu :

```
psr2102-exercice1/
├── alloc.h
├── alloc.c
├── test_alloc.c
├── demo.c
├── Makefile
├── README.md
├── docs/
│   ├── Doxyfile
│   ├── mainpage.md
│   ├── architecture.md
│   ├── diagrams.md
│   ├── advanced.md
│   ├── operations.md
│   └── visuals.md
└── .gitignore
```

## 4.2 Checklist de release

```bash
# 1. Validation complète
make clean && make test && make asan && make fanalyzer

# 2. Régénération de la documentation
cd docs && doxygen Doxyfile && cd ..

# 3. Tag
git tag -a v1.0.0 -m 'Release 1.0.0'

# 4. Packaging
VERSION=1.0.0
DEST=dist/psr2102-exercice1
mkdir -p ${DEST}
cp alloc.h alloc.c test_alloc.c demo.c Makefile README.md .gitignore ${DEST}/
cp -r docs ${DEST}/
tar -czf dist/psr2102-exercice1-v${VERSION}.tar.gz -C dist psr2102-exercice1/

# 5. Empreinte
shasum -a 256 dist/psr2102-exercice1-v${VERSION}.tar.gz > dist/SHA256SUMS
```

## 4.3 Pipeline CI/CD

### Référence GitHub Actions (`.github/workflows/ci.yml`)

```yaml
name: ci
on:
  push:
    branches: [main, develop]
  pull_request:
    branches: [main]

jobs:
  build-and-test:
    runs-on: ubuntu-22.04
    steps:
      - name: Checkout
        uses: actions/checkout@v4

      - name: Installer la chaine d'outils
        run: sudo apt install -y gcc make doxygen graphviz

      - name: Compiler et tester
        run: make test

      - name: AddressSanitizer
        run: make asan

      - name: Analyse statique
        run: make fanalyzer

      - name: Generer doc Doxygen
        run: cd docs && doxygen Doxyfile

      - name: Uploader artefact doc
        uses: actions/upload-artifact@v4
        with:
          name: doxygen-html
          path: docs/html/

  release:
    needs: build-and-test
    runs-on: ubuntu-22.04
    if: startsWith(github.ref, 'refs/tags/v')
    steps:
      - uses: actions/checkout@v4
      - name: Package
        run: |
          VERSION=${GITHUB_REF#refs/tags/v}
          mkdir -p dist/psr2102-exercice1
          cp alloc.h alloc.c test_alloc.c demo.c Makefile README.md .gitignore dist/psr2102-exercice1/
          cp -r docs dist/psr2102-exercice1/
          tar -czf dist/psr2102-exercice1-v${VERSION}.tar.gz -C dist psr2102-exercice1/
          shasum -a 256 dist/psr2102-exercice1-v${VERSION}.tar.gz > dist/SHA256SUMS
      - name: Uploader release
        uses: softprops/action-gh-release@v2
        with:
          files: |
            dist/psr2102-exercice1-*.tar.gz
            dist/SHA256SUMS
```

## 4.4 Environnements

| Environnement | Usage                 | Flags                               |
|---------------|-----------------------|-------------------------------------|
| `dev`         | Itération locale      | `-g -O0 -Wall -Wextra`              |
| `ci`          | Gates automatisées    | `-g -O0 + ASAN + -fanalyzer`        |
| `release`     | Archives distribuées  | `-O2 -s`                             |

## 4.5 Conteneurisation

Image Docker de référence pour des builds reproductibles :

```dockerfile
FROM ubuntu:22.04 AS build
RUN apt-get update && apt-get install -y --no-install-recommends \
    gcc make ca-certificates && \
    rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY . .
RUN make test && make asan && make fanalyzer

FROM scratch AS artifact
COPY --from=build /src/test_alloc /test_alloc
```

Construire et exécuter :

```bash
docker build -t libpsr-alloc:1.0.0 .
docker run --rm libpsr-alloc:1.0.0 make test
```

---

# 5. Bonnes pratiques

## 5.1 Pour les utilisateurs de la bibliothèque

- **Toujours** vérifier la valeur de retour d'`init_alloc()` avant d'appeler
  `alloc()`.
- **Toujours** tester le `NULL` retourné par `alloc()` avant déréférence.
- **Toujours** appeler `cleanup()` avant la sortie du processus pour
  restituer la page au noyau.
- **Ne jamais** passer un pointeur retourné par `alloc()` à `free()` libc.
- **Ne jamais** passer un pointeur issu de `malloc()` libc à `dealloc()`.
- **Ne jamais** accéder à la mémoire après l'appel à `cleanup()`.
- **Ne jamais** se fier au contenu d'un bloc après `dealloc()`.
- **Arrondir** les tailles au multiple de 8 supérieur avant d'appeler `alloc()`.

## 5.2 Pour les contributeurs

- Maintenir chaque fonction sous 40 lignes quand c'est possible.
- Préférer `static` à une liaison externe si le symbole n'est pas dans l'API.
- Documenter chaque symbole public avec Doxygen.
- Mettre à jour l'analyse INV-1..6 si un chemin de mutation est modifié.
- Ne jamais introduire de nouvelle variable globale ; utiliser des paramètres.
- Exécuter la gate pré-commit complète avant chaque commit.

## 5.3 Pour les relecteurs

- Vérifier que chaque nouveau chemin de code préserve les six invariants.
- Exécuter `make asan` localement sur toute PR touchant `dealloc` ou `coalesce`.
- Rejeter tout changement introduisant un comportement indéfini.
- Rejeter tout changement introduisant une nouvelle dépendance d'exécution.
