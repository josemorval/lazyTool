# lazyTool · Guía de Samples

Abre **File → Samples** para trabajar sobre una copia. Cada escena dura 12 segundos. **Espacio** reproduce o pausa y **Inicio** vuelve al principio. Guarda con **Ctrl+S**. Los enlaces de la tabla apuntan a los archivos originales.

Selecciona la casilla indicada y pulsa **F1**. En los nodos programables, **Edit HLSL** muestra los comentarios, los controles y un ejemplo que puedes copiar. **F4** muestra el monitor. Pulsa **B** para activar o desactivar una pasada independiente. Si desactivas un generador que alimenta otro nodo, el editor conserva el último grafo válido hasta que restaures su entrada.

## Ejercicios

| Ejemplo | Técnica | Empieza en | Experimento |
|---|---|---|---|
| [01 Fold](01%20Fold%20-%20Parametric%20surfaces.project) | Superficies paramétricas | **A1** | Pon Depth a cero para ver el perfil de base. Recupera el relieve con Ctrl+Z y usa F3 para inspeccionar la malla. En A3, Bands cambia el material sin tocar la geometría. |
| [02 Tide](02%20Tide%20-%20Instances%20and%20indirect.project) | Instancias y descarte | **B3** | B1 hereda la retícula animada de A. Baja Cutoff de 0,36 a 0 y observa cómo B4 dibuja más marcadores. Las gemas de A conservan sus posiciones. |
| [03 Atlas](03%20Atlas%20-%20Texture%20and%20canvas.project) | Texturas y composición | **C1** | Selecciona primero A1 para ver la altura y B1 para ver el papel. Cambia Levels en C1. Los colores y las isolíneas proceden del mismo campo escalar. |
| [04 Prism](04%20Prism%20-%20Image%20post%20and%20snapshot.project) | Imagen antes y después | **A4** | Mueve Split de 0 a 1. La izquierda lee la captura de A2 y la derecha recibe la separación de canales de A3. Selecciona A3 para ajustar Offset. |
| [05 Transit](05%20Transit%20-%20Camera%20curves%20and%20cues.project) | Cámara, curvas y eventos | **A2** | Abre Params y sigue Value → Multiply → Sine → Event → Output. El canal X mezcla pulsos con una onda y el canal Y usa claves. En Timeline compara la spline inicial con el corte a los 7,5 s. |
| [06 Loom](06%20Loom%20-%20Ribbon%20curves.project) | Curvas de cinta | **A2** | Cambia Twists y después baja los segmentos de 360 a 16. A1 crea una semilla por hebra. Width controla píxeles, mientras Amplitude desplaza puntos en el mundo. |
| [07 Comets](07%20Comets%20-%20Analytic%20trails.project) | Estelas analíticas | **A5** | Modifica Seconds y salta en el tiempo. A3 evalúa la órbita en el instante actual y A5 llama a la misma función de A1 en instantes anteriores. |
| [08 Sparks](08%20Sparks%20-%20Particles%20and%20feedback.project) | Partículas y persistencia | **A2** | Aumenta Shutter para alargar las chispas. A1 conserva la edad de cada partícula. B2 integra la posición de las brasas y las recicla cuando salen por arriba. |
| [09 Seeds](09%20Seeds%20-%20Dispatch%20store%20and%20recall.project) | Búferes con nombre | **B2** | Cambia Phase. A2 guarda las semillas antes de moverlas. B1 recupera todas y C1 lee una de cada veinte por índice. Las conexiones siguen la segunda capa. |
| [10 Diffusion](10%20Diffusion%20-%20Iterative%20events.project) | Iteración de eventos | **B2** | Compara 1, 20 y 64 en Iterations. Arriba se dibuja la entrada y abajo la señal suavizada. Go to definition lleva a D1. D2 lee los dos vecinos en cada vuelta. |
| [11 Resonance](11%20Resonance%20-%20Simulation%20history.project) | Historial de simulación | **A5** | Ajusta Seconds y rebobina. El trazo interpola estados almacenados a 90 Hz. En A1 prueba Damping y observa la respuesta después del pico de la curva de fuerza. |
| [12 Arcade](12%20Arcade%20-%20Shadows%20bounce%20and%20fog.project) | Sombras, rebote y niebla | **C4** | Usa B para alternar C4 y después C3. Las sombras de los pilares vienen de C1 y C2. Compara los haces en el aire con el rebote sobre el suelo. |
| [13 Survey](13%20Survey%20-%20Cave%20and%20edge%20scanner.project) | Bordes sobre la cueva | **A3** | Sube Threshold para conservar solo los contornos de mayor contraste. A4 usa la captura original de A2 fuera de la banda móvil. |
| [14 Binary](14%20Binary%20-%20Shared%20draws%20and%20collisions.project) | Una pila, dos dibujos | **D3** | Baja el brillo del borde en el shader compartido. A3 y B3 usan la misma pila de dibujo con dos conjuntos de instancias. A1 simula los contactos y A2 los traduce a color. |
| [15 Culture](15%20Culture%20-%20Feedback%20reaction%20diffusion.project) | Reacción y difusión | **A2** | Pulsa Inicio y Espacio. Compara 2 y 8 iteraciones desde cero. D2 mezcla las dos concentraciones y A2 devuelve el resultado a A1. B4 descarta las celdas inactivas. |
| [16 Afterlight](16%20Afterlight%20-%20Lens%20and%20film.project) | Óptica y acabado | **E1** | Pon Warp y Grain a cero. Inspecciona A2 y B1 por separado. En Viewport aísla Lens optics y DOF only. Compara los ajustes de Post FX con el ejemplo 13. |
| [17 Corona](17%20Corona%20-%20Two%20blooms.project) | Dos blooms | **C3** | Pulsa B en C3 y C4 por separado. Intercambia C4 y C5 para aplicar el segundo bloom después de la curva. |
| [18 Split](18%20Split%20-%20Snapshot%20mix.project) | Ramas y mezcla | **F3** | Examina el filtro que lee la textura guardada en C4. Modifica Speed y Feather. |
| [19 Spectrum](19%20Spectrum%20-%20Shared%20bloom.project) | Bloom compartido | **F2** | Edita el tinte de Extract y aplica con Ctrl+Enter. Usa Make unique en C4 para separar la segunda llamada. |

## Índice de nodos GPU

Cada referencia combina el número del ejemplo y la casilla. Las direcciones K indican claves de cámara.

| Nodo | Ejemplos y casillas |
|---|---|
| Surface | 01 · A1, 02 · A1, 02 · B2, 05 · A1, 07 · A2, 08 · B1, 09 · A4, 09 · B3, 10 · A2, 10 · B4, 11 · A2, 12 · A1, 12 · B1, 14 · D2, 15 · B3, 15 · C2, 16 · C2 |
| Instances | 01 · A2, 02 · A2, 05 · A2, 06 · A1, 07 · A3, 10 · A1, 11 · A3, 12 · A2, 12 · B2, 14 · A2 |
| Transform | 02 · A3, 02 · B3, 09 · A3, 09 · B2, 10 · B3, 10 · D2, 14 · B2, 15 · D2, 15 · B2 |
| Material | 01 · A3, 02 · A4, 05 · A3, 12 · A3, 12 · B3, 14 · D3 |
| Draw | 01 · A4, 02 · A5, 05 · A4, 07 · A4, 08 · B3, 09 · A5, 09 · B4, 10 · A3, 10 · B5, 11 · A4, 12 · A4, 12 · B4, 14 · D4, 15 · C3, 16 · C3 |
| Background | 01 · H1, 02 · H1, 03 · C1, 04 · A1, 05 · H1, 06 · H1, 07 · H1, 08 · H1, 09 · H1, 10 · H1, 11 · H1, 12 · H1, 14 · H1, 15 · H1 |
| Texture | 03 · A1, 16 · A2 |
| Filter | 04 · A3, 04 · A4, 13 · A3, 13 · A4, 16 · E1 |
| Camera | 01 · K1, 02 · K1, 05 · K1, 05 · K2, 05 · K3, 05 · K4, 05 · K5, 06 · K1, 07 · K1, 08 · K1, 09 · K1, 10 · K1, 11 · K1, 12 · K1, 14 · K1, 15 · K1 |
| Load buffer | 02 · B1, 10 · B1, 14 · B1 |
| Simulation | 11 · A1, 14 · A1 |
| Shared HLSL | 07 · A1, 15 · E1 |
| Ribbon | 06 · A2, 07 · A5, 08 · A2, 09 · C2, 11 · A5 |
| Store | 09 · A2, 15 · A3 |
| Recall | 09 · B1, 15 · B1 |
| Dispatch | 09 · A1, 09 · C1, 15 · C1 |
| Feedback | 08 · B2, 15 · A1 |
| Particles | 08 · A1, 16 · C1 |
| Canvas | 03 · B1, 16 · B1 |
| Snapshot | 04 · A2, 13 · A2 |
| Indirect | 02 · B4, 15 · B4 |
| Event | 10 · D1, 14 · D1, 15 · D1 |
| Call | 10 · B2, 14 · A3, 14 · B3, 15 · A2 |
| Cave | 13 · A1, 16 · A1 |
| Directional | 12 · C1, 12 · C2, 14 · E1, 14 · E2 |
| Bounce GI | 12 · C3, 14 · E3 |
| Volumetric light | 12 · C4, 14 · E4 |

## Cómo elegir una técnica

- **Estelas**. Usa 07 si conoces la ecuación de la trayectoria, 08 para trazos cortos a partir de la velocidad y 11 para recuperar una trayectoria simulada al rebobinar.
- **Memoria**. Load buffer lee la salida final de otra columna. Store conserva una etapa intermedia. Feedback conserva datos entre fotogramas. Simulation registra un historial a frecuencia fija.
- **Eventos**. En 10 se repite un cálculo sobre una entrada nueva. En 14 dos llamadas comparten una definición de dibujo. En 15 el cálculo repetido se guarda para el siguiente fotograma. Los eventos de Params en 05 y 16 dependen de clips temporales.
- **Tiempo**. En 08, 15 y 16, Feedback o Particles se reinician al retroceder o al saltar más de 250 ms. Reproduce desde el inicio para apreciar la evolución. En 15 la cantidad de pasos por segundo también depende del rendimiento de la GPU.
- **Post FX**. En 14 y 16 se combinan profundidad de campo, bloom, óptica, mapeo de tonos, color, acabado y muestreo temporal. En equipos lentos baja Temporal samples a 1.
