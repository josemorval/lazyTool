# Loom · primera sesión

Abre build/Loom.exe. La pieza inicial dura 85,33 s a 90 BPM. Sus ocho secciones de cuatro compases llevan seis pistas. Los cambios se oyen al reproducir. Las notas nuevas entran en la siguiente subdivisión. El estilo Umbral toma como referencia la mezcla de Beacon y genera una pieza propia.

## Prueba de tres minutos

1. Pulsa **Espacio**. Haz doble clic en una celda de **Subida** y pulsa **L** para repetir la sección.
2. Prueba los patrones inferiores de **Bombo**. En **Distancia batería**, sube hacia 90 para amortiguar la base y baja hacia 20 para acercarla.
3. En **Melodía**, compara **Larga** con **Ascenso**. Prueba también el botón **S** para escuchar una pista sola. Un clic derecho sobre un bloque que quieras conservar activa el candado. El bajo y la melodía fijados protegen también la armonía de su columna al generar.
4. Arrastra un patrón a otro bloque de la misma fila para copiarlo. El signo **+** indica que el cambio necesita adaptar vecinos libres. Si no encaja se conserva la versión anterior. Los cambios se deshacen en grupo.
5. Arrastra las barras de energía, deja un valle en **Pausa**, sube **Cima** y pulsa **Regenerar**. **Densidad** orienta la actividad de las pistas y **Variación** reduce la tendencia a repetir patrones. Son preferencias, así que los candados y las restricciones tienen prioridad.
6. Compara los estilos. **Umbral** favorece batería lejana y frases largas. **Órbita** acelera y favorece arpegios. **Bruma** reduce la percusión y alarga la reverberación. Los estilos restablecen los parámetros globales y conservan los patrones fijados. Guarda versiones como proyectos .loom.

## Controles

| Tecla | Acción |
|---|---|
| Espacio / Inicio | Play o pausa / detener y volver al comienzo |
| Flechas / L | Seleccionar / repetir la columna elegida |
| R / G | Variar el bloque / regenerar el conjunto |
| F / clic derecho | Fijar o liberar |
| M / S | Silenciar / escuchar en solo |
| Ctrl+Z / Ctrl+Y | Deshacer / rehacer |
| Ctrl+O / Ctrl+S | Abrir / guardar |
| Mayús y botones de BPM | Cambios de cinco BPM |

Pulsa la regla de tiempo para saltar a otra parte. Cada columna dura de uno a ocho compases de 4/4. Los controles de volumen, silencio y síntesis se exportan. Solo y Bucle son de escucha. La posición del filtro de batería, la reverberación y los armónicos afectan al conjunto.

## Cómo genera

Cada celda empieza con un conjunto de seis posibilidades. El motor elimina patrones incompatibles entre vecinos horizontales y entre capas. Por ejemplo, la batería más cargada necesita bombo. Los pesos incorporan la energía y los retornos de motivos. El motor elige la celda con menos entropía de Shannon, sortea un patrón, propaga y retrocede si encuentra una contradicción. La armonía determina las alturas del bajo y la melodía dentro de una escala menor natural. La semilla y el proyecto hacen reproducibles las decisiones.

El modelo usa reglas escritas a mano y ocho secciones iguales. La curva de energía actúa al regenerar. El dibujo de cada celda representa el patrón. Las notas concretas dependen del acorde. La generación se hace en el editor, sin red ni modelos externos.

## Código y exportación

Compila con build_loom.bat desde la raíz en Windows con Visual Studio C x86 y Windows SDK. Las fuentes se distribuyen en src/loom. main.c controla la interfaz GDI y el audio WinMM, collapse.h resuelve el arreglo y synth.h contiene el reproductor. El formato de proyecto binario LOOM01 está pensado para esta compilación.

**Exportar WAV** escribe la mezcla completa a 44,1 kHz, estéreo de 16 bits. **Exportar C** guarda una cabecera autocontenida con la partitura y el sintetizador en C11. El siguiente ejemplo genera PCM intercalado. Para una intro, usa el reloj del dispositivo de audio para sincronizar la imagen. Mide el tamaño de la compilación final si tienes un límite de bytes.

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

## Referencias

- [Sointu](https://github.com/vsariola/sointu) ofrece un tracker, un sintetizador modular y un compilador de canciones para intros.
- [64klang](https://github.com/gopher-atz/64klang) es otra referencia de síntesis para la demoscene.
- [WaveFunctionCollapse](https://github.com/mxgmn/WaveFunctionCollapse) describe la selección por entropía, la propagación y las restricciones entre teselas.
