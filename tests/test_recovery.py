# -*- coding: utf-8 -*-
"""
Test de récupération après fermeture brutale (jalon 4, NGASSAM ANGE).

Reproduit exactement le scénario de la note du professeur :
  1. on pose 3 images et on les aligne (à gauche) sans jamais appuyer sur Ctrl+S ;
  2. on attend la copie automatique de NkRef ;
  3. on TUE le processus brutalement (équivalent « Fin de tâche » : TerminateProcess) ;
  4. on vérifie que la copie de secours est restée sur le disque ;
  5. on rouvre NkRef : les 3 images reviennent, aux positions alignées avant le crash,
     et Ctrl+S / NK_AGENT_SAVEAS permet de les réenregistrer.
  6. on vérifie qu'une fermeture PROPRE efface la copie de secours (pas de fausse récupération).

Lancement depuis la racine du dépôt :
  python tests/test_recovery.py
"""

import os
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EXE = ROOT / "Build" / "Bin" / "Debug-Windows" / "NkRef" / "NkRef.exe"


def write_png(path: Path, w: int, h: int, rgb: tuple) -> None:
    """Écrit un PNG RGB 8 bits minimal (sans bibliothèque externe)."""
    raw = bytearray()
    for _y in range(h):
        raw.append(0)  # filtre None
        raw.extend(bytes(rgb) * w)

    def chunk(tag: bytes, data: bytes) -> bytes:
        return (
            struct.pack(">I", len(data))
            + tag
            + data
            + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
        )

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(bytes(raw)))
    png += chunk(b"IEND", b"")
    path.write_bytes(png)


def read_nkref_positions(path: Path):
    """Lit les (posX, posY) de chaque item d'un fichier .nkref (format NKRF v1)."""
    data = path.read_bytes()
    if data[:4] != b"NKRF":
        raise AssertionError(f"{path} : mauvais en-tête NKRF")
    version = struct.unpack_from("<I", data, 4)[0]
    if version != 1:
        raise AssertionError(f"version NKRF inattendue : {version}")
    off = 24  # magic(4) + version(4) + 3*f32 vue(12) + 4*u8(4)
    (n_items,) = struct.unpack_from("<I", data, off)
    off += 4
    out = []
    for _ in range(n_items):
        px, py = struct.unpack_from("<ff", data, off)
        tex_w, tex_h = struct.unpack_from("<II", data, off + 24)
        (src_len,) = struct.unpack_from("<I", data, off + 32)
        out.append((px, py, tex_w, tex_h))
        off += 36 + src_len
    return out


def launch(env_extra, log_path: Path):
    env = dict(os.environ)
    env.update(env_extra)
    f = open(log_path, "w", encoding="utf-8")
    proc = subprocess.Popen(
        [str(EXE)],
        cwd=str(ROOT),
        env=env,
        stdout=f,
        stderr=subprocess.STDOUT,
    )
    return proc, f


def main() -> int:
    if not EXE.exists():
        print(f"[ECHEC] exécutable introuvable : {EXE} (lancer jenga build --config Debug)")
        return 1

    tmp = Path(tempfile.mkdtemp(prefix="nkref_j4_test_"))
    rec_dir = tmp / "recovery"
    rec_file = rec_dir / "recovery.nkref"
    try:
        # Trois images de tailles différentes.
        imgs = []
        for i, (w, h, col) in enumerate([(80, 60, (220, 50, 50)), (120, 90, (50, 200, 80)), (60, 140, (60, 90, 220))]):
            p = tmp / f"ref_{i}.png"
            write_png(p, w, h, col)
            imgs.append(p.as_posix())

        drop = f"5:150:200:{imgs[0]};5:420:300:{imgs[1]};5:700:150:{imgs[2]}"
        log1 = tmp / "run1.log"
        log2 = tmp / "run2.log"
        log3 = tmp / "run3.log"

        print("1. Lancement de NkRef : dépôt de 3 images + alignement à gauche (sans Ctrl+S)...")
        proc1, f1 = launch(
            {
                "NK_FENETRE_CACHEE": "1",
                "NK_REF_RECOVERY_DIR": str(rec_dir),
                "NK_REF_AUTOSAVE_SEC": "1",
                "NK_AGENT_DROP": drop,
                "NK_AGENT_SELECTALL": "8",
                "NK_AGENT_ALIGN": "12:left",
            },
            log1,
        )

        # Attendre que la copie AUTOMATIQUE (pas seulement un fichier) soit écrite.
        deadline = time.time() + 20.0
        saved_positions = None
        while time.time() < deadline:
            if proc1.poll() is not None:
                raise AssertionError("NkRef s'est fermé tout seul avant le kill !")
            txt = log1.read_text(encoding="utf-8", errors="ignore") if log1.exists() else ""
            if "copie de secours automatique" in txt and rec_file.exists() and rec_file.stat().st_size > 100:
                time.sleep(0.5)  # laisser finir une éventuelle écriture suivante
                positions = read_nkref_positions(rec_file)
                if len(positions) == 3:
                    saved_positions = positions
                    break
            time.sleep(0.25)

        assert saved_positions is not None, (
            "Aucune copie de secours automatique écrite avant le délai. Journal :\n"
            + (log1.read_text(encoding="utf-8", errors="ignore")[-1500:])
        )
        # Vérifier que l'alignement à gauche a bien été appliqué avant le crash.
        for i, (px, py, tw, th) in enumerate(saved_positions):
            left = px - tw * 0.5
            ref_left = saved_positions[2][0] - saved_positions[2][2] * 0.5  # active = dernier déposé
            assert abs(left - ref_left) < 0.05, f"image {i} non alignée à gauche : left={left} ref={ref_left}"
        print(f"   Copie automatique présente : 3 images alignées à gauche (left={saved_positions[0][0] - saved_positions[0][2]*0.5:.1f}).")

        print("2. Kill brutal du processus (équivalent Fin de tâche)...")
        proc1.kill()  # TerminateProcess sur Windows : aucun code de nettoyage ne s'exécute
        f1.close()
        proc1.wait(timeout=5)
        assert rec_file.exists(), "La copie de secours a disparu après le kill brutal !"

        print("3. Réouverture de NkRef : récupération + enregistrement de preuve...")
        recovered_out = tmp / "recovered.nkref"
        proc2, f2 = launch(
            {
                "NK_FENETRE_CACHEE": "1",
                "NK_REF_RECOVERY_DIR": str(rec_dir),
                "NK_AGENT_SAVEAS": f"25:{recovered_out.as_posix()}",
                "NK_AGENT_EXIT": "40",
            },
            log2,
        )
        rc2 = proc2.wait(timeout=30)
        f2.close()
        txt2 = log2.read_text(encoding="utf-8", errors="ignore")
        assert rc2 == 0, f"Le second lancement a échoué (code {rc2}) :\n{txt2[-1500:]}"
        assert "recuperation apres fermeture inattendue : 3 images" in txt2, (
            "La récupération n'a pas été annoncée au démarrage. Journal :\n" + txt2[-1500:]
        )
        assert recovered_out.exists(), "Le fichier de preuve réenregistré n'existe pas"
        restored = read_nkref_positions(recovered_out)
        assert len(restored) == 3, f"Attendu 3 images restaurées, obtenu {len(restored)}"
        for i, (a, b) in enumerate(zip(saved_positions, restored)):
            assert abs(a[0] - b[0]) < 0.05 and abs(a[1] - b[1]) < 0.05, (
                f"Position de l'image {i} perdue : avant crash {a[:2]} vs après réouverture {b[:2]}"
            )
        print("   SUCCES : les 3 images et leurs positions alignées sont revenues après le crash !")

        print("4. Vérification : fermeture propre = pas de fausse récupération...")
        proc3, f3 = launch(
            {"NK_FENETRE_CACHEE": "1", "NK_REF_RECOVERY_DIR": str(rec_dir), "NK_AGENT_EXIT": "15"},
            log3,
        )
        rc3 = proc3.wait(timeout=20)
        f3.close()
        txt3 = log3.read_text(encoding="utf-8", errors="ignore")
        assert rc3 == 0 and "recuperation apres fermeture inattendue" not in txt3, (
            "Une fausse récupération s'est produite après une fermeture propre !"
        )
        assert not rec_file.exists(), "La copie de secours n'a pas été effacée après fermeture propre"
        print("   SUCCES : fermeture propre propre, aucune fausse récupération.")

        print("\nTOUS LES TESTS DE RECUPERATION SONT PASSES.")
        return 0
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
