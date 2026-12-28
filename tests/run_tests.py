# -*- coding: utf-8 -*-
"""
Script de non-régression NkRef (un seul script pour tous les tests).

  1. Compile tests/NkRefBoardTests.cpp en binaire CONSOLE avec le compilateur
     de NKCode et les bibliothèques du kit NKCanvasReseau (aucune bibliothèque
     standard dans le code testé : NkVector, NkString, NkPrintfSortie...).
  2. Exécute ce test unitaire (bords droit/bas, 6 alignements, distributions
     H/V, annulation Undo et rétablissement Redo, échelle clavier).
  3. Exécute tests/test_recovery.py (dépôt d'images, alignement, copie de
     secours automatique, kill brutal du processus, réouverture et vérification
     des positions restaurées + absence de fausse récupération).

Depuis la racine du dépôt :
  python tests/run_tests.py
"""

import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NKCODE_TOOLS = Path(os.environ.get("NKCODE_TOOLS", r"C:\Outils\NKCode\tools"))
CLANG = NKCODE_TOOLS / "compilers" / "llvm-mingw" / "bin" / "clang++.exe"
KIT = ROOT / "Kits" / "NKCanvasReseau"
LIBDIR = KIT / "lib" / "Debug-Windows"

# Ordre de lien imposé par NKCanvasReseau.jenga (modules dépendants d'abord).
KIT_MODULES = [
    "NKAudio", "NKCanvas", "NKMedia", "NKGui", "NKWindow", "NKImage", "NKNetwork",
    "NKEvent", "NKStream", "NKFont", "NKTime", "NKFileSystem", "NKLogger", "NKMath",
    "NKThreading", "NKContainers", "NKMemory", "NKCore", "NKGlad", "NKPlatform",
]
SYSTEM_LIBS = [
    "winmm", "ws2_32", "secur32", "crypt32", "user32", "gdi32", "opengl32", "dwmapi",
    "shell32", "comdlg32", "mf", "mfplat", "mfreadwrite", "mfuuid", "uuid", "ole32",
    "shlwapi", "dinput8", "dxguid", "d3d11", "d3d12", "dxgi", "d3dcompiler", "avrt",
]


def main() -> int:
    exe_tests = ROOT / "Build" / "Tests" / "NkRefBoardTests.exe"
    exe_tests.parent.mkdir(parents=True, exist_ok=True)

    cmd = [
        str(CLANG), "-std=c++17", "-stdlib=libc++", "-static",
        "-D_DEBUG", "-DWIN32_LEAN_AND_MEAN", "-D_UNICODE", "-DUNICODE",
        f"-I{ROOT / 'src'}", f"-I{KIT / 'include'}",
        str(ROOT / "tests" / "NkRefBoardTests.cpp"),
    ]
    cmd += [str(LIBDIR / f"{m}.lib") for m in KIT_MODULES]
    cmd.append(str(LIBDIR / "vulkan-1.lib"))
    cmd += [f"-l{s}" for s in SYSTEM_LIBS]
    cmd += ["-o", str(exe_tests)]

    print("=== 1. Compilation du test unitaire (clang NKCode + kit NKCanvasReseau) ===")
    rc = subprocess.run(cmd, cwd=str(ROOT)).returncode
    if rc != 0:
        print(f"[ECHEC] compilation du test unitaire (code {rc})")
        return 1

    print("=== 2. Exécution du test unitaire NkRefBoard ===")
    rc_unit = subprocess.run([str(exe_tests)], cwd=str(ROOT)).returncode

    print("=== 3. Exécution du test de récupération après fermeture brutale ===")
    rc_rec = subprocess.run([sys.executable, str(ROOT / "tests" / "test_recovery.py")], cwd=str(ROOT)).returncode

    print("\n================ BILAN NON-RÉGRESSION ================")
    print(f"Tests unitaires NkRefBoard : {'OK' if rc_unit == 0 else 'ÉCHEC'}")
    print(f"Récupération après crash   : {'OK' if rc_rec == 0 else 'ÉCHEC'}")
    return 0 if (rc_unit == 0 and rc_rec == 0) else 1


if __name__ == "__main__":
    sys.exit(main())
