@echo off
setlocal
rem Removes cod2qol and restores the original mss32.dll.
cd /d "%~dp0"
if exist "mss32_orig.dll" (
  if exist "mss32.dll" del /f /q "mss32.dll"
  ren "mss32_orig.dll" "mss32.dll"
  echo [cod2qol] Original mss32.dll restored.
)
if exist "main\zz_cod2qol.iwd" del /f /q "main\zz_cod2qol.iwd"
if exist "cod2qol" rmdir /s /q "cod2qol"
echo [cod2qol] Removed / Entfernt. Settings in your player profile stay untouched.
pause
