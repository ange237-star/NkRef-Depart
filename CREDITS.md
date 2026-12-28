# CREDITS.md — déclaration des sources et outils

Conformément aux règles du projet (`projet.pdf`, page 7 : « Tout ce que l'équipe n'a pas fait elle-même (code, image, son, texte, y compris ce qu'un outil a produit) est déclaré dans CREDITS.md, avec sa source. Ce qui est déclaré n'est pas une faute ») :

## Code et bibliothèques du moteur
- **NkRef / Nkentseu / kit NKCanvasReseau** : moteur, fenêtre (`NKWindow`), événements (`NKEvent`), rendu 2D (`NKCanvas`), images (`NKImage`), interface (`NKGui`), fichiers (`NKFileSystem`), mathématiques (`NKMath`), conteneurs et chaînes (`NKContainers`), temps (`NKTime`) — Auteur du moteur : TEUGUIA TADJUIDJE Rodolf Séderis — Rihen Universe. Dépôt de départ : <https://github.com/Rihen-Universe/NkRef-Depart>.

## Assistance à l'écriture (Jalon 4 — NGASSAM ANGE)
- **Outil utilisé** : assistant IA **Kimi** (Kimi Work, Moonshot AI), session du 27 décembre 2026.
- **Éléments produits avec cette assistance, relus et vérifiés par des tests exécutés sur la machine de l'étudiant** :
  - corrections de `GetBounds` et `AlignSelected` dans `src/NkRef/NkRefBoard.h`, ajout de `DistributeVertical`, de la pile `Undo`/`Redo` et de `ReindexIds` ;
  - nouveau module `src/NkRef/NkRefRecovery.h` (copie de secours périodique atomique au format `.nkref` via `NkFile`/`NkDirectory`, récupération au démarrage, suppression à la fermeture propre) et son intégration dans `src/NkRef/main.cpp` (minuteur `NkClock`, raccourcis `Ctrl+Z`/`Ctrl+Y`/`Ctrl+=`/`Ctrl+-`/`Ctrl+Flèches`, presse-papiers interne, hooks d'agent `NK_AGENT_*`) ;
  - `MODE_EMPLOI.md` (10 lignes), `tests/NkRefBoardTests.cpp`, `tests/test_recovery.py`, `tests/run_tests.py` et `tests/REGRESSION.md`.
- Aucune image, police, son ou bibliothèque externe au moteur n'a été ajouté au programme NkRef.
