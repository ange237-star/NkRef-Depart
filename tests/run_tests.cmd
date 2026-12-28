@echo off
REM ==========================================================================
REM run_tests.cmd - compile et execute TOUS les tests de NkRef en C++ moteur.
REM Aucun Python, aucune bibliotheque standard C++ dans le code des tests :
REM uniquement les bibliotheques du moteur Nkentseu (Kits/NKCanvasReseau).
REM
REM Usage (depuis la racine du depot ou n'importe ou) : tests\run_tests.cmd
REM Prerequis : avoir compile NkRef en Debug (jenga build --config Debug)
REM             pour le test de fermeture brutale (NkRefRecoveryTests).
REM ==========================================================================
setlocal enabledelayedexpansion
cd /d "%~dp0\.."

if not defined NKCODE_TOOLS set "NKCODE_TOOLS=C:\Outils\NKCode\tools"
set "CLANG=%NKCODE_TOOLS%\compilers\llvm-mingw\bin\clang++.exe"
set "LIBDIR=Kits\NKCanvasReseau\lib\Debug-Windows"

if not exist "%CLANG%" (
    echo [ECHEC] Compilateur introuvable : %CLANG%
    echo Definissez NKCODE_TOOLS vers le dossier tools de NKCode.
    exit /b 1
)

if not exist Build\Tests mkdir Build\Tests

set "FLAGS=-std=c++17 -stdlib=libc++ -static -D_DEBUG -DWIN32_LEAN_AND_MEAN -D_UNICODE -DUNICODE -Isrc -IKits/NKCanvasReseau/include"
set "LIBS="
for %%M in (NKAudio NKCanvas NKMedia NKGui NKWindow NKImage NKNetwork NKEvent NKStream NKFont NKTime NKFileSystem NKLogger NKMath NKThreading NKContainers NKMemory NKCore NKGlad NKPlatform) do (
    set "LIBS=!LIBS! %LIBDIR%\%%M.lib"
)
set "LIBS=%LIBS% %LIBDIR%\vulkan-1.lib -lwinmm -lws2_32 -lsecur32 -lcrypt32 -luser32 -lgdi32 -lopengl32 -ldwmapi -lshell32 -lcomdlg32 -lmf -lmfplat -lmfreadwrite -lmfuuid -luuid -lole32 -lshlwapi -ldinput8 -ldxguid -ld3d11 -ld3d12 -ldxgi -ld3dcompiler -lavrt"

echo [1/2] Compilation de NkRefBoardTests.cpp...
"%CLANG%" %FLAGS% tests\NkRefBoardTests.cpp %LIBS% -o Build\Tests\NkRefBoardTests.exe
if errorlevel 1 (
    echo [ECHEC] Compilation de NkRefBoardTests.cpp
    exit /b 1
)

echo [2/2] Compilation de NkRefRecoveryTests.cpp...
"%CLANG%" %FLAGS% tests\NkRefRecoveryTests.cpp %LIBS% -o Build\Tests\NkRefRecoveryTests.exe
if errorlevel 1 (
    echo [ECHEC] Compilation de NkRefRecoveryTests.cpp
    exit /b 1
)

set "FAILED=0"
echo.
echo --- Execution de NkRefBoardTests.exe ---
Build\Tests\NkRefBoardTests.exe
if errorlevel 1 set "FAILED=1"

echo.
echo --- Execution de NkRefRecoveryTests.exe ---
if not exist Build\Bin\Debug-Windows\NkRef\NkRef.exe (
    echo [ECHEC] Build\Bin\Debug-Windows\NkRef\NkRef.exe absent : lancer jenga build --config Debug
    set "FAILED=1"
) else (
    Build\Tests\NkRefRecoveryTests.exe
    if errorlevel 1 set "FAILED=1"
)

echo.
if "%FAILED%"=="0" (
    echo [BILAN] TOUS LES TESTS C++ SONT PASSES.
) else (
    echo [BILAN] AU MOINS UN TEST A ECHOUE.
)
exit /b %FAILED%
