# Working in lazyTool

[Home](../README.md) · [Export](export.md) · [Sample exercises](../samples/README.md)

## Start a project

**File > New** or **Ctrl+N** opens an untitled copy of the [sunset showcase](../src/examples/Showcase.project). The editor starts here when launched without a file. **Completely New** clears all operators, camera keys, parameter cells and clips. Its viewport stays black until you add something visible. Right-click a free GPU cell and choose **Rendering > Background** for a first pass.

In the showcase, change the sky in A2, the spotlight in A3 and sunlight in A4. Column B draws the checkerboard. Columns C and D build the rotating cube and a deforming trefoil. In E2 change the instance count to adjust the swarm. E1 aligns each tetrahedron with the tangent of the figure eight. F draws dust with additive billboards. G blends distant geometry into the sky. H controls the final image.

## Change the cloth in Faultline

1. Open [Faultline](../projects/Faultline.project) with **Ctrl+O**. Press **Ctrl+Shift+S** and save a working copy. A `.project` file contains the graph, shader code, shots, parameters and animation data. Open projects from trusted sources because the editor runs their shaders.
2. Drag the timeline to a close view of the cloth in the first 25 seconds. In the **GPU** grid, select **A1** and increase **Wind**. Play the same interval again. Five anchors hold the upper edge while the free edge moves.
3. Press **F3** to inspect the mesh. The simulation tracks 17 × 17 points. **B1** interpolates the folds across four tiles that form a 128 × 128 surface. Press **F3** again to return to the shaded view.
4. Adjust **Thread light** in **B3**. Compare the weave in a close shot and from a distance. **Ctrl+Z** undoes a change and **Ctrl+Y** restores it.
5. Seek to **40 s**. The moving grid on the columns and cloth comes from `wireSweep` in **E1**, used by the materials in **A4** and **B3**. It appears in exports even with the editor wireframe off. Watch the columns break at 43, 56 and 69 seconds.

## Follow a draw through the graph

Read a cell address as column then row. Geometry runs from A to H, top to bottom within a column. Right-click a cell to choose an operator. **F1** opens help for the selection.

| Stage | What to look for |
| --- | --- |
| Surface | Computes a local position for each `uv` coordinate and instance `id`. |
| Instances | Sets each item's position, size, color and angle. |
| Transform | Updates the active items before drawing. |
| Material | Returns linear RGB from inputs including position `p`, normal `n` and view direction `v`. |
| Draw | Uses the active surface, instance buffer and material in the column. |

Double-click a programmable cell to edit HLSL. **Ctrl+Enter** compiles the change. On failure the viewport keeps the last working graph. Check the cell and line in the diagnostic. The following Surface shader makes a traveling wave. Set the first local parameter to 0.15.

```hlsl
// @params Height
float2 q = uv * 2 - 1;
return float3(q.x, k.x * sin(6 * q.x + time), q.y);
```

Use `k.xyzw` for the four local parameters and `time` for elapsed seconds. The **Parameters** grid sends Control X through W to `controls.xyzw`. In **Curves**, choose an output, double-click to add a key and drag it to change its time and value. Right-click a key to delete it.

### Edit several cells

Drag from empty space to select a rectangle. Ctrl-click adds or removes individual cells. Drag the selection to move it, or hold Ctrl when dropping onto free cells to duplicate it. Dropping one node onto another swaps them. **B** bypasses the selection. Bypassing a required input can invalidate the graph.

### Reuse work

- **Store** names an intermediate buffer. **Recall** makes it the active input. A shader can also read `buf_name[id]`. **Load buffer** reads another column's final output.
- **Event** defines a stack of consecutive cells below it. A **Call** expands that stack at the call site. Leave space below the call for the remaining operations. Definitions stop at a gap or the next event. Calls cannot nest. Timeline event clips are separate.
- **Feedback** carries data between frames. **Simulation** records fixed-step history. For a comparison, try exercises 11 and 15 in the [sample guide](../samples/README.md).

## Frame a shot

Navigating the viewport pauses playback. Hold the right mouse button to look around, use **W/A/S/D** to move and **Q/E** to descend or rise. The wheel adjusts flight speed while the button is held. Double-click a surface to set the orbit center, then drag with the left button to orbit or the middle button to pan.

**Key view** records the pose at the playhead. **Esc** returns to the animated shot. Drag a camera key on the timeline to retime it. **To next key** controls the outgoing transition. Choose **Hold** for a cut, **Linear** for constant parameter speed or **Spline** for a smooth transition.

## Inspect lighting and post effects

Right-click a cell and choose **Lighting > Spotlight**. Move **Position** and **Target** apart, then set the full cone angle (5 to 150 degrees). The beam has a soft edge and inverse-square falloff. Opaque meshes cast perspective shadows. Compare the [single light](../samples/13%20Spotlight.project) and [crossed beams](../samples/16%20Crosslight.project) examples.

A graph supports two lights in any combination of **Spotlight** and **Directional**. For a directional light, adjust azimuth and elevation. Shadow width sets the world area covered by each 1536 × 1536 map. Reduce the width for detail and increase it if shadows disappear near the edges. Shadow strength zero skips that map.

Draw opaque objects before transparent layers. Transparent materials test depth without writing it. Order alpha layers from back to front. In [Aftershock Emitters](../projects/Aftershock_Emitters.project), inspect columns C and D for smoke and sparks.

**GPU > Find FX** jumps to a **Scene Color** branch. Follow it down to **Display**. Use **B** to compare a pass on and off. To combine branches, end one with a named **Snapshot** and read it from a **Filter** in the other. See exercise 18 for a working example.

Open [Flux](../projects/Flux.project) and press **F4**. Inspect the canvas in **A1**, page through instances in **A2** and compare the HDR snapshot in **C5** with the final image. GPU timings include Surface and Material work under their draw call. Use **View > Reset layout** to recover a missing panel.
