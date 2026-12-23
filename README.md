# lazyTool

**A real-time demo editor for Windows and Direct3D 11.** Build geometry in HLSL, animate it on a timeline, inspect the GPU passes and export the same scene as a standalone executable or a video up to 4K.

[![Showcase in motion. A flock of gold tetrahedra traces a figure eight around a blue cube and a twisting copper knot at sunset.](docs/showcase.webp)](docs/showcase.mp4)

**[Full video · 20 seconds · 1080p60 · MP4](docs/showcase.mp4)**　[Open the scene source](src/examples/Showcase.project)　[Browse 19 exercises](samples/README.md)

[Quick start](#quick-start) · [Inside the editor](#inside-the-editor) · [Node reference](#node-reference) · [Example projects](#example-projects) · [Export](#export)

## Quick start

Install Visual Studio with **Desktop development with C++**, the x86 MSVC tools and a Windows SDK. Use a Direct3D 11 GPU. From the repository root, run these commands in PowerShell.

```powershell
.\build_editor.bat
.\build\lazytool.exe
```

The editor opens **Showcase**. Press **Space** to play, **Home** to rewind and **F3** to reveal the triangles. Try these three changes while the scene runs.

1. Select **E2** and reduce **Instance count** from 172 to 32. Follow one arrow through the crossing. The two paths pass at different depths.
2. Select **A3** and move the spotlight along X. Watch the shadows of the arrows travel across the cube and floor.
3. Select **D1** and set **Fluting** to zero. The ribs disappear while the knot keeps deforming. Press **Ctrl+Z** to restore them.

**File → New** opens a fresh copy of the showcase. **Completely New** starts with an empty graph and timeline. For a first visible result, right-click an empty cell and choose **Rendering → Background**. Use **Ctrl+O** to open a project and **Ctrl+Shift+S** to save a variation.

## Inside the editor

[![Faultline in lazyTool. The GPU graph is on the left, the cloth and three pillars are in the viewport, and camera shots and curves sit below.](docs/editor.png)](docs/editor.png)

**[Faultline](projects/Faultline.project) at 40 seconds.** The cloth starts as a 17 × 17 simulation in A1. B1 interpolates those points into a 128 × 128 surface. The wire sweep crossing the concrete comes from the materials, so it survives export. Advance to 43 seconds to see the first column fracture.

### From a curve to a moving mesh

[![The HLSL editor shows the trefoil surface beside the live scene and the Radius, Fluting and Twist controls.](docs/shader.png)](docs/shader.png)

Double-click **D1** in [Showcase](src/examples/Showcase.project). Each of ten instances covers part of a closed curve. The shader estimates its tangent, builds two perpendicular axes and sweeps a ring around the curve. Change the number of ridges from nine to five in this line.

```hlsl
1 + k.y * cos(9 * angle + 12 * t + sin(3 * t - time) * k.z)
```

Press **Ctrl+Enter** to compile. If the edit fails, the viewport keeps the last working graph. The diagnostic identifies the cell and line. **F1** opens node help and **F4** opens the GPU Monitor for timing, textures and instance data.

### Write your own surface

Try this in **A1** of [Fold](samples/01%20Fold%20-%20Parametric%20surfaces.project). It turns the UV grid into a traveling wave. Set **Height** to 0.15 and **Frequency** to 6.

```hlsl
// @params Height|Frequency
float2 plane = uv * 2 - 1;
float phase = plane.x * k.y + time;
float height = k.x * sin(phase);

return float3(plane.x, height, plane.y);
```

The inspector maps the labels in `@params` to `k.xyzw`. Each cell has its own local values. Use `controls.xyzw` for animated signals shared across cells. See the [editor guide](docs/editor.md) for camera navigation, curves and shader editing.

## Node reference

The GPU grid has eight columns and 32 rows. **B3** means column B, row 3. **K1** refers to the first camera key. Geometry runs down each column from A to H. A typical solid uses **Surface → Instances → Material → Draw**. A post-processing branch starts with **Scene Color** and ends with **Display** or a named **Snapshot**.

The tables cover all 38 active GPU and camera operators. Each example links to a project file. Open it with **Ctrl+O**, select the indicated cell and press **B** to compare a pass on and off.

### Geometry and rendering

| Node | What it does | Try it |
| --- | --- | --- |
| **Surface** | Generate a local vertex position from UV and instance ID. Use `// @flat` for faceted normals. | [Fold · A1](samples/01%20Fold%20-%20Parametric%20surfaces.project) |
| **Instances** | Create one item per ID with position, size, angle and tint. | [Tide · A2](samples/02%20Tide%20-%20Instances%20and%20indirect.project) |
| **Transform** | Modify an incoming stream. Set size to zero to mark an item for culling. | [Tide · B3](samples/02%20Tide%20-%20Instances%20and%20indirect.project) |
| **Ribbon** | Sweep a strip per item. Evaluate earlier positions along an orbit to draw a trail. | [Comets · A5](samples/07%20Comets%20-%20Analytic%20trails.project) |
| **Material** | Shade a surface in linear RGB. Choose opaque, additive, alpha or premultiplied composition. | [Fold · A3](samples/01%20Fold%20-%20Parametric%20surfaces.project) |
| **Draw** | Render the active surface, instance stream and material. A named target captures a screen layer. | [Fold · A4](samples/01%20Fold%20-%20Parametric%20surfaces.project) |
| **Indirect** | Compact the stream on the GPU and draw only positive-size instances. | [Tide · B4](samples/02%20Tide%20-%20Instances%20and%20indirect.project) |
| **Background** | Compute the color behind the geometry for each screen UV. | [Atlas · C1](samples/03%20Atlas%20-%20Texture%20and%20canvas.project) |

### Images and filters

| Node | What it does | Try it |
| --- | --- | --- |
| **Texture** | Generate a shared texture accessed as `image` in HLSL. | [Atlas · A1](samples/03%20Atlas%20-%20Texture%20and%20canvas.project) |
| **Canvas** | Generate a named HDR texture before geometry. Sample it as `tex_name`. | [Atlas · B1](samples/03%20Atlas%20-%20Texture%20and%20canvas.project) |
| **Snapshot** | Save the current HDR image for a later pass or another branch. | [Split · C4](samples/18%20Split%20-%20Snapshot%20mix.project) |
| **Filter** | Read the incoming image and return a new color. Mix in a snapshot to create a transition. | [Split · F3](samples/18%20Split%20-%20Snapshot%20mix.project) |

### Lighting

| Node | What it does | Try it |
| --- | --- | --- |
| **Directional** | Aim a distant light by azimuth and elevation. Shadow width sets its orthographic coverage. | [Arcade · C1](samples/12%20Arcade%20-%20Shadows%20bounce%20and%20fog.project) |
| **Spotlight** | Aim a local cone at a target. Adjust the angle and watch perspective shadows change with distance. | [Spotlight · C1](samples/13%20Spotlight.project) |
| **Bounce GI** | Gather indirect light from visible surfaces. Vary reach and color bleed. | [Arcade · C3](samples/12%20Arcade%20-%20Shadows%20bounce%20and%20fog.project) |
| **Volumetric light** | Integrate scattering up to the nearest surface. Compare the shafts with shadows enabled and disabled. | [Arcade · C4](samples/12%20Arcade%20-%20Shadows%20bounce%20and%20fog.project) |

### Simulation and compute

| Node | What it does | Try it |
| --- | --- | --- |
| **Simulation** | Run a solver at 90 Hz and keep a history that can be sampled when scrubbing. | [Resonance · A1](samples/11%20Resonance%20-%20Simulation%20history.project) |
| **Feedback** | Carry data from one frame to the next. Initialize on `reset` and integrate with `dt`. | [Culture · A1](samples/15%20Culture%20-%20Feedback%20reaction%20diffusion.project) |
| **Particles** | Update and recycle particles, or use `// @analytic` for motion computed from absolute time. | [Sparks · A1](samples/08%20Sparks%20-%20Particles%20and%20feedback.project) |
| **Dispatch** | Launch a 1D compute kernel. Write each complete item to `result[id]`. | [Seeds · A1](samples/09%20Seeds%20-%20Dispatch%20store%20and%20recall.project) |
| **Store** | Name an intermediate stream before downstream changes. Shaders can index `buf_name`. | [Seeds · A2](samples/09%20Seeds%20-%20Dispatch%20store%20and%20recall.project) |
| **Recall** | Restore the entire stored stream as the current input. | [Seeds · B1](samples/09%20Seeds%20-%20Dispatch%20store%20and%20recall.project) |
| **Load buffer** | Use the final stream from an earlier column as the starting point for another draw. | [Tide · B1](samples/02%20Tide%20-%20Instances%20and%20indirect.project) |

### Code, reuse and layout

| Node | What it does | Try it |
| --- | --- | --- |
| **Shared HLSL** | Define functions and structures once for use across programmable cells. | [Comets · A1](samples/07%20Comets%20-%20Analytic%20trails.project) |
| **Event** | Name a reusable stack of consecutive operations below the definition. | [Binary · D1](samples/14%20Binary%20-%20Shared%20draws%20and%20collisions.project) |
| **Call** | Run a named stack at the call site. Repeat a transform to iterate a computation. | [Diffusion · B2](samples/10%20Diffusion%20-%20Iterative%20events.project) |
| **Frame** | Group related cells visually and give the region a title. | [Corona · C1](samples/17%20Corona%20-%20Two%20blooms.project) |
| **Camera** | Capture a shot on the timeline. Hold, interpolate linearly or use a spline to the next key. | [Transit · K1](samples/05%20Transit%20-%20Camera%20curves%20and%20cues.project) |

### Optical effects

| Node | What it does | Try it |
| --- | --- | --- |
| **Shutter & iris** | Control temporal samples, shutter duration and iris shape for the scene. | [Aftershock Emitters · H2](projects/Aftershock_Emitters.project) |
| **Depth of field** | Blur surfaces away from the focus plane. Compare aperture sizes at the same camera pose. | [Aftershock Emitters · H3](projects/Aftershock_Emitters.project) |
| **Chromatic fringe** | Separate color channels with distance from the optical center. | [Aftershock Emitters · H4](projects/Aftershock_Emitters.project) |
| **Bloom** | Spread bright pixels into nearby regions. Compare two passes with different thresholds. | [Corona · C3](samples/17%20Corona%20-%20Two%20blooms.project) |
| **Lens optics** | Generate ghosts and streaks from bright highlights. | [Aftershock Emitters · H7](projects/Aftershock_Emitters.project) |

### Color and output

| Node | What it does | Try it |
| --- | --- | --- |
| **Scene Color** | Start a branch with the resolved HDR scene. | [Split · F2](samples/18%20Split%20-%20Snapshot%20mix.project) |
| **Finishing** | Adjust sharpness, contact shading, black level and frame height. | [Aftershock Emitters · H5](projects/Aftershock_Emitters.project) |
| **Tone mapping** | Compress HDR values for display. Compare contrast and highlight roll-off. | [Corona · C5](samples/17%20Corona%20-%20Two%20blooms.project) |
| **Film & color** | Set saturation, temperature, vignette and grain. | [Aftershock Emitters · H9](projects/Aftershock_Emitters.project) |
| **Display** | Present the final branch. Only one Display can be active. | [Split · F6](samples/18%20Split%20-%20Snapshot%20mix.project) |

### Parameters and animation

The **Params** grid has three signal chains. Each starts at 1. In [Transit](samples/05%20Transit%20-%20Camera%20curves%20and%20cues.project), follow the first chain and scrub across a pulse. A timeline **Event** shapes a signal over time. A GPU **Event** defines reusable code.

| Parameter node | Effect |
| --- | --- |
| Value | Replace the running signal with a constant. |
| Multiply | Scale the signal by the selected amount. |
| Sine | Add an oscillation with frequency in hertz. |
| Event | Add the envelope of a Rise, Pulse or Fall clip. |
| Output | Route the result to a destination such as exposure or Control X, then restart the chain at 1. |

Use **Curves** for keyframed values. Use **Shots** to select a camera key. In the viewport, hold the right mouse button and use **W/A/S/D** to fly. Press **Key view** to record the shot or **Esc** to return to the animated camera.

## Example projects

| Open | What to investigate |
| --- | --- |
| [Showcase](src/examples/Showcase.project) | Compare E1 and E2. Position and orientation share the same phase function so the swarm follows the curve through both loops. |
| [Faultline](projects/Faultline.project) | Compare the [wire sweep](docs/faultline.jpg) with the F3 overlay. Follow the three impacts at 43, 56 and 69 seconds. |
| [Octopoda Fractal](projects/Octopoda_Fractal.project) | Follow the branching spirals from their sampled centerlines in A2 to the suction cups in column C. |
| [Flux](projects/Flux.project) | Open F4 on A2 to inspect 24,576 instances. Compare the C5 snapshot with the final image. |
| [Aftershock Emitters](projects/Aftershock_Emitters.project) | Compare the smoke and sparks in columns C and D. Inspect how each blends with opaque geometry. |
| [Crosslight](samples/16%20Crosslight.project) | Bypass C2 to isolate one spotlight. Watch the moving rings cast two sets of shadows. |
| [Spectrum](samples/19%20Spectrum%20-%20Shared%20bloom.project) | Change the extraction tint in F2. Both bloom calls update until you make one unique. |

The [19 short exercises](samples/README.md) include a cell-by-cell index. Start with [Fold](samples/01%20Fold%20-%20Parametric%20surfaces.project) for surfaces, [Seeds](samples/09%20Seeds%20-%20Dispatch%20store%20and%20recall.project) for compute buffers or [Culture](samples/15%20Culture%20-%20Feedback%20reaction%20diffusion.project) for reaction and diffusion.

## Export

Press **F7**. The player and video each have their own resolution selector, from 1280 × 720 to 3840 × 2160.

| Output | What you get |
| --- | --- |
| **Export EXE** | A Windows player in `build/demos` with the graph and shaders embedded. Choose interactive playback, a loop or a single run. |
| **Export C and HLSL source** | A separate source directory with a rebuild script alongside the executable. |
| **Export MP4** | A silent H.264 render in `build/exports` at 1–60 fps. Requires FFmpeg with `libx264` on PATH. The worker takes a snapshot so you can keep editing. |

[Export settings and command line](docs/export.md) · [Build, tests and local MCP](docs/development.md) · [Loom audio editor](src/loom/README.md)
