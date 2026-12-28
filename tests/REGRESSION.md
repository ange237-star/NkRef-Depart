# Non-régression et tests — Jalon 3 / Jalon 4

Responsable de la branche : NGASSAM ANGE (`feature/alignement-raccourcis`).
Règle respectée : **tous les tests sont écrits en C++ et n'utilisent aucune bibliothèque standard C++** (ni `std::`, ni `<cstdio>`, ni `<cstring>`) : uniquement les bibliothèques du moteur Nkentseu (`NkVector`, `NkString`, `NkImage`, `NkFile`, `NkDirectory`, `NkPath`, `NkPrintfSortie`, `NkSnprintf`, `env::SetEnvVar`, `NkChrono`, `NkRefSerialize`/`NkRefDeserialize`).
Aucun script externe (ni Python, ni script `.cmd` de compilation) n'est utilisé : la compilation et le lancement des tests passent uniquement par **Jenga**, l'outil de build officiel livré avec le moteur.

## Commandes (Jenga)

Depuis la racine du dépôt :

```bat
jenga build --config Debug
jenga test --config Debug
```

Les deux tests sont déclarés comme projets de test officiels dans `NkRef.jenga` (`testsuite()` avec `testownmain()` : `NkRefBoardTests` et `NkRefRecoveryTests`), liés avec `usenkcanvasreseau()` et le toolchain `clang-mingw` du kit, exactement comme NkRef.

- `jenga build --config Debug` construit le programme `NkRef.exe` (`Build/Bin/Debug-Windows/NkRef/NkRef.exe`), dont a besoin le test de récupération.
- `jenga test --config Debug` compile les deux projets de tests (exécutables générés dans `Build/Bin/Debug-Windows/NkRefBoardTests/` et `NkRefRecoveryTests/`), les exécute et affiche `All tests passed` pour chacun. Jenga retourne le code `0` si et seulement si toutes les suites passent.
- Pour construire aussi les exécutables de test avec `jenga build` sans les lancer : `jenga build --config Debug --tests`.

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
