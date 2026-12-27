#pragma once
// ============================================================================
// NkRefRecovery.h — copie de secours automatique et récupération après crash.
// ----------------------------------------------------------------------------
// Principe (jalon 4) :
//  - pendant que la planche a des modifications non enregistrées, NkRef écrit
//    tout seul une copie complète au format .nkref dans son dossier de données
//    utilisateur (ou dans NK_REF_RECOVERY_DIR si cette variable est définie,
//    ce qui permet aux tests de ne pas toucher aux fichiers de l'utilisateur) ;
//  - l'écriture passe par un fichier temporaire puis un renommage : une coupure
//    pendant l'écriture ne laisse jamais un faux fichier de secours à moitié vide ;
//  - si NkRef est tué brutalement, les fichiers de secours RESTENT sur le disque
//    (le code de nettoyage de fermeture n'a pas tourné) : à l'ouverture suivante
//    ils sont relus et la planche revient, avec son chemin d'origine s'il existait ;
//  - si NkRef se ferme normalement, la copie de secours est EFFACÉE : on ne
//    propose pas de « récupérer » un travail que l'artiste a déjà enregistré ou
//    choisi de quitter.
// Aucune bibliothèque standard : uniquement NkFile, NkDirectory, NkPath et les
// sérialiseurs du projet.
// ============================================================================

#include "NKFileSystem/NkFile.h"
#include "NKFileSystem/NkDirectory.h"
#include "NKFileSystem/NkPath.h"
#include "NKPlatform/NkEnv.h"
#include "NkRef/NkRefFile.h"

namespace nkref {

	using nkentseu::NkPath;
	using nkentseu::uint8;

	struct NkRefRecoveryPaths {
			NkPath dir;
			NkPath snapshot; ///< la dernière copie complète (recovery.nkref)
			NkPath temp;	 ///< fichier d'écriture en cours (recovery.tmp)
			NkPath meta;	 ///< chemin du .nkref d'origine (vide = planche non sauvée)
	};

	inline NkRefRecoveryPaths NkRefRecoveryGetPaths() {
		NkRefRecoveryPaths p;
		const char *custom = nkentseu::env::GetEnvVar("NK_REF_RECOVERY_DIR");
		if (custom && custom[0])
			p.dir = NkPath(custom);
		else
			p.dir = nkentseu::NkDirectory::GetAppDataDirectory() / "NkRef";
		p.snapshot = p.dir / "recovery.nkref";
		p.temp = p.dir / "recovery.tmp";
		p.meta = p.dir / "recovery.meta";
		return p;
	}

	/// Écrit la copie de secours de façon atomique (tmp -> renommage).
	/// `sources[i]` doit être aligné avec `board.items[i]`.
	inline bool NkRefRecoveryWrite(const NkRefBoard &board, const NkRefView &view, bool darkTheme, bool showGrid,
								   const NkVector<NkVector<uint8>> &sources, const NkString &boardPath) {
		const NkRefRecoveryPaths p = NkRefRecoveryGetPaths();
		nkentseu::NkDirectory::CreateRecursive(p.dir);

		NkVector<NkRefFileImage> imgs;
		for (usize i = 0; i < board.items.Size() && i < sources.Size(); ++i) {
			NkRefFileImage im;
			im.data = sources[i].Data();
			im.size = sources[i].Size();
			imgs.PushBack(im);
		}
		NkVector<uint8> out;
		NkRefSerialize(out, board, imgs.Data(), view, darkTheme, showGrid);
		NkVector<nkentseu::nk_uint8> bytes;
		bytes.Resize(out.Size());
		for (usize i = 0; i < out.Size(); ++i)
			bytes[i] = out[i];

		if (!nkentseu::NkFile::WriteAllBytes(p.temp, bytes))
			return false;
		// Move remplace sur le même volume après suppression de l'ancienne cible ;
		// la nouvelle copie complète existe déjà dans `temp` avant de toucher à l'ancienne.
		nkentseu::NkFile::Delete(p.snapshot);
		if (!nkentseu::NkFile::Move(p.temp, p.snapshot)) {
			nkentseu::NkFile::Delete(p.temp);
			return false;
		}
		nkentseu::NkFile::WriteAllText(p.meta, boardPath);
		return true;
	}

	inline bool NkRefRecoveryExists() {
		const NkRefRecoveryPaths p = NkRefRecoveryGetPaths();
		return nkentseu::NkFile::Exists(p.snapshot);
	}

	/// Lit le chemin du .nkref d'origine associé à la copie (vide s'il n'y en avait pas).
	inline NkString NkRefRecoveryOriginalPath() {
		const NkRefRecoveryPaths p = NkRefRecoveryGetPaths();
		if (!nkentseu::NkFile::Exists(p.meta))
			return NkString();
		return nkentseu::NkFile::ReadAllText(p.meta);
	}

	inline void NkRefRecoveryClear() {
		const NkRefRecoveryPaths p = NkRefRecoveryGetPaths();
		nkentseu::NkFile::Delete(p.snapshot);
		nkentseu::NkFile::Delete(p.temp);
		nkentseu::NkFile::Delete(p.meta);
	}

} // namespace nkref
