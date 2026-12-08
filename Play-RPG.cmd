@echo off
setlocal
set "editor=%USERPROFILE%\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%editor%" set "editor=%ProgramFiles%\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%editor%" (
    echo Unreal Engine 5.8 was not found.
    pause
    exit /b 1
)
start "" "%editor%" "%~dp0BeforeTheRainScene.uproject" /Game/RainBookshopDialogue -game -windowed -ResX=1280 -ResY=720 -NoSplash
