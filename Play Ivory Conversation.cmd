@echo off
setlocal
start "Ivory conversation" "C:\UE\UE_5.7\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0companionai.uproject" /Game/CompanionAI/IvoryPreview/IvoryRoom -game -windowed -ResX=1280 -ResY=720 -NoSplash -NoLiveCoding

