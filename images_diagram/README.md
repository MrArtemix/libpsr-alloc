# images_diagram

Diagrammes Mermaid compilés en PNG à partir des fichiers de documentation
`docs/architecture.md`, `docs/diagrams.md` et `docs/advanced.md`.

## Génération

Les images ont été produites avec `mermaid-cli` (mmdc) version 11.12.0 :

```bash
npx -y -p @mermaid-js/mermaid-cli mmdc \
    -i <fichier>.mmd \
    -o <fichier>.png \
    -b white -w 1400
```

Pour régénérer tous les diagrammes depuis la racine du projet :

```bash
cd images_diagram
for f in *.mmd; do
  npx -y -p @mermaid-js/mermaid-cli mmdc -i "$f" -o "${f%.mmd}.png" -b white -w 1400
done
```

## Inventaire

### `docs/architecture.md` — 7 diagrammes

| Fichier | Section | Contenu |
|---|---|---|
| `architecture_01.png` | §1.1 | Schéma bloc de haut niveau |
| `architecture_02.png` | §1.3 | Flux de données (init / alloc / dealloc / cleanup) |
| `architecture_03.png` | §2.1 | C4 Niveau 1 — Contexte système |
| `architecture_04.png` | §2.2 | C4 Niveau 2 — Conteneurs |
| `architecture_05.png` | §2.3 | C4 Niveau 3 — Composants |
| `architecture_06.png` | §3.2 | Propriété des ressources |
| `architecture_07.png` | §4 | Vue de déploiement |

### `docs/diagrams.md` — 9 diagrammes

| Fichier | Section | Contenu |
|---|---|---|
| `diagrams_01.png` | §1.1 | Séquence — chemin nominal alloc + dealloc |
| `diagrams_02.png` | §1.2 | Séquence — détection de double-libération |
| `diagrams_03.png` | §1.3 | Séquence — échec mmap ENOMEM |
| `diagrams_04.png` | §1.4 | Séquence — cascade de coalescing (T-08) |
| `diagrams_05.png` | §2 | Diagramme de classes UML |
| `diagrams_06.png` | §2.2 | Machine à états du module |
| `diagrams_07.png` | §3.1 | Flux de données inter-composants |
| `diagrams_08.png` | §4 | Machine à états du cycle de vie de la page |
| `diagrams_09.png` | §5 | Graphe d'appels |

### `docs/advanced.md` — 2 diagrammes

| Fichier | Section | Contenu |
|---|---|---|
| `advanced_01.png` | §3.2 | Chemins d'évolution (roadmap) |
| `advanced_02.png` | §4.3 | Flux d'échec de `init_alloc` |

## Sources

Les fichiers `.mmd` dans ce dossier sont les blocs Mermaid bruts extraits des
fichiers Markdown, conservés pour permettre une régénération reproductible.

## Total

**18 diagrammes** couvrant l'architecture, les séquences, les classes, les
états, les flux et les chemins d'échec.
