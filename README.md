# lazyTool

Build real-time demos on Windows with a visual GPU graph, editable HLSL and a camera timeline. Export a standalone executable or render a video at up to 4K.

[![Faultline at 40 seconds. A wireframe sweep crosses three concrete columns in front of copper cloth.](docs/faultline.jpg)](projects/Faultline.project)

## Run Faultline

Install Visual Studio with **Desktop development with C++**, the x86 MSVC tools and a Windows SDK. Use a Direct3D 11 GPU. From the repository root in PowerShell, run

```powershell
.\build_editor.bat
.\build\lazytool.exe projects\Faultline.project
```

Press **Space** to play. Drag the timeline to **40 s** for the shot above. Press **F7** to export. MP4 export requires FFmpeg on your PATH.

[Editor guide](docs/editor.md) · [Export](docs/export.md) · [19 exercises](samples/README.md) · [Development](docs/development.md)
