# Décision — copie de secours (jalon 4)

**Problème** : ne pas perdre le travail de l'artiste quand NkRef est fermé brutalement (coupure, plantage, Fin de tâche), sans exiger Ctrl+S.

**Options comparées** :
1. Écrire dans le `.nkref` courant de l'artiste à chaque changement (risque d'écraser sa version enregistrée sans accord, et impossible pour une planche « Sans titre » jamais enregistrée).
2. **Retenue** : écrire une copie séparée au format `.nkref` standard (`recovery.nkref` + petit fichier `recovery.meta` contenant le chemin d'origine éventuel) dans le dossier de données applicatives du moteur (`NkDirectory::GetAppDataDirectory() / "NkRef"`, surchargeable par `NK_REF_RECOVERY_DIR` pour les tests).

**Quand écrire** : toutes les 2 secondes tant que `boardDirty` est vrai (modifications non enregistrées). Cela borne la perte au pire à ~2 secondes de travail tout en évitant de réécrire les fichiers quand rien ne change.

**Comment garantir l'intégrité et retrouver la copie** :
- Écriture atomique : sérialisation complète avec `NkRefSerialize` dans `recovery.tmp`, puis suppression de l'ancien `recovery.nkref` et renommage (`NkFile::Move`). Une coupure pendant l'écriture ne détruit donc pas l'ancienne copie valide.
- Seule une fermeture **normale** traverse la fin de `main()` qui efface la copie (`NkRefRecoveryClear`). Un kill brutal laisse la copie sur le disque ; au démarrage suivant `tryRecoverBoard()` la relit via `NkRefDeserialize` (rejet sûr si fichier corrompu), recharge textures et sources embarquées, restaure `boardPath` (pour que Ctrl+S enregistre au bon endroit) et affiche l'étoile de planche modifiée (`boardDirty = true`).
- La copie n'est pas supprimée immédiatement au rechargement (si NkRef recrasse avant la prochaine sauvegarde périodique, le travail reste récupérable), et Ctrl+S efface aussi la copie devenue inutile.
