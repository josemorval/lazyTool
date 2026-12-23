@echo off
setlocal
cd /d "%~dp0"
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
rc /nologo /fo .build-cache\loom.res src\loom\loom.rc
if errorlevel 1 exit /b 1
cl /nologo /TC /std:c11 /O2 /W4 /wd4204 /wd4201 /wd4244 /source-charset:utf-8 /execution-charset:.1252 /Fo.build-cache\loom.obj /Febuild\Loom.exe src\loom\main.c /link .build-cache\loom.res /SUBSYSTEM:WINDOWS user32.lib gdi32.lib comdlg32.lib winmm.lib
exit /b %errorlevel%
