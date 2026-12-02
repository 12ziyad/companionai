@echo off
setlocal
set "project=%~dp0companionai.uproject"
set "localbuild=%~dp0Saved\StagedBuilds\Windows\companionai.exe"
set "editor=C:\UE\UE_5.7\Engine\Binaries\Win64\UnrealEditor.exe"
if exist "%editor%" (
    start "Danielle" "%editor%" "%project%" /Game/CompanionAI/Live/DaniellesRoom -game -windowed -ResX=1280 -ResY=720 -NoSplash -NoLiveCoding
    exit /b
)
if exist "%localbuild%" (
    start "Danielle" "%localbuild%" -windowed -ResX=1280 -ResY=720
    exit /b
)
echo Open companionai.uproject in Unreal Engine 5.7 and press Play.
pause

