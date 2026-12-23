# Export a demo or video

[Home](../README.md) · [Editor guide](editor.md)

Press **F7**. The EXE and MP4 sections have independent resolution selectors. Both offer 1280 × 720, 1600 × 900, 1920 × 1080, 2560 × 1440 and 3840 × 2160.

## MP4

1. Install FFmpeg with the `libx264` encoder. Check that `ffmpeg -version` works in PowerShell, then launch the editor.
2. Choose **Video resolution** and **Video FPS** (1–60). The panel starts at 1920 × 1080 and 60 fps.
3. Click **Export MP4**. A separate process renders a snapshot including unsaved edits. You can close the panel and continue editing. Open `build/exports` when the job finishes.

The renderer creates the scene at the selected resolution and samples frame `n` at `n / fps` seconds. A 12.75-second project at 24 fps produces 306 frames. Output is silent H.264, CRF 15, with 4:2:0 chroma. The editor adds a numeric suffix if a video with the same name already exists.

For a 4K render from PowerShell, run these commands from the repository root. Choose an unused destination filename.

```powershell
New-Item -ItemType Directory -Force build/exports | Out-Null
Start-Process .\build\lazytool.exe -Wait -PassThru -ArgumentList '--mp4 projects/Faultline.project 24 build/exports/Faultline_4K.mp4 3840'
```

The final argument is the width in pixels. Omitting it keeps the command-line default of 1280 × 720. A successful process returns exit code 0. Check the result with `ffprobe` if available.

```powershell
ffprobe -v error -show_entries stream=codec_name,width,height,r_frame_rate,nb_frames build/exports/Faultline_4K.mp4
```

| Symptom | Check |
| --- | --- |
| Code 80 | Check project path, frame rate and width against the supported values. |
| Code 81 | Read `.build-cache/export.log` for graph errors. |
| Code 87 | Check that the editor can find `ffmpeg.exe` on PATH. |
| Code 89 | Check the destination filename and `.build-cache/video_*.log` for encoder errors. |

## Standalone EXE

Choose **Render resolution**, **Playback** and optionally **Borderless fullscreen**. **Export EXE** saves the active project and writes `build/demos/<name>.exe`. Close the previous player before rebuilding. Projects with the same base name share an output path.

The player embeds the graph and shaders. To distribute editable source, select **Export C and HLSL source with rebuild script**. Each export creates a separate `<name>_source` directory with a README and build script.

The interactive player loops. **Space** pauses, **R** restarts, **F** toggles timing and **H** or **F1** opens help. Press **1–5** for final color, scene color, depth, bloom and wireframe. Without interactive controls you can loop, exit at the end or hold a black frame. **Esc** exits in every mode.

To build a player with its source from the repository root, run

```powershell
Start-Process .\build\lazytool.exe -Wait -PassThru -ArgumentList '--compile-source projects/Faultline.project'
```

Use `--compile` for the executable alone. Run one build at a time because builds share intermediate files. Check `.build-cache/gpu.log` for compiler output and `.build-cache/shader.log` for graph diagnostics.
