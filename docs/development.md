# Development

[Home](../README.md) · [Export](export.md) · [Loom audio tool](../src/loom/README.md)

## Build on Windows

Install Visual Studio with the C++ desktop workload, x86 MSVC tools and a Windows SDK. The batch files locate Visual Studio with `vswhere`. If a developer prompt already sets the toolchain, use an x86 prompt. Run commands from the repository root.

| Command | Result |
| --- | --- |
| `.\build_editor.bat` | Builds `build/lazytool.exe` and caches the UI library under `.build-cache`. |
| `.\build.bat` | Builds the editor and the players listed in `scenes` in `src/editor/main.cpp`. |
| `.\build_loom.bat` | Builds the separate `build/Loom.exe` audio editor. |

Keep the editor in `build`. It resolves shader sources and projects relative to the parent directory. Exported players are self-contained.

## Source map

| File | Responsibility |
| --- | --- |
| [main.cpp](../src/editor/main.cpp) | UI, shortcuts, command-line modes and integration tests |
| [project.h](../src/editor/project.h) | STRATA11 project serialization and evaluation |
| [gpu_graph.h](../src/editor/gpu_graph.h) | Graph validation and HLSL generation |
| [renderer.c](../src/editor/renderer.c) | C interface between the editor and renderer |
| [demo.c](../src/demo.c) and [gpu_runtime.h](../src/gpu_runtime.h) | D3D11 resources, frame rendering and graph execution |
| [gpu.hlsl](../src/gpu.hlsl) and [scene.hlsl](../src/scene.hlsl) | Geometry stages and image processing |
| [video.h](../src/editor/video.h) and [export.h](../src/editor/export.h) | Snapshot jobs, frame readback and FFmpeg input |

## Run checks

```powershell
$p = Start-Process .\build\lazytool.exe -ArgumentList '--test' -Wait -PassThru
if ($p.ExitCode -ne 0) { throw "Editor test failed ($($p.ExitCode))" }
```

Replace `--test` with the flag for the area you changed.

| Flag | Coverage |
| --- | --- |
| `--test` | Render a hidden frame and round-trip project data |
| `--test-edit` | Selection, clipboard, history and project changes |
| `--test-samples` | Sample graphs and operator coverage |
| `--test-library` | Compile and reload the project library |
| `--test-sim` | Simulation state, rewind and parameter changes |
| `--test-motion` | Camera capture, curves and undo |
| `--test-monitor` | Buffer paging, image dimensions and GPU timings |

## Optional local MCP adapter

**View > Local MCP** controls the local channel for each running editor. It is enabled by default for local processes under the same account. Connected clients can read the project, capture frames and edit shader code. Disable the channel in sessions you want to isolate. Exported players omit it.

With Python 3.12 and the Codex CLI installed, run `.\src\mcp\install.ps1`. The script creates a virtual environment under `.build-cache` and registers the [stdio adapter](../src/mcp/server.py). Start a new Codex session. Repeat installation if you move the checkout or clear that environment. Remove the registration with `codex mcp remove lazytool`.

1. Call `list_instances` and `get_graph` to select an editor PID and read its revision. Keep the editor window restored and close any modal dialogs.
2. Inspect a cell with `get_node`. Use `set_time` and `get_viewport` to compare frames, or `get_gpu_profile` to measure passes.
3. Pass the PID and latest revision to `apply_edits` for one undoable change. Read `get_errors` if compilation fails. Save with **Ctrl+S** in the editor.

Run `.\.build-cache\mcp-env\Scripts\python.exe src/mcp/smoke.py` to test the adapter in a hidden editor instance.
