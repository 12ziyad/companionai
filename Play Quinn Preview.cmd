@echo off
setlocal
start "Quinn preview" "C:\UE\UE_5.7\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0companionai.uproject" /Game/CompanionAI/QuinnPreview/QuinnRoom -game -windowed -ResX=1280 -ResY=720 -NoSplash -NoLiveCoding
