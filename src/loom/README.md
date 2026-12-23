# Loom

Loom is a separate Windows music editor. Run `.\build_loom.bat` from the repository root with the [Windows build tools](../../docs/development.md), then open `build/Loom.exe`. Try [Loom Umbral](../../projects/Loom_Umbral.loom). The interface uses Spanish labels.

## Arrange a piece

1. Press **Space**. Double-click a cell in **Subida** and press **L** to loop the section. New notes enter on the next subdivision.
2. Try a **Bombo** pattern. Move **Distancia batería** toward 90 for distant drums or 20 for a closer sound.
3. In **Melodía**, compare **Larga** with **Ascenso**. Press **S** to solo. Right-click a pattern to lock it. Locked bass and melody patterns also protect the harmony in that column.
4. Drag a pattern along its row to copy it. A plus sign means neighboring unlocked cells must adapt. If the change cannot fit, Loom keeps the previous arrangement.
5. Lower the energy at **Pausa**, raise it at **Cima** and click **Regenerar**. **Densidad** controls activity and **Variación** discourages repetition. Locks and compatibility rules take priority.
6. Compare **Umbral** for long phrases, **Órbita** for faster arpeggios and **Bruma** for sparse percussion and longer reverb. Changing style resets global controls and keeps locked patterns.

| Keys | Action |
| --- | --- |
| Space / Home | Play or pause / stop and rewind |
| Arrow keys / L | Select a cell / loop a section |
| R / G | Vary a cell / regenerate the arrangement |
| F or right-click | Toggle lock |
| M / S | Mute / solo |
| Ctrl+Z / Ctrl+Y | Undo / redo |
| Ctrl+O / Ctrl+S | Open / save a .loom project |
| Shift + BPM buttons | Adjust by five BPM |

## Generation and output

Each cell starts with six candidates. [collapse.h](collapse.h) removes incompatible neighbors, weights the remaining choices by energy and motif recurrence, then selects the cell with the lowest Shannon entropy. It propagates the choice and backtracks on conflicts. The seed and project determine the result. Harmony sets bass and melody pitches in a natural minor scale.

[main.c](main.c) handles GDI and WinMM. [synth.h](synth.h) plays the score. **Exportar WAV** writes 44.1 kHz stereo, 16-bit PCM. Volume, mute and synthesis settings carry into the export. Solo and loop affect monitoring only.

**Exportar C** writes a self-contained C11 header. Allocate two samples per frame for interleaved stereo. For synchronized visuals, use the audio device clock.

```c
#include "composition.h"
static LoomPlayer player;

void render(short *pcm) {
    loom_init(&player, 0);
    for (int i = 0; i < loom_length(&composition); ++i) {
        float stereo[2];
        loom_frame(&player, &composition, stereo);
        pcm[2*i]   = (short)(stereo[0] * 30800);
        pcm[2*i+1] = (short)(stereo[1] * 30800);
    }
}
```

## References

- [Sointu](https://github.com/vsariola/sointu) and [64klang](https://github.com/gopher-atz/64klang) for demoscene synthesis.
- [WaveFunctionCollapse](https://github.com/mxgmn/WaveFunctionCollapse) for entropy, propagation and tile constraints.
