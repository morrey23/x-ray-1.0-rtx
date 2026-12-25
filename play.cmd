@echo off
rem play.cmd <renderer> [arguments of the engine] : every renderer keeps its settings in a file of its own, _appdata_\<renderer>.ltx
cd /d "%~dp0"
if not exist gamedata.db0 echo The archives of the game are not here yet: start setup.cmd & pause & exit /b 1
if not exist binaries\Release\xrEngine.exe echo The engine is not built yet: engine.sln, Release, x64 & pause & exit /b 1
xcopy /d /y /q sdk\binaries\*.dll binaries\Release\ >nul
if not exist _appdata_ mkdir _appdata_
if not exist _appdata_\%1.ltx echo renderer %1> _appdata_\%1.ltx
start "" binaries\Release\xrEngine.exe -nointro -ltx %1.ltx %2 %3 %4 %5 %6 %7 %8 %9
