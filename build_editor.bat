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
cl /nologo /TC /W4 /Fo.build-cache\pack.obj /Fe.build-cache\pack.exe src\pack.c /link cabinet.lib
if errorlevel 1 exit /b 1
.build-cache\pack.exe
if errorlevel 1 exit /b 1
set "IG=src\external\imgui"
if not exist .build-cache\ui mkdir .build-cache\ui
if not exist .build-cache\ui\imgui.lib (
  cl /nologo /std:c++20 /EHsc /O2 /MP /MD /I%IG% /c /Fo.build-cache\ui\ %IG%\imgui.cpp %IG%\imgui_draw.cpp %IG%\imgui_tables.cpp %IG%\imgui_widgets.cpp %IG%\backends\imgui_impl_win32.cpp %IG%\backends\imgui_impl_dx11.cpp
  if errorlevel 1 exit /b 1
  lib /nologo /out:.build-cache\ui\imgui.lib .build-cache\ui\imgui*.obj
  if errorlevel 1 exit /b 1
)
cl /nologo /TC /MD /O2 /W4 /wd4201 /I.build-cache /c /Fo.build-cache\renderer.obj src\editor\renderer.c
if errorlevel 1 exit /b 1
rc /nologo /fo .build-cache\brand.res src\editor\brand.rc
if errorlevel 1 exit /b 1
cl /nologo /utf-8 /std:c++20 /EHsc /MD /O2 /W4 /I%IG% /Isrc/external /Fo.build-cache\editor.obj /Febuild\lazytool.exe src\editor\main.cpp .build-cache\renderer.obj .build-cache\ui\imgui.lib .build-cache\brand.res /link windowscodecs.lib ole32.lib /SUBSYSTEM:WINDOWS /STACK:8388608 user32.lib comdlg32.lib gdi32.lib d3d11.lib d3dcompiler.lib dxguid.lib cabinet.lib
exit /b %errorlevel%
