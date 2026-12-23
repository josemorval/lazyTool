# 19 GPU exercises

[Home](../README.md) · [Editor guide](../docs/editor.md)

Open a linked project with **Ctrl+O** and use **Ctrl+Shift+S** to save your own copy. Each scene lasts 12 seconds. Press **Home** to rewind and **Space** to play. Select the starting cell and press **F1** for help, **F4** for the GPU Monitor or **B** to bypass a pass.

| Project | Technique | Start | Try this |
| --- | --- | --- | --- |
| [01 Fold](01%20Fold%20-%20Parametric%20surfaces.project) | Parametric surfaces | **A1** | Set Depth to zero to see the base profile. Undo, then press F3 to inspect the mesh. Change Bands in A3 to edit the material. |
| [02 Tide](02%20Tide%20-%20Instances%20and%20indirect.project) | Instance culling | **B3** | Lower Cutoff from 0.36 to zero. B4 draws more markers while the gems in column A stay in place. |
| [03 Atlas](03%20Atlas%20-%20Texture%20and%20canvas.project) | Textures and layers | **C1** | Inspect the height field in A1 and paper in B1. Change Levels in C1 to see how one field drives color and contour lines. |
| [04 Prism](04%20Prism%20-%20Image%20post%20and%20snapshot.project) | Before and after | **A4** | Move Split across the image. Compare the A2 snapshot on the left with the A3 channel offset on the right. |
| [05 Transit](05%20Transit%20-%20Camera%20curves%20and%20cues.project) | Camera and cues | **A2** | Follow the X signal through Params. Compare the opening camera spline with the cut at 7.5 seconds. |
| [06 Ribbons](06%20Ribbons%20-%20Ribbon%20curves.project) | Ribbon geometry | **A2** | Change Twists and reduce the segment count from 360 to 16. Compare Width in pixels with Amplitude in world space. |
| [07 Comets](07%20Comets%20-%20Analytic%20trails.project) | Analytic trails | **A5** | Change Seconds and scrub the timeline. A3 evaluates the orbit now and A5 evaluates the same function at earlier times. |
| [08 Sparks](08%20Sparks%20-%20Particles%20and%20feedback.project) | Particle history | **A2** | Increase Shutter to stretch the sparks. Compare particle age in A1 with the embers recycled by B2. |
| [09 Seeds](09%20Seeds%20-%20Dispatch%20store%20and%20recall.project) | Named buffers | **B2** | Change Phase. A2 saves the original seeds, B1 recalls the whole buffer and C1 reads every twentieth item. |
| [10 Diffusion](10%20Diffusion%20-%20Iterative%20events.project) | Repeated events | **B2** | Compare 1, 20 and 64 iterations. The upper trace shows the input. Use Go to definition to find the smoothing pass below D1. |
| [11 Resonance](11%20Resonance%20-%20Simulation%20history.project) | Simulation history | **A5** | Adjust Seconds and rewind. The trail interpolates stored states at 90 Hz. Change Damping in A1 and watch the response to a force peak. |
| [12 Arcade](12%20Arcade%20-%20Shadows%20bounce%20and%20fog.project) | Lighting | **C4** | Bypass C4, then C3. Compare the shafts in the air with the bounce on the ground. C1 and C2 cast the shadows. |
| [13 Spotlight](13%20Spotlight.project) | Perspective shadows | **C1** | Move Position X and narrow the cone. Compare shadow size as the spheres rise and fall. |
| [14 Binary](14%20Binary%20-%20Shared%20draws%20and%20collisions.project) | Shared draw calls | **D3** | Lower the rim brightness in D3. A3 and B3 share the draw stack but receive different sets of instances. |
| [15 Culture](15%20Culture%20-%20Feedback%20reaction%20diffusion.project) | Reaction and diffusion | **A2** | Play from the beginning with 2 iterations, then 8. D2 mixes concentrations and A2 feeds the result back to A1. |
| [16 Crosslight](16%20Crosslight.project) | Two spotlights | **C2** | Bypass C2 and compare the two shadows. Compare the shadows as Control X lifts the rings. Change the stripe frequency in C3. |
| [17 Corona](17%20Corona%20-%20Two%20blooms.project) | Two bloom passes | **C3** | Bypass C3 and C4 separately. Swap C4 and C5 to move the second bloom after the tone curve. |
| [18 Split](18%20Split%20-%20Snapshot%20mix.project) | Snapshot blending | **F3** | Find the filter that reads the C4 snapshot. Adjust Speed and Feather to change the transition. |
| [19 Spectrum](19%20Spectrum%20-%20Shared%20bloom.project) | Shared bloom | **F2** | Edit the Extract tint and press Ctrl+Enter. Use Make unique in C4 to separate the second call. |

## Choose a technique

- **Trails**. Use 07 for a known trajectory, 08 for short velocity trails or 11 for a simulated path that survives rewinding.
- **State**. Compare 09 for a saved intermediate buffer with 15 for feedback across frames. In 08 and 15, seeking backward or jumping ahead by more than 250 ms can reset persistent state. Play from the start when comparing results.
- **Events**. In 10 a call repeats a calculation. In 14 two draws share a definition. In 15 the repeated calculation feeds the next frame.
- **Post effects**. Try 17 through 19 to isolate individual stages. Lower Temporal samples to 1 if playback is slow.

## GPU node index

Each entry gives the sample number and the cell address. K denotes a camera key.

| Node | Samples and cells |
|---|---|
| Surface | 01 A1, 02 A1, 02 B2, 05 A1, 07 A2, 08 B1, 09 A4, 09 B3, 10 A2, 10 B4, 11 A2, 12 A1, 12 B1, 13 A1, 13 B1, 14 D2, 15 B3, 15 C2, 16 A1, 16 B1 |
| Instances | 01 A2, 02 A2, 05 A2, 06 A1, 07 A3, 10 A1, 11 A3, 12 A2, 12 B2, 13 A2, 13 B2, 14 A2, 16 A2 |
| Transform | 02 A3, 02 B3, 09 A3, 09 B2, 10 B3, 10 D2, 14 B2, 15 D2, 15 B2 |
| Material | 01 A3, 02 A4, 05 A3, 12 A3, 12 B3, 13 A3, 13 B3, 14 D3, 16 A3, 16 B3 |
| Draw | 01 A4, 02 A5, 05 A4, 07 A4, 08 B3, 09 A5, 09 B4, 10 A3, 10 B5, 11 A4, 12 A4, 12 B4, 13 A4, 13 B4, 14 D4, 15 C3, 16 A4, 16 B4 |
| Background | 01 H1, 02 H1, 03 C1, 04 A1, 05 H1, 06 H1, 07 H1, 08 H1, 09 H1, 10 H1, 11 H1, 12 H1, 14 H1, 15 H1, 16 D2, 17 A1, 18 A1, 19 A1 |
| Texture | 03 A1, 16 C3 |
| Filter | 04 A3, 04 A4, 18 F3, 19 F2, 19 F3, 19 F4, 19 F5 |
| Camera | 01 K1, 02 K1, 05 K1, 05 K2, 05 K3, 05 K4, 05 K5, 06 K1, 07 K1, 08 K1, 09 K1, 10 K1, 11 K1, 12 K1, 13 K1, 14 K1, 15 K1, 16 K1 |
| Load buffer | 02 B1, 10 B1, 14 B1 |
| Simulation | 11 A1, 14 A1 |
| Shared HLSL | 07 A1, 15 E1 |
| Ribbon | 06 A2, 07 A5, 08 A2, 09 C2, 11 A5 |
| Store | 09 A2, 15 A3 |
| Recall | 09 B1, 15 B1 |
| Dispatch | 09 A1, 09 C1, 15 C1 |
| Feedback | 08 B2, 15 A1 |
| Particles | 08 A1, 16 B2 |
| Canvas | 03 B1, 16 D1 |
| Snapshot | 04 A2, 18 C4 |
| Indirect | 02 B4, 15 B4 |
| Event | 10 D1, 14 D1, 15 D1, 19 F1 |
| Call | 10 B2, 14 A3, 14 B3, 15 A2, 19 C3, 19 C4 |
| Directional | 12 C1, 12 C2, 14 E1, 14 E2 |
| Bounce GI | 12 C3, 14 E3 |
| Volumetric light | 12 C4, 14 E4 |
| Bloom | 17 C3, 17 C4, 18 C3 |
| Tone mapping | 13 H2, 16 H2, 17 C5, 18 F5, 19 C5 |
| Scene Color | 13 H1, 16 H1, 17 C2, 18 C2, 18 F2, 19 C2 |
| Display | 13 H3, 16 H3, 17 C6, 18 F6, 19 C6 |
| Frame | 17 C1, 18 C1, 18 F1, 19 C1 |
| Spotlight | 13 C1, 16 C1, 16 C2 |
