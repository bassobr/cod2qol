@echo off
setlocal
rem cod2qol installer for Windows - run from the Call of Duty 2 folder.
cd /d "%~dp0"
if not exist "CoD2SP_s.exe" (
  echo [cod2qol] CoD2SP_s.exe not found. Extract the archive into the Call of Duty 2 folder first.
  echo [cod2qol] CoD2SP_s.exe nicht gefunden. Archiv zuerst in den Call-of-Duty-2-Ordner entpacken.
  goto :fail
)
if not exist "cod2qol\mss32-cod2qol.dll" (
  echo [cod2qol] cod2qol\mss32-cod2qol.dll is missing - archive incomplete.
  goto :fail
)
if not exist "mss32.dll" (
  if not exist "mss32_orig.dll" ( echo [cod2qol] mss32.dll missing - verify the game files in Steam. & goto :fail )
)
rem Keep the original Miles DLL exactly once (also after Steam restored it).
if exist "mss32.dll" (
  findstr /m /c:"cod2qol" "mss32.dll" >nul 2>&1
  if errorlevel 1 (
    if exist "mss32_orig.dll" del /f /q "mss32_orig.dll"
    ren "mss32.dll" "mss32_orig.dll" || goto :fail
    echo [cod2qol] Original mss32.dll saved as mss32_orig.dll
  )
)
copy /y "cod2qol\mss32-cod2qol.dll" "mss32.dll" >nul || goto :fail
rem earlier test builds shipped main\zz_cod2qol.iwd; the menu is in the DLL now
if exist "main\zz_cod2qol.iwd" del /f /q "main\zz_cod2qol.iwd"
echo [cod2qol] Installed. Start the game normally (Singleplayer).
echo [cod2qol] Installiert. Spiel normal starten (Einzelspieler).
pause
exit /b 0
:fail
echo [cod2qol] Installation failed / Installation fehlgeschlagen.
pause
exit /b 1
