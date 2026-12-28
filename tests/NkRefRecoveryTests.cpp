// ============================================================================
// NkRefRecoveryTests.cpp — test de fermeture brutale et récupération (jalon 4).
// Écrit en C++ SANS bibliothèque standard : uniquement les bibliothèques du
// moteur Nkentseu (NkImage, NkFile, NkDirectory, NkPath, NkString, NkVector,
// NkRefSerialize/NkRefDeserialize, env::SetEnvVar, NkChrono, NkPrintfSortie).
// Seule l'API système Windows sert à lancer le processus enfant (CreateProcessA)
// et à le tuer brutalement (TerminateProcess = « Fin de tâche » du Gestionnaire
// des tâches), comme main.cpp utilise déjà <windows.h> pour l'OS.
//
// Scénario testé (celui demandé dans la note du jalon 4) :
//   1. poser 3 images, les aligner à gauche, ne PAS appuyer sur Ctrl+S ;
//   2. attendre que la copie de secours automatique soit écrite ;
//   3. tuer NkRef brutalement ; vérifier que la copie est restée sur disque ;
//   4. rouvrir NkRef : les 3 images reviennent aux positions alignées exactes
//      et peuvent être réenregistrées (preuve écrite dans un .nkref) ;
//   5. une fermeture PROPRE ne laisse pas de fausse récupération.
//
// À lancer depuis la racine du dépôt (working directory = racine NkRef).
// ============================================================================

#include <windows.h>

#include "NKImage/NKImage.h"
#include "NKFileSystem/NkFile.h"
#include "NKFileSystem/NkDirectory.h"
#include "NKFileSystem/NkPath.h"
#include "NKPlatform/NkEnv.h"
#include "NKTime/NkChrono.h"
#include "NKCore/Text/NkSnprintf.h"
#include "NKCore/Text/NkSortie.h"

#include "NkRef/NkRefBoard.h"
#include "NkRef/NkRefView.h"
#include "NkRef/NkRefFile.h"

using namespace nkentseu;
using namespace nkref;

namespace {
	int g_failures = 0;

	float32 AbsF(float32 v) { return v < 0.0f ? -v : v; }

	void Check(bool ok, const char *label) {
		if (ok)
			NkPrintfSortie("[OK] %s\n", label);
		else {
			++g_failures;
			NkPrintfSortie("[ECHEC] %s\n", label);
		}
		NkFflush(NkFlux::Sortie);
	}

	// Windows accepte les '\' dans CreateProcessA (conversion sans libc).
	void ToWinPath(const NkString &in, char *out, usize cap) {
		const char *src = in.CStr();
		usize i = 0;
		for (; src[i] && i + 1 < cap; ++i)
			out[i] = (src[i] == '/') ? '\\' : src[i];
		out[i] = '\0';
	}

	bool StartChild(const NkString &exeNative, const NkString &cwdNative, PROCESS_INFORMATION &pi) {
		STARTUPINFOA si = {};
		si.cb = sizeof(si);
		pi = {};
		char cmdLine[1024];
		NkSnprintf(cmdLine, sizeof(cmdLine), "\"%s\"", exeNative.CStr());
		return CreateProcessA(exeNative.CStr(), cmdLine, nullptr, nullptr, FALSE, 0, nullptr, cwdNative.CStr(), &si, &pi) != 0;
	}

	// Lit un .nkref avec le VRAI désérialiseur du moteur (pas de lecture ad-hoc).
	bool ReadBoardPositions(const NkString &path, NkVector<NkVec2f> &outPos, float32 outLefts[3]) {
		NkVector<nk_uint8> bytes = NkFile::ReadAllBytes(path.CStr());
		if (bytes.Empty())
			return false;
		NkVector<NkRefLoadedItem> items;
		NkVector<NkRefStroke> strokes;
		NkRefView view;
		bool dark = true, grid = true;
		if (!NkRefDeserialize(bytes.Data(), (usize)bytes.Size(), items, strokes, view, dark, grid))
			return false;
		if (items.Size() != 3)
			return false;
		outPos.Clear();
		for (usize i = 0; i < items.Size(); ++i) {
			outPos.PushBack(items[i].item.pos);
			float32 l, r, t, b;
			NkRefBoard::GetBounds(items[i].item, l, r, t, b);
			if (outLefts)
				outLefts[i] = l;
		}
		return true;
	}
} // namespace

int main() {
	NkPrintfSortie("=== Test C++ de recuperation apres fermeture brutale ===\n");
	NkFflush(NkFlux::Sortie);

	const NkPath rootDir = NkDirectory::GetCurrentDirectory();
	const NkPath exePath = rootDir / "Build/Bin/Debug-Windows/NkRef/NkRef.exe";
	if (!NkFile::Exists(exePath)) {
		NkPrintfSortie("[ECHEC] NkRef.exe introuvable (lancer jenga build --config Debug avant).\n");
		return 1;
	}

	// Dossier de test isolé : ne touche jamais aux vrais fichiers de l'utilisateur.
	const NkPath tmpRoot = NkDirectory::GetTempDirectory() / "NkRefTestCrashJ4";
	NkDirectory::Delete(tmpRoot, true);
	NkDirectory::CreateRecursive(tmpRoot);
	const NkPath recDir = tmpRoot / "recovery";
	const NkPath recFile = recDir / "recovery.nkref";
	const NkPath proofFile = tmpRoot / "recovered.nkref";

	// 1. Créer 3 PNG différents avec NkImage (moteur, aucune écriture manuelle de format).
	const uint32 ws[3] = {80, 120, 60}, hs[3] = {60, 90, 140};
	const math::NkColor cols[3] = {
		math::NkColor(220, 50, 50, 255), math::NkColor(50, 200, 80, 255), math::NkColor(60, 90, 220, 255)
	};
	NkString paths[3];
	bool pngOk = true;
	for (int i = 0; i < 3; ++i) {
		char nb[16];
		NkSnprintf(nb, sizeof(nb), "ref_%d.png", i);
		const NkString name(nb);
		const NkPath p = tmpRoot / name.CStr();
		NkImage img;
		bool ok = img.Create(ws[i], hs[i], cols[i], 4) && img.Save(p.CStr(), 90) && NkFile::Exists(p);
		pngOk = pngOk && ok;
		paths[i] = p.ToString();
	}
	Check(pngOk, "Creation de 3 images PNG avec NkImage");

	// 2. Lancer NkRef avec dépôt + sélection + alignement à gauche, SANS Ctrl+S.
	const NkString recDirStr = recDir.ToString();
	env::SetEnvVar("NK_FENETRE_CACHEE", "1");
	env::SetEnvVar("NK_REF_RECOVERY_DIR", recDirStr.CStr());
	env::SetEnvVar("NK_REF_AUTOSAVE_SEC", "1"); // 1 s pour le test (2 s par défaut)
	NkString dropArg = "5:150:200:";
	dropArg += paths[0];
	dropArg += ";5:420:300:";
	dropArg += paths[1];
	dropArg += ";5:700:150:";
	dropArg += paths[2];
	env::SetEnvVar("NK_AGENT_DROP", dropArg.CStr());
	env::SetEnvVar("NK_AGENT_SELECTALL", "8");
	env::SetEnvVar("NK_AGENT_ALIGN", "12:left");
	env::UnsetEnvVar("NK_AGENT_EXIT");
	env::UnsetEnvVar("NK_AGENT_SAVEAS");

	char exeNative[1024], cwdNative[1024];
	ToWinPath(exePath.ToString(), exeNative, sizeof(exeNative));
	ToWinPath(rootDir.ToString(), cwdNative, sizeof(cwdNative));

	PROCESS_INFORMATION pi1;
	Check(StartChild(NkString(exeNative), NkString(cwdNative), pi1), "Lancement de NkRef (processus 1)");

	// Attendre la copie automatique contenant les 3 images ALIGNÉES à gauche.
	NkVector<NkVec2f> savedPos;
	float32 savedLefts[3] = {0, 0, 0};
	bool autoSaved = false;
	for (int iter = 0; iter < 80 && !autoSaved; ++iter) {
		NkChrono::Sleep((int64)250); // 250 ms
		DWORD exitCode = 0;
		GetExitCodeProcess(pi1.hProcess, &exitCode);
		if (exitCode != STILL_ACTIVE)
			break;
		if (ReadBoardPositions(recFile.ToString(), savedPos, savedLefts)) {
			if (AbsF(savedLefts[0] - savedLefts[2]) < 0.05f && AbsF(savedLefts[1] - savedLefts[2]) < 0.05f)
				autoSaved = true;
		}
	}
	Check(autoSaved, "Copie de secours AUTOMATIQUE ecrite avec les 3 images alignees a gauche (sans Ctrl+S)");

	// 3. Fin de tâche : TerminateProcess ne laisse aucun code de nettoyage s'exécuter.
	TerminateProcess(pi1.hProcess, 1u);
	WaitForSingleObject(pi1.hProcess, 5000);
	CloseHandle(pi1.hThread);
	CloseHandle(pi1.hProcess);
	Check(NkFile::Exists(recFile), "Apres kill brutal, la copie de secours est toujours sur le disque");

	// 4. Réouvrir NkRef : récupération automatique au démarrage, puis réenregistrement preuve.
	env::UnsetEnvVar("NK_AGENT_DROP");
	env::UnsetEnvVar("NK_AGENT_SELECTALL");
	env::UnsetEnvVar("NK_AGENT_ALIGN");
	env::SetEnvVar("NK_REF_AUTOSAVE_SEC", "5");
	const NkString proofStr = proofFile.ToString();
	NkString saveAsArg = "25:";
	saveAsArg += proofStr;
	env::SetEnvVar("NK_AGENT_SAVEAS", saveAsArg.CStr());
	env::SetEnvVar("NK_AGENT_EXIT", "40");

	PROCESS_INFORMATION pi2;
	const bool started2 = StartChild(NkString(exeNative), NkString(cwdNative), pi2);
	Check(started2, "Reouverture de NkRef apres le crash (processus 2)");
	if (started2) {
		WaitForSingleObject(pi2.hProcess, 30000);
		DWORD code2 = 1;
		GetExitCodeProcess(pi2.hProcess, &code2);
		CloseHandle(pi2.hThread);
		CloseHandle(pi2.hProcess);
		Check(code2 == 0, "Le processus 2 s'est termine normalement (fermeture propre)");

		NkVector<NkVec2f> restoredPos;
		const bool readBack = ReadBoardPositions(proofFile.ToString(), restoredPos, nullptr);
		Check(readBack, "Planche récupérée réenregistrée et relue : 3 images présentes");
		bool samePos = readBack && restoredPos.Size() == savedPos.Size();
		if (samePos) {
			for (usize i = 0; i < savedPos.Size(); ++i)
				if (AbsF(restoredPos[i].x - savedPos[i].x) > 0.05f || AbsF(restoredPos[i].y - savedPos[i].y) > 0.05f)
					samePos = false;
		}
		Check(samePos, "Positions récupérées EXACTEMENT identiques aux positions alignées avant le crash");
		Check(!NkFile::Exists(recFile), "Copie de secours effacee apres la fermeture propre");
	}

	// 5. Preuve qu'il n'y a pas de fausse récupération au lancement suivant : on vérifie
	//    qu'avec NK_AGENT_SAVEAS on enregistre une planche VIDE (0 image) car rien à récupérer.
	if (started2) {
		const NkPath emptyProof = tmpRoot / "after_clean.nkref";
		NkString sArg = "15:";
		sArg += emptyProof.ToString();
		env::SetEnvVar("NK_AGENT_SAVEAS", sArg.CStr());
		env::SetEnvVar("NK_AGENT_EXIT", "30");
		PROCESS_INFORMATION pi3;
		if (StartChild(NkString(exeNative), NkString(cwdNative), pi3)) {
			WaitForSingleObject(pi3.hProcess, 20000);
			CloseHandle(pi3.hThread);
			CloseHandle(pi3.hProcess);
			NkVector<nk_uint8> bytes = NkFile::ReadAllBytes(emptyProof.CStr());
			// En-tête NKRF v1 : nombre d'items = u32 à l'octet 24.
			uint32 nItems = 0xFFFFFFFFu;
			if (bytes.Size() >= 28)
				nItems = (uint32)bytes[24] | ((uint32)bytes[25] << 8) | ((uint32)bytes[26] << 16) | ((uint32)bytes[27] << 24);
			Check(nItems == 0u, "Lancement suivant : planche vide (aucune fausse recuperation)");
		}
	}

	// Nettoyage des variables d'environnement du test et des fichiers temporaires.
	env::UnsetEnvVar("NK_FENETRE_CACHEE");
	env::UnsetEnvVar("NK_REF_RECOVERY_DIR");
	env::UnsetEnvVar("NK_REF_AUTOSAVE_SEC");
	env::UnsetEnvVar("NK_AGENT_DROP");
	env::UnsetEnvVar("NK_AGENT_SELECTALL");
	env::UnsetEnvVar("NK_AGENT_ALIGN");
	env::UnsetEnvVar("NK_AGENT_SAVEAS");
	env::UnsetEnvVar("NK_AGENT_EXIT");
	NkDirectory::Delete(tmpRoot, true);

	NkPrintfSortie("\nBilan recuperation C++ : %d echec(s).\n", g_failures);
	NkFflush(NkFlux::Sortie);
	return g_failures == 0 ? 0 : 1;
}
