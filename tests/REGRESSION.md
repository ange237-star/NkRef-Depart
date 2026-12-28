# Non-régression et tests — Jalon 3 / Jalon 4

Responsable de la branche : NGASSAM ANGE (`feature/alignement-raccourcis`).
Règle respectée : le code C++ de NkRef et de ses tests n'utilise **aucune bibliothèque standard C++** (ni `std::`, ni `<cstdio>`, ni `<cstring>`) : uniquement les conteneurs, chaînes, fichiers, chemins, texte et formatage du moteur (`NkVector`, `NkString`, `NkFile`, `NkDirectory`, `NkPath`, `NkPrintfSortie`, `env::GetEnvVar`, `NkChrono`/`NkClock`).

## Commande unique

Depuis la racine du dépôt, après un build Debug :

```text
C:\Outils\NKCode\tools\jenga.cmd build --config Debug
python tests/run_tests.py
```

`tests/run_tests.py` compile `tests/NkRefBoardTests.cpp` en exécutable console avec le clang de NKCode et les `.lib` du kit `NKCanvasReseau` (dans l'ordre de lien du kit), l'exécute, puis lance `tests/test_recovery.py`.

## 1. Tests unitaires du modèle (`tests/NkRefBoardTests.cpp`)

Cibles des corrections signalées dans la note du jalon 3 :

- **`GetBounds` (bord droit et bord bas)** : avant correction, les tests utilisaient `<` au lieu de `>` sur `right` et `bottom`, ce qui donnait des bords faux (bornes maximales incorrectes). Vérifié sur image non tournée (`left=-50`, `right=150`, `top=20`, `bottom=100` pour `pos=(50,60)`, taille `100x40`, échelle `2`) et tournée à 90° (`left=10`, `right=90`, `top=-40`, `bottom=160`).
- **`AlignSelected` (condition d'entrée)** : avant correction, `if (HasSelection()) return false;` faisait échouer l'alignement dès qu'une sélection existait. Désormais `if (!HasSelection()) return false;` : testé sans sélection (retourne `false`, aucune position modifiée) et avec 3 sélections de tailles différentes pour les 6 modes (`Left`, `Right`, `Top`, `Bottom`, `CenterHorizontal`, `CenterVertical`).
- **Distribution** : `DistributeHorizontal` et `DistributeVertical` (nouvelle) gardent les extrêmes fixes et produisent deux écarts égaux (tolérance 0,01). `DistributeHorizontal` sur moins de 3 images ou déjà régulière ne remplit pas inutilement la pile d'annulation.
- **Annulation et rétablissement** : `Undo()` après chaque alignement restitue exactement les positions initiales ; `Redo()` rétablit exactement les positions alignées. `ScaleSelected` (Ctrl+= / Ctrl+-) est également annulable.
- **Bilan exécuté le 2026-12-28 sur la machine de NGASSAM ANGE** : **29 vérifications OK, 0 échec**.

## 2. Test de fermeture brutale et récupération (`tests/test_recovery.py`)

Scénario réel sur `Build/Bin/Debug-Windows/NkRef/NkRef.exe` (fenêtre cachée, hooks d'agent passant par les mêmes méthodes du modèle que le clavier) :

1. Génération de 3 fichiers PNG de tailles différentes (80×60, 120×90, 60×140).
2. Dépôt aux pixels `(150,200)`, `(420,300)`, `(700,150)` (`NK_AGENT_DROP`), sélection des 3 (`NK_AGENT_SELECTALL`), alignement à gauche (`NK_AGENT_ALIGN="12:left"`). Aucun `Ctrl+S`.
3. Attente de l'écriture **automatique** de la copie de secours (`NK_REF_AUTOSAVE_SEC=1` pour accélérer ; 2 s par défaut). Lecture du `.nkref` de secours : 3 images, toutes à même bord gauche (`left=30.0`).
4. **Kill brutal du processus** (`proc.kill()` → `TerminateProcess` sous Windows, équivalent à « Fin de tâche »). Vérification que `recovery.nkref` est toujours présent sur disque (le nettoyage de fermeture n'a pas pu s'exécuter).
5. Réouverture de NkRef : la sortie contient `[NkRef] recuperation apres fermeture inattendue : 3 images restaurees depuis la copie de secours`. `NK_AGENT_SAVEAS` réenregistre la planche : les 3 positions restaurées correspondent exactement aux positions avant le crash.
6. Fermeture propre suivante (`NK_AGENT_EXIT`) : aucune fausse récupération et suppression de la copie de secours.

**Bilan exécuté : TOUS LES TESTS DE RECUPERATION SONT PASSES.**

## 3. Compatibilité du format et non-régression

- Le format `.nkref` (`NkRefFile.h`, format binaire `NKRF` version 1) n'a **pas** été modifié : la copie de secours réutilise `NkRefSerialize` / `NkRefDeserialize`, donc toute ancienne planche s'ouvre toujours et les fichiers de secours sont des `.nkref` standard.
- Raccourcis existants préservés (`Ctrl+S`, `Ctrl+Maj+S`, `Ctrl+O`, `Ctrl+K`, `Ctrl+P`, `X`, `Y`, `G`, `D`, `T`, `PgUp/PgDn`, `Suppr`, `1..0`).
- `Ctrl+C` / `Ctrl+V` améliorés : copie interne de toutes les images sélectionnées et collage fiable même quand le presse-papiers Windows est vide (`Ctrl+Maj+V` conserve l'ancien collage direct du presse-papiers OS).
