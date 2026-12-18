@echo off
rem MvCInfiniteAccess: Protokolle und Einstellungen als ZIP auf den Desktop legen.
setlocal
cd /d "%~dp0"
set "MOD=MVCI\Binaries\Win64\MvCInfiniteAccess"
for /f %%i in ('powershell -NoProfile -Command "Get-Date -Format yyyy-MM-dd_HH-mm-ss"') do set "STAMP=%%i"
set "TMPD=%TEMP%\MvCInfiniteAccess_Daten_%STAMP%"
if exist "%TMPD%" rmdir /s /q "%TMPD%"
mkdir "%TMPD%"
if exist "%MOD%\*.log" copy /y "%MOD%\*.log" "%TMPD%\" >nul
if exist "%MOD%\*.ini" copy /y "%MOD%\*.ini" "%TMPD%\" >nul
if exist "%MOD%\*.txt" copy /y "%MOD%\*.txt" "%TMPD%\" >nul
if exist "%MOD%\Protokolle" xcopy /e /i /y /q "%MOD%\Protokolle" "%TMPD%\Protokolle" >nul
if exist "%LOCALAPPDATA%\MvCInfiniteAccess" xcopy /e /i /y /q "%LOCALAPPDATA%\MvCInfiniteAccess" "%TMPD%\LocalAppData" >nul
if exist "MVCI\Binaries\Win64" dir /b "MVCI\Binaries\Win64" > "%TMPD%\spielordner.txt" 2>nul
if exist "%LOCALAPPDATA%\CrashDumps" (
  for %%f in ("%LOCALAPPDATA%\CrashDumps\MVCI*.dmp") do copy /y "%%f" "%TMPD%\" >nul
)
if exist "%LOCALAPPDATA%\Microsoft\Windows\WER\ReportArchive" (
  for /d %%d in ("%LOCALAPPDATA%\Microsoft\Windows\WER\ReportArchive\AppCrash_MVCI*") do xcopy /e /i /y /q "%%d" "%TMPD%\WER\%%~nxd" >nul
)
set "ZIP=%USERPROFILE%\Desktop\MvCInfiniteAccess_Daten_%STAMP%.zip"
for /f "usebackq delims=" %%d in (`powershell -NoProfile -Command "[Environment]::GetFolderPath('Desktop')"`) do set "ZIP=%%d\MvCInfiniteAccess_Daten_%STAMP%.zip"
powershell -NoProfile -Command "Compress-Archive -Path '%TMPD%\*' -DestinationPath '%ZIP%' -Force"
rmdir /s /q "%TMPD%"
if exist "%ZIP%" (
  echo Fertig. Die Datei MvCInfiniteAccess_Daten_%STAMP%.zip liegt auf dem Desktop.
) else (
  echo Die ZIP-Datei konnte nicht erstellt werden.
)
pause
