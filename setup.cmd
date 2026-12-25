@echo off
rem setup.cmd "D:\Games\S.T.A.L.K.E.R. Shadow of Chernobyl" : brings the archives of your own copy of the game here.
rem On the same drive they are hard links and take no space, from another drive they are copied (5.6 GB). The original folder is only read.
setlocal
cd /d "%~dp0"
set "GAME=%~1"
if not defined GAME set /p "GAME=Folder of S.T.A.L.K.E.R. Shadow of Chernobyl: "
if not exist "%GAME%\gamedata.db0" echo There is no gamedata.db0 in "%GAME%" & pause & exit /b 1
for %%f in ("%GAME%\gamedata.db?") do if not exist "%%~nxf" (
	mklink /h "%%~nxf" "%%~f" >nul 2>nul || copy "%%~f" "%%~nxf" >nul || (echo Could not bring %%~nxf & pause & exit /b 1)
	echo %%~nxf
)
echo Done. Build engine.sln ^(Release, x64^), then start play_r5.cmd or play_r4.cmd
