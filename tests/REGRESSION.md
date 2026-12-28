# Non-régression et tests — Jalon 3 / Jalon 4

Responsable de la branche : NGASSAM ANGE (`feature/alignement-raccourcis`).
Règle respectée : **tous les tests sont écrits en C++ et n'utilisent aucune bibliothèque standard C++** (ni `std::`, ni `<cstdio>`, ni `<cstring>`) : uniquement les bibliothèques du moteur Nkentseu (`NkVector`, `NkString`, `NkImage`, `NkFile`, `NkDirectory`, `NkPath`, `NkPrintfSortie`, `NkSnprintf`, `env::SetEnvVar`, `NkChrono`, `NkRefSerialize`/`NkRefDeserialize`).
Aucun script Python n'est utilisé pour compiler, lancer ou vérifier les tests.

## Commande unique

Depuis la racine du dépôt :

```bat
C:\Outils\NKCode\tools\jenga.cmd build --config Debug
tests\run_tests.cmd
```

`tests/run_tests.cmd` compile `tests/NkRefBoardTests.cpp` et `tests/NkRefRecoveryTests.cpp` en deux exécutables console (`Build/Tests/*.exe`) avec le compilateur clang de NKCode et les `.lib` du kit `NKCanvasReseau` (dans l'ordre de lien déclaré dans `NKCanvasReseau.jenga`), puis les exécute. Si `NKCODE_TOOLS` n'est pas défini, le script utilise `C:\Outils\NKCode\tools` par défaut. Le script retourne un code de sortie `0` si et seulement si tous les tests passent.

## 1. Tests unitaires du modèle (`tests/NkRefBoardTests.cpp`)

Cibles des corrections signalées dans la note du jalon 3 :

- **`GetBounds` (bord droit et bord bas)** : avant correction, le calcul utilisait `<` au lieu de `>` sur `right` et `bottom`, ce qui donnait des bords faux. Vérifié sur image non tournée (`left=-50`, `right=150`, `top=20`, `bottom=100` pour `pos=(50,60)`, taille `100x40`, échelle `2`) et tournée à 90° (`left=10`, `right=90`, `top=-40`, `bottom=160`).
- **`AlignSelected` (condition d'entrée)** : avant correction, `if (HasSelection()) return false;` faisait échouer l'alignement dès qu'une sélection existait. Désormais `if (!HasSelection()) return false;` : testé sans sélection (retourne `false`, aucune position modifiée) et avec 3 sélections de tailles différentes pour les 6 modes (`Left`, `Right`, `Top`, `Bottom`, `CenterHorizontal`, `CenterVertical`).
- **Distribution** : `DistributeHorizontal` et `DistributeVertical` (nouvelle) gardent les extrêmes fixes et produisent deux écarts égaux (tolérance 0,01).
- **Annulation et rétablissement** : `Undo()` après chaque alignement restitue exactement les positions initiales ; `Redo()` rétablit exactement les positions alignées. `ScaleSelected` (Ctrl+= / Ctrl+-) est également annulable.
- **Bilan exécuté le 2026-12-28 sur la machine de NGASSAM ANGE** : **29 vérifications OK, 0 échec**.

## 2. Test de fermeture brutale et récupération (`tests/NkRefRecoveryTests.cpp`)

Exécutable C++ qui pilote le vrai `Build/Bin/Debug-Windows/NkRef/NkRef.exe` (lancé en processus enfant avec `CreateProcessA`, tué avec `TerminateProcess` — l'équivalent exact de « Fin de tâche » — l'API Windows étant uniquement réservée au lancement/contrôle de processus, comme déjà dans `main.cpp`) :

1. Génération de 3 fichiers PNG de tailles différentes (80×60, 120×90, 60×140) avec `NkImage` (`img.Create` + `img.Save`) dans un dossier temporaire isolé.
2. Lancement avec dépôt aux pixels `(150,200)`, `(420,300)`, `(700,150)` (`NK_AGENT_DROP`), sélection des 3 (`NK_AGENT_SELECTALL`), alignement à gauche (`NK_AGENT_ALIGN="12:left"`). Aucun `Ctrl+S` (`NK_REF_RECOVERY_DIR` isole la copie de secours dans le dossier de test, `NK_REF_AUTOSAVE_SEC=1` accélère l'attente ; 2 s par défaut).
3. Vérification de la copie **automatique** : le test lit `recovery.nkref` avec le vrai désérialiseur du moteur (`NkFile::ReadAllBytes` + `NkRefDeserialize`) et vérifie que les 3 images y sont, toutes alignées au même bord gauche.
4. **Kill brutal du processus 1** (`TerminateProcess`) : vérification que `recovery.nkref` est toujours présent sur disque (aucun nettoyage de fermeture n'a pu s'exécuter).
5. Réouverture de NkRef (processus 2) : récupération automatique au démarrage (`[NkRef] recuperation apres fermeture inattendue : 3 images restaurees depuis la copie de secours`), puis `NK_AGENT_SAVEAS` réenregistre la planche à la frame 25 et `NK_AGENT_EXIT` ferme proprement à la frame 40. Le test relit ce `.nkref` preuve via `NkRefDeserialize` : **3 images, positions récupérées exactement identiques** (tolérance 0,05 px) aux positions alignées avant le crash. La fermeture propre a effacé `recovery.nkref`.
6. Troisième lancement (fermeture normale sans crash) : `after_clean.nkref` contient **0 image** (aucune fausse récupération). Le dossier temporaire est nettoyé à la fin.
- **Bilan exécuté le 2026-12-28** : **10 vérifications OK, 0 échec**.

## 3. Compatibilité du format et non-régression

- Le format `.nkref` (`NkRefFile.h`, format binaire `NKRF` version 1) n'a **pas** été modifié : la copie de secours réutilise `NkRefSerialize` / `NkRefDeserialize`, donc toute ancienne planche s'ouvre toujours et les fichiers de secours sont des `.nkref` standard.
- Raccourcis existants préservés (`Ctrl+S`, `Ctrl+Maj+S`, `Ctrl+O`, `Ctrl+K`, `Ctrl+P`, `X`, `Y`, `G`, `D`, `T`, `PgUp/PgDn`, `Suppr`, `1..0`).
- `Ctrl+C` / `Ctrl+V` améliorés : copie interne de toutes les images sélectionnées et collage fiable même quand le presse-papiers Windows est vide (`Ctrl+Maj+V` conserve l'ancien collage direct du presse-papiers OS).
