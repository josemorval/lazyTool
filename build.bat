@echo off
setlocal
cd /d "%~dp0"
if /i "%~1"=="--player" goto player
call build_editor.bat
if errorlevel 1 exit /b 1
start "" /wait build\lazytool.exe --compile-all
exit /b %errorlevel%
:player
if not defined VCToolsInstallDir (
    for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
    if not defined VS (
        echo Visual Studio C tools not found.
        exit /b 1
    )
)
if defined VS call "%VS%\VC\Auxiliary\Build\vcvarsall.bat" x86
if errorlevel 1 exit /b 1
if not "%VSCMD_ARG_TGT_ARCH%"=="x86" (
    echo Use an x86 Visual Studio developer prompt.
    exit /b 1
)
if not exist build mkdir build
if not exist .build-cache mkdir .build-cache
attrib +h .build-cache
cl /nologo /TC /W4 /Fo.build-cache\pack.obj /Fe.build-cache\pack.exe src\pack.c /link cabinet.lib
if errorlevel 1 exit /b 1
.build-cache\pack.exe
if errorlevel 1 exit /b 1
set "PLAYER_FLAGS="
if not "%~5"=="" set "PLAYER_FLAGS=/DWIDTH=%~2 /DHEIGHT=%~3 /DPLAYER_FULL=%~4 /DPLAYER_KEYS=%~5"
if not "%~6"=="" set "PLAYER_FLAGS=%PLAYER_FLAGS% /DPLAYER_END=%~6"
cl /nologo %PLAYER_FLAGS% /TC /W4 /wd4201 /O1 /Oi /Os /fp:fast /GL /GS- /Zl /I.build-cache /Isrc /Fo.build-cache\compiled.obj /Fe.build-cache\compiled.exe src\demo.c /link /NODEFAULTLIB /SUBSYSTEM:WINDOWS /ENTRY:entry /OPT:REF,ICF /LTCG /INCREMENTAL:NO /MERGE:.rdata=.text kernel32.lib user32.lib gdi32.lib d3d11.lib d3dcompiler.lib dxguid.lib cabinet.lib
if errorlevel 1 exit /b 1
for %%i in (.build-cache\compiled.exe) do echo %%~zi bytes - %%i
