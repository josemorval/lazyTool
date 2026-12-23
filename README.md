# lazyTool · editor de demos DX11

Abre **build/lazytool.exe**. El editor arranca con una copia de **Halo** en el segundo 2,24, pasado el fundido. Espacio reproduce o pausa. Inicio vuelve al principio. Ctrl+O abre una escena. Los proyectos, las plantillas y los reproductores comparten el mismo grafo visual. El formato único es STRATA11.

## Exportar una demo

En **Export demo > Playback** elige el comportamiento del ejecutable. **Interactive** siempre repite la escena. Sin controles puedes repetirla, cerrar al terminar o mantener la pantalla negra hasta pulsar **Esc**. La tecla **Esc** cierra el reproductor en cualquiera de los modos.

| Tecla en modo interactivo | Acción |
| --- | --- |
| 1 | Imagen final |
| 2 | Color de escena antes de la cadena óptica |
| 3 | Profundidad |
| 4 | Bloom, si el proyecto incluye esa etapa |
| 5 | Malla superpuesta a la imagen |
| Espacio · R | Pausar o continuar · Reiniciar |
| F | Mostrar u ocultar tiempos y FPS |
| H o F1 | Mostrar u ocultar la ayuda |

El panel muestra el tiempo de la escena, los FPS presentados y los milisegundos medios por fotograma. Actualiza la media cada medio segundo e incluye la sincronización vertical. En pausa el reloj se detiene y el contador sigue midiendo el render. El modo de malla usa una sola muestra por fotograma.

## Aftershock y emisores de partículas

Abre [Aftershock Emitters](projects/Aftershock_Emitters.project) en **build/lazytool.exe**. Pulsa **Inicio** y **Espacio**. El plano cambia en 4,70 s. También puedes abrir la [demo autónoma](build/demos/Aftershock_Emitters.exe) o ver el [render de 10 segundos](build/exports/Aftershock_Emitters.mp4). El vídeo recorta los fundidos automáticos de los extremos. La escena original [Surge](projects/Aftershock_Surge.project) sigue disponible.

### Reutilizar un emisor

En **File > Templates > Particle Stage** encontrarás [un ejemplo pequeño](templates/Particle%20Stage.project) con un pulso cada 2,4 s. La columna C emite humo y la D emite chispas. Para empezar, cambia la gravedad en D3, el tamaño inicial en D2 y la longitud de las estelas en D1. Comprueba el efecto en el segundo 1,4.

| Etapa | Función |
| --- | --- |
| Surface | Con `// @billboard` en la primera línea, XY mira a la cámara y `item.angle` gira la tarjeta en radianes. |
| Particles | Ajusta el recuento en el inspector. Con `// @analytic` en la primera línea, calcula el estado desde el ID y el reloj absoluto en cada muestra. Esta variante usa el camino sin historial y no ofrece `dt` ni `reset`. Sin la directiva se mantiene la simulación con historial. |
| Transform | Convierte semillas y edad en posición, tamaño, orientación y emisión. |
| Material | Selecciona la mezcla con **Composition**. Devuelve RGB lineal y asigna `particleOpacity` entre 0 y 1 en las capas transparentes. |
| Draw | Usa la malla, el buffer de instancias y el material activos en esa columna. |

### Orden de composición

Las columnas se procesan de izquierda a derecha y cada columna de arriba abajo. Dibuja primero todos los sólidos. La primera malla transparente guarda una copia del color y la profundidad de la escena. El resto de materiales transparentes comparte esa copia. Todos comprueban profundidad sin escribir en ella. Coloca el humo lejano antes del cercano, ya que el motor no ordena automáticamente las partículas para la mezcla alfa.

- **Opaque** escribe color y profundidad.
- **Additive** suma RGB multiplicado por la opacidad. Úsalo para chispas y destellos.
- **Alpha** interpola con el fondo. El shader entrega el color sin premultiplicar.
- **Premultiplied** recibe RGB ya multiplicado por la opacidad. Admite emisión adicional, como en E3.

En un material transparente, `softParticle(0.35)` devuelve una máscara de intersección sobre 0,35 unidades de profundidad de cámara. `particleBackground(offsetUV)` lee el fondo previo a la primera transparencia con un desplazamiento en UV. E3 lo usa para refractar el suelo y las rocas desde dos cilindros. Para desplazar un emisor entre proyectos, incluye las funciones compartidas que use.

### Mapa de Aftershock Emitters

| Celdas | Qué editar |
| --- | --- |
| A1 y A2 | Tiempos y posiciones de los cinco golpes, ruido y funciones de emisión. |
| A3 y A5 | Cielo y obturador de cámara. A5 es el único filtro personalizado de pantalla completa. |
| B, C y D | Suelo con dos velocidades radiales, esferas y rocas opacas. |
| E1–E14 | Refracción, polvo con frenado y ceniza tras los impactos. |
| F1–F23 | Cuatro emisores independientes de iones, chispas bajas, chorros de oro y fragmentos luminosos. |
| G1–G17 | Columnas de luz, dardos, ondas sobre el suelo y cintas de lanzamiento. |
| G19–G27 | Nubes luminosas y halo del núcleo. |
| H | Óptica, bloom y color final. |

Para recompilar el editor usa `build_editor.bat`. Para generar la demo desde la raíz del proyecto usa `build\lazytool.exe --compile projects\Aftershock_Emitters.project`. Usa un editor compilado con estas extensiones para abrir los proyectos que las emplean.

## Cistern · el atrio

Abre [Cistern.project](projects/Cistern.project) con **Ctrl+O** y pulsa **Espacio**. Un solo plano de 28 segundos asciende por el hueco de una cisterna de ocho niveles. Las lámparas se encienden al inicio y pierden intensidad brevemente hacia el segundo 15. El circuito de las galerías se mantiene encendido.

- [Vídeo](build/exports/Cistern.mp4) a 1920 × 1080 y 30 fps. El editor y el [ejecutable](build/demos/Cistern.exe) trabajan a 1280 × 720.
- [Vista vertical](build/exports/Cistern.png) de 1440 × 2016, renderizada con otra cámara. El ojo está en (−0,68, −1,62, 1,11), con radio 3,36, azimut 2,79, altura relativa −6 y lente 1,21. El encuadre vertical usa una compilación auxiliar de exportación.

| Nodo | Qué ajustar |
|---|---|
| A1 · Shaft plan | Define las dimensiones y la posición de las luces. La función circuit controla el encendido. |
| A2–A3 | Generan 256 piezas y publican sus centros y semiejes en solid. |
| B1–B2 y C1 | Calculan y guardan la luz por cara. Se trazan segmentos hacia las lámparas y 16 direcciones de oclusión por punto. Al modificar la estructura o las luces, vuelve al inicio desde otro instante para regenerar el atlas. |
| C2 y C4 | Edge radius ajusta los biseles. Age mezcla desgaste, juntas, marcas de tirantes y escurrimientos. Key light y Gallery fill permiten separar las dos contribuciones de luz. Bounce es una aproximación ambiental. |
| D1–D4 y E1–E7 | Tuberías esmaltadas, bridas, luminarias y soportes. |
| F3 y G4 | Grate width controla la rejilla superior. Mist y Bloom ajustan la profundidad y los halos. |

El cálculo de luz usa cajas sin bisel como aproximación de las vigas. Los conductos laterales simulan profundidad en el material. Al retroceder o saltar más de 250 ms, Feedback recalcula las muestras, lo que puede provocar una pausa breve. Para mejorar la fluidez en equipos lentos, reduce **GPU → Find FX → Shutter & iris → Temporal samples** de 3 a 1.

## Landline · recorrido de invierno

Abre [Landline](projects/Landline.project) con **Ctrl+O**. Usa **Espacio** para reproducir o busca cada corte en Timeline. Las cinco imágenes de `idea/` sirven de referencia visual. Los modelos y las texturas se generan en la GPU. El proyecto funciona sin los JPG. El [vídeo de referencia](build/exports/Landline.mp4) dura un minuto y la [demo independiente](build/demos/Landline.exe) se reproduce en bucle.

| Tiempo | Plano | Dónde editar |
|---|---|---|
| 00–12 s | Bosque nevado | B1 coloca los troncos, C2 y C3 forman las ramas, D2 y D3 distribuyen la hierba. |
| 12–24 s | Carretera del tendido eléctrico | B1 define la separación de los postes y la caída del cable. B2 y B4 generan el relieve y la nieve. |
| 24–36 s | Puente de acero | C1 repite las diagonales y las farolas. A6 controla manchas, juntas e intensidad de los focos. |
| 36–48 s | Canal y escalinata | D1 construye la ciudad. A4 refleja su geometría bajo el plano del agua y E4 ondula la imagen reflejada. |
| 48–60 s | Ascenso por el atrio | La función tower de D1 monta las plantas alrededor del hueco. Las claves Shaft y Signal definen el giro de cámara. |

Para ajustar el ambiente empieza por **E1** (nubosidad y viento), **E2** (luz y sombras) y **E5** (niebla, halos y nieve). Los cinco planos comparten el material y el sistema de vigas. A2 calcula los extremos, A3 los guarda en el búfer parts y A4 extruye cada sección. La función place de A1 cambia de escenario cada 12 segundos. Si cambias la duración de un plano, coordina ese cambio con las claves de cámara y el fundido de E5.

## Colección de ejemplos

En **File → Samples** hay 16 escenas de 12 segundos. Se abren como una copia sin nombre. Pulsa **Espacio** para reproducir, **Inicio** para reiniciar y **Ctrl+S** para guardar tu versión. Para localizar un nodo o seguir los ejercicios abre la [guía de Samples](samples/README.md). El [vídeo índice](build/exports/lazyTool-Samples.mp4) muestra un fragmento de cada escena en el orden del menú.

El código del motor, el editor y sus dependencias están en `src/`. La carpeta oculta `.build-cache/` conserva el diseño de ventanas, los registros y los archivos intermedios. Para abrirla, escribe su ruta en la barra del Explorador.

## Plantillas

**File > Templates** crea un documento sin nombre desde cualquier archivo .project de la carpeta templates. Ctrl+S pide un destino nuevo. También puedes abrir la plantilla directamente con Ctrl+O para modificar su archivo original.

- **Chiaroscuro** usa dos luces direccionales con sombras y un rebote de color en una galería.
- **Fluid 2D** reconstruye una superficie continua de agua sobre las partículas de un depósito que se inclina.
- **Fluid 3D** muestra esferas que cambian de color con la presión en una caja giratoria.
- **Halo** combina anillos, partículas, una cámara animada y una curva de exposición.
- **Filaments** usa partículas persistentes y texturas intermedias.
- **Gravity** muestra esferas con simulación física y enfoque animado.
- **Trails** sigue las trazas de las partículas en una cámara oscura.

## Caldera

Abre **projects/Caldera.project**. La versión de 68 segundos mantiene la cámara dentro de la caja hasta el segundo 7. El exterior se organiza en cinco anillos de 64 compuertas. En el segundo 19 volvemos a la caja negra. La cámara sube en el 28 y sigue el descenso en el 44.

- **A1** controla el tamaño relativo, el calendario de salidas y la trayectoria de la negra. **A2** integra los contactos en planta de 320 bolas a 90 Hz. La altura la determinan la rampa y la cubeta.
- **D3** permite separar Specular y Sky reflection. La luz interior depende de la apertura. **G5** calcula la dispersión de la luz que cruza la rendija.
- **H2** actualiza 15 769 partículas sobre 72 bandas y un punto central. Swirl, Wave, Displacement y Radius controlan la corriente, la ondulación, el desplazamiento y el tamaño. Las partículas reaccionan a las bolas grandes y a sus vecinas de banda. El modelo aproxima una superficie fluida. Los discos de H3 reconstruyen la normal de cada esfera por píxel. Al saltar por la línea de tiempo se reinicia la memoria local de Feedback.
- El vídeo silencioso y la propuesta de producción larga se encuentran en **build/exports/Caldera.mp4** y **build/exports/Caldera-Guion.pdf**. Las cuerdas y las telas pertenecen al guion de la versión larga.

## Confluence

Abre **projects/Confluence.project**. La cámara comienza en la caja de la esfera negra. En el segundo 15 se ve la explanada, en el 35 regresa a la caja y en el 52 empieza la órbita aérea. El plano final comienza en el 71. Hay 32 cajas activas, 48 de fondo y 64 bolas en la cubeta antes de las llegadas.

- **A1** define carriles, compuertas, pendientes y la trayectoria de la bola negra en routeZero. **A2** calcula contactos en planta a 90 Hz, con aceleración en pendiente, resistencia, guiado y corriente. El cuenco fija la altura de rodadura. Las ondas y la corriente aproximan el movimiento de un líquido.
- **B** construye las cajas y **C** las rampas y obstáculos. **D** dibuja las esferas. **E** combina el suelo y los charcos con reflejos del cielo y de otras bolas. **F** distribuye el polvo.
- **G5** es un nodo **Volumetric light** personalizado. Scatter controla la luz que entra por la puerta, Mist la calima exterior y Ray samples la calidad. El haz utiliza la abertura de la puerta y la sombra de la esfera. Para crear haces en otros proyectos añade un nodo nuevo con ese nombre y una luz Directional con sombras. El shader predeterminado usa los mapas de sombras y la profundidad de escena.
- El vídeo de revisión está en **build/exports/Confluence.mp4**. Tanto el vídeo como el reproductor son silenciosos.

## Relay

Abre **projects/Relay.project** en lazyTool. Una cámara orbital recorre 76 segundos de pases. Dos cajas intercambian bolas, se completa un anillo de ocho, después se forman dos torres y finalmente dos estanterías de nueve cajas cada una. La última devolución vuelve al encuadre inicial.

- A1 contiene la coreografía. Cada entrada de route establece salida, duración, origen y destino. Los arcos siguen una gravedad de 9,81 unidades/s² y un impulso de rebote ajustado para alcanzar la caja opuesta. Las bolas no chocan entre ellas.
- A3 controla el ángulo de apertura, el retroceso y la luz de aviso con Swing, Recoil y Glow. B2 coloca las bolas. C2 despliega las baldas y D3 dibuja las señales de impacto.
- Shots controla la órbita continua y la altura de la cámara. El reproductor es silencioso. La mezcla de efectos de sala del vídeo se añade fuera del motor.

## Nombres y ayuda de los shaders

Selecciona un operador y edita **Stage name** en el inspector. Para las cámaras usa **Shot name**. El nombre describe la función de la etapa y puedes cambiarlo sin modificar los identificadores que usa HLSL.

Abre **Example and shader inputs** en el panel de shader. **Copy example** copia el ejemplo comentado al portapapeles y conserva tu código. Para dejar una pista específica en un shader, añade una línea como `// @help Increase the grid overlay to inspect each cell.` tras las directivas iniciales.

## Cinder · humo 3D con presión iterativa

Abre [Cinder.project](projects/Cinder.project) con **Ctrl+O**, pulsa **Inicio** y después **Espacio**. La cámara rodea la columna durante 22 segundos. El vídeo de referencia está en `build/exports/Cinder.mp4` y la demo independiente en `build/demos/Cinder.exe`. Cinder parte de Smoke_Trinity_128. Los originales siguen disponibles.

### Cómo leer el grafo

Sigue la columna A hacia abajo. Para editar el solver pulsa **Go to definition** en A3 y abre el shader de D2. **Example and shader inputs** muestra un ejemplo de difusión unidimensional que puedes copiar para experimentar en otro evento.

| Nodo | Qué hace | Qué probar |
|---|---|---|
| A1 · Voxel tools | Convierte entre índices, coordenadas de celda y espacio de la escena. Contiene la interpolación trilineal y el ruido. | Si cambias SMOKE_SIDE, cambia también la cantidad de elementos de A2 a ese número al cubo. |
| A2 · Advect and inject | Feedback transporta velocidad, hollín y calor. Retrocede por el campo con RK4, limita la corrección de densidad al rango local y añade flotabilidad y confinamiento de vorticidad. | Baja Vorticity para aislar el efecto de Buoyancy. Dissipation controla cuánto tarda en desaparecer el hollín. |
| A3 · Solve pressure | Call repite el evento D1. D2 calcula la divergencia en la primera pasada, relaja la presión y resta su gradiente en la última. El resultado alimenta el próximo paso de A2. | Compara 1, 4 y 18 en Iterations desde el mismo inicio. Con 1 se omite la corrección. Con 18 hay 17 barridos de Jacobi y una proyección. |
| A4 · Erode wisps | Modula la densidad visible con ruido en varias escalas, después de guardar el estado físico. | Desactiva A4 con B para distinguir los remolinos simulados del detalle de sombreado. |
| A5 y A6 | Calculan la transmisión hacia dos luces por vóxel y publican el campo como buf_smoke. | Cambia ShadowStrength en A5. La iluminación del volumen se consulta en C2. |
| B1 a B4 | Sitúan el plano y filtran el damero según la huella de cada píxel. B3 traza una sombra a través de la densidad desde el suelo. | Prueba Tiles y Shadow. El resplandor del emisor en las baldosas es una aproximación artística. |
| C1 y C2 | El fondo y el raymarching combinan dispersión direccional, absorción y emisión por temperatura. El rayo se recorta contra el suelo y termina al agotarse la transmisión. | Baja Extinction para ver el interior. Prueba 112 muestras en vez de 224 si el render va lento. |

Cada uno de los 128³ vóxeles ocupa 32 bytes. En el solver, pos representa la velocidad, size la densidad, color.xyz el calor, la presión y la magnitud del rotacional, y angle la divergencia. A5 reutiliza angle y color.z para las luces. La presión está escalada para trabajar en unidades de celda. La divergencia hacia atrás y el gradiente hacia delante producen el mismo laplaciano discreto que resuelve D2. El techo está abierto.

La simulación evoluciona con el tiempo entre fotogramas, con un paso máximo de 40 ms. Al retroceder o saltar más de 250 ms, A2 inicializa una columna con un anillo de vórtice. Para comparar cambios de forma reproducible exporta desde cero a 25 fps. El resultado en directo puede variar con la velocidad de la GPU. El rebote de luz es aproximado y el brillo usa el calor como guía visual.

## Fluidos sobre rejillas

En **File > Templates**, abre una de estas tres escenas de 18 segundos y pulsa Espacio. Las resoluciones son pequeñas para estudiar cada paso del cálculo en un único grupo de GPU.

- **FLIP 3D** transfiere momento entre 512 partículas y una rejilla de 8 × 8 × 8. En A1 prueba **FLIP ratio** a 0 para ver cómo PIC suaviza el movimiento y luego a 0,94 para conservar más inercia.
- **Grid 2D** transporta dos tintes por una malla fija de 40 × 24. Activa **Grid overlay** en A2 y sube **Speed view** para comparar la velocidad con el movimiento del tinte. En A1 cambia **Swirl**.
- **Smoke 3D** simula velocidad, temperatura y densidad en 10 × 10 × 10 celdas. Aumenta **Crosswind** en A1 para inclinar la columna. A3 recorre el volumen con raymarching. Baja **Curl detail** para ver la estructura de la rejilla y ajusta **Extinction** para cambiar la opacidad.

## Fluidos y fractura

Abre **File > Templates > Fluid 2D** o **Fluid 3D** y pulsa Espacio. Ambas duran 18 segundos. En A1 puedes ajustar Gravity, Stiffness, Viscosity y Rotation. Los dos solvers de ejemplo calculan densidad SPH por suma de vecinos, presión por compresión y viscosidad relativa. Los 256 elementos se integran en coordenadas del recipiente. Son ejemplos visuales en unidades de escena, con una simplificación del contacto con las paredes.

En 2D, A2 reconstruye densidad, presión y velocidad en una textura. A3 añade espuma y el borde del tanque. En 3D, A3 transforma las posiciones de vuelta a coordenadas de mundo. El azul indica presión baja, el cian presión intermedia y el naranja y rojo compresión alta. Ajusta Pressure gain en Curves para cambiar la escala de color.

Abre **projects/Faultline.project** con Ctrl+O. La demo dura 90 segundos y tiene 15 planos. Durante los primeros 25 segundos la cámara recorre una tela de cobre. A1 simula 17 × 17 puntos con cinco anclajes, tensión, viento y contactos. B1 interpola los pliegues con una superficie B-spline cúbica de 128 × 128 subdivisiones.

En el segundo 25 empiezan a aparecer las armaduras de acero de la columna G. Los tres pilares se rompen a los 43, 56 y 69 segundos. A1 simula el movimiento de 216 fragmentos precortados con contactos esféricos aproximados. La separación está programada, y tanto el giro como la flexión del acero se calculan de forma procedural. A4 modifica las normales con ruido de varias escalas para representar el árido y los poros. La columna D añade 1056 esquirlas.

En los segundos 16, 42 y 68, el barrido de líneas forma parte de los materiales A4 y B3. Ajusta Wire gain en Curves o edita la función wireSweep de E1. El efecto se exporta sin activar F3.

En el editor de shaders, **Example and shader inputs** muestra ejemplos y variables. Añade una línea con // @help para explicar un shader concreto y // @params para nombrar sus cuatro controles, separados por barras verticales. En Surface, // @flat en la primera línea calcula normales por triángulo. En Simulation, define BALLS como un entero entre 1 y 1024, mantén los dos float4 por elemento y usa un grupo de trabajo a 90 pasos por segundo.

## Luces y sombras

En **File > Templates > Chiaroscuro**, E1 controla la luz cálida, E2 el relleno frío y E3 el rebote. Selecciona un nodo y pulsa **B** para desactivarlo o reactivarlo. La versión compilada de esta plantilla está en `build/demos/Chiaroscuro.exe`. Para regenerarla usa `--compile templates/Chiaroscuro.project`.

- Añade **Directional** desde **Lighting** en el menú contextual de una celda GPU. Admite dos luces globales. Ajusta azimut, elevación, intensidad y color. Una elevación baja alarga las sombras. **Shadow strength** a cero omite el mapa de esa luz. **Shadow softness** regula el filtrado. **Shadow width** define la anchura del mapa ortográfico de 1536 × 1536 centrado en el origen. Reduce la anchura para ganar detalle o amplíala si faltan sombras en los extremos.
- Las luces modulan el color calculado por los materiales de **Draw** e **Indirect**. Para empezar prueba un material que devuelva solo el color de la superficie. Los fondos, Ribbon y la cueva procedural mantienen su iluminación propia.
- Añade un **Bounce GI** antes de los filtros para estimar luz indirecta en pantalla. El pase lee la profundidad y el color HDR visibles, calcula el rebote a media resolución y reconstruye los bordes según la profundidad. **Reach** regula el alcance, **Color bleed** la transferencia de color y **Highlight limit** limita la contribución de luces intensas. Las superficies ocultas o fuera de cámara no contribuyen al rebote.

## Cámara

La navegación del visor pausa la reproducción y abre una vista libre. El proyecto conserva sus planos hasta que pulses **Key view**. Si ya hay una clave en ese instante, se actualiza. **Esc** o **Back to shot** vuelve al plano animado. **+ Camera** captura el encuadre interpolado cuando estás en la cámara de la demo.

| Gesto en el visor | Acción |
|---|---|
| Botón derecho y ratón | Mirar desde la posición actual |
| Derecho + W/A/S/D | Avanzar, desplazarse a los lados y retroceder |
| Derecho + Q/E | Bajar y subir en vertical |
| Derecho + rueda | Ajustar la velocidad de vuelo. Mayús la multiplica por cuatro |
| F o doble clic sobre una superficie | Centrar la vista y fijar el punto de órbita |
| Arrastre izquierdo | Orbitar a distancia constante |
| Arrastre central o Alt + derecho | Desplazar el encuadre en el plano de pantalla |
| Rueda | Acercarse o alejarse del punto de órbita |

Arrastra el punto de una cámara en la pista Camera para cambiar su tiempo. Selecciónalo para ajustar radio, azimut, altura, lente, objetivo XYZ y enfoque en Inspector. **Shots** salta a una clave concreta. El selector **To next key** define la transición que sale de esa clave. **Hold** mantiene el encuadre hasta el corte, **Linear** interpola los parámetros a velocidad constante y **Spline** usa interpolación cúbica suave sin sobrepasar los valores de cada tramo. Para una vuelta completa suma 6,283 al azimut en radianes.

## Curvas de parámetros

Selecciona **Curves** y una de las once salidas. El asterisco identifica salidas animadas. Pulsa **+ Key** para capturar el valor actual o haz doble clic en la gráfica. Arrastra los puntos en tiempo y valor. La barra permite ajustar el valor exacto y el modo de salida de la clave. Clic derecho sobre un punto para eliminarlo.

Una curva reemplaza la salida de Params mientras tenga claves. Mantiene el valor de los extremos fuera del intervalo. Al quitar el último punto se recupera la señal de Params. Hay hasta 1024 puntos repartidos entre las curvas y 512 claves de cámara por escena. En **Events** permanecen los clips Rise, Pulse y Fall.

## Proyectos independientes

| Proyecto | Escena | Reproductor compilado |
| --- | --- | --- |
| projects/Caldera.project | Cinco anillos de compuertas y foso de partículas | build/demos/Caldera.exe |
| projects/Confluence.project | Esferas, rampas, luz volumétrica y sumidero | build/demos/Confluence.exe |
| projects/Relay.project | Pases entre cajas con puertas, torres y estanterías | build/demos/Relay.exe |
| projects/Faultline.project | Fractura, tela y barridos de malla | build/demos/Faultline.exe |
| projects/Marea.project | Escena de dos minutos, misma imagen que Abyss | build/demos/Marea.exe |
| projects/Abyss.project | Escena de dos minutos | build/demos/Abyss.exe |
| projects/Prisma.project | Seis movimientos visuales | build/demos/Prisma.exe |
| `projects/FluxEvents.project` | Dos llamadas al bloque Glow | `build/demos/FluxEvents.exe` |
| `projects/Flux.project` | Nudo de filamentos y partículas persistentes | `build/demos/Flux.exe` |
| `projects/Chamber.project` | Cámara de partículas monocromática y trazas de contacto | `build/demos/Chamber.exe` |
| `projects/Vesper.project` | Grafo GPU editable, anillos y luces | `build/demos/Vesper.exe` |
| `projects/Orbital.project` | 48 esferas, contactos PBD, cielo y nubes | `build/demos/Orbital.exe` |
| `projects/Strata.project` | Cubos metálicos, erosión, cueva y reflejos | `build/demos/Strata.exe` |

Desde la raíz, ejecuta `build_editor.bat` con Visual Studio y las herramientas de C++ para x86 instaladas. Abre `build\lazytool.exe`. El editor usa Dear ImGui con docking y Direct3D 11. Para recompilar ImGui tras modificar sus fuentes, elimina únicamente `.build-cache\ui\imgui.lib` antes de compilar.

En **Viewport**, activa **Wireframe** con **F3** y ajusta **Alpha** para ver la triangulación sobre cualquiera de las vistas. Las líneas respetan la profundidad y se dibujan después del postproceso. El modo es local al editor y no se guarda en los proyectos ni se exporta al compilar.

## PRISMA y ayuda contextual

**F1** o **Help** abre la ventana acoplable. Sigue al operador seleccionado en GPU o Params. Para consultar otro tema usa el desplegable y vuelve con **Follow selection**.

| Tiempo | Movimiento | Qué probar |
| --- | --- | --- |
| 0–15 s | Carretera de color | A3, Spread controla la anchura de las bandas. |
| 15–30 s | Órbitas | A1 contiene la paleta y las funciones compartidas. |
| 30–45 s | Paneles de cristal | C2 y D2 llaman a Prism. Cambia la saturación en A2. |
| 45–60 s | Pliegues | F1 guarda el color antes del filtro F2. |
| 60–75 s | Cintas | E2 controla el ancho y la torsión de las cintas 3D. |
| 75–90 s | Retorno | Observa la transición del degradado a las seis bandas iniciales. |

## Edición de bloques

El menú **Edit** permite deshacer y rehacer hasta 64 cambios del proyecto con **Ctrl+Z** y **Ctrl+Y** o **Ctrl+Mayús+Z**. Arrastrar un control cuenta como una sola edición. Guardar conserva el historial y abrir otro proyecto lo reinicia. Mientras escribes en un campo, los atajos de texto se aplican al campo.

| Acción | Control |
|---|---|
| Añadir o quitar una celda de la selección | Ctrl + clic |
| Seleccionar un rectángulo | Mayús + clic o arrastrar desde una celda vacía |
| Añadir un rectángulo | Ctrl + Mayús + clic |
| Mover la selección | Arrastrar cualquiera de las cajas seleccionadas |
| Seleccionar todos los operadores | Ctrl+A |
| Copiar o cortar operadores | Ctrl+C o Ctrl+X |
| Pegar desde la celda seleccionada | Ctrl+V |
| Duplicar una selección | Mantener Ctrl al soltarlo en una celda vacía |
| Intercambiar dos operadores | Arrastrar un operador sobre otro |
| Desactivar toda la selección o reactivarla si ya está desactivada | B |
| Eliminar los operadores seleccionados | Supr |

Estas acciones funcionan en GPU y Params. Puedes mover un bloque sobre parte de su posición anterior. El contorno rojo indica que el bloque no cabe, invade una llamada o choca con otra caja. En ese caso el movimiento se cancela.

Para pegar, selecciona la celda donde irá la esquina superior izquierda del bloque y pulsa Ctrl+V. Se mantienen los huecos. Si alguna caja sobrescribiría otra, el pegado se cancela y puedes elegir otro destino. El portapapeles se conserva al abrir otro proyecto y se usa en el mismo tipo de panel. Al duplicar definiciones con nombres ocupados, el editor renombra la copia y actualiza las referencias internas del bloque.

## Eventos reutilizables

Abre **FluxEvents**. A1 define **Glow** con Surface, Material e Indirect debajo. B2 y C2 llaman a Glow con dos entradas distintas. Cambia el material de A3 para modificar ambos dibujos. Selecciona una llamada para inspeccionar la escena acumulada al final de esa pila.

1. Añade **Event** con el botón derecho y asigna un nombre único. La pila abarca los nodos consecutivos inferiores hasta el primer hueco, otro Event o el final de la columna.
2. Añade **Call** fuera de la definición. Elige el evento en el inspector. La primera operación ocupa la casilla de Call. Deja una casilla libre debajo por cada operación activa adicional. Los pasos en violeta se pueden inspeccionar y editar desde la definición.
3. Al compilar, cada llamada se expande en su columna. La definición por sí sola no se ejecuta. La llamada se evalúa cada fotograma en las fases habituales del motor. No hay llamadas anidadas ni disparo temporal. Los nombres de recursos siguen siendo globales.

Los eventos de Rise, Pulse y Fall de la línea de tiempo siguen siendo independientes.

### Repetir un evento de cálculo

1. Crea un **Event** y coloca uno o varios **Transform** consecutivos debajo. En otra columna añade **Instances** o **Feedback** y después **Call**. Escoge el evento y ajusta **Iterations** entre 1 y 128. Reserva espacio para una sola copia de la pila.
2. En cada vuelta se ejecuta la pila completa en orden. Cada Transform lee en `source` la salida anterior y escribe `item`. La GPU alterna dos búferes. El siguiente despacho ve el campo completo, incluso entre grupos de hilos. `loopIndex` comienza en cero y `loopCount` contiene el número de vueltas.
3. Activa **Write back to Feedback** para conservar el último resultado entre pasos. Call debe estar justo debajo de Feedback. Al pausar, el editor reutiliza ese resultado. Sin esta opción, solo lo reciben los nodos siguientes. En ambos casos las iteraciones trabajan en el mismo instante de la escena.
4. Si necesitas otras operaciones como Draw o Store, colócalas después de la pila repetida. Los eventos de una sola ejecución sin escritura en Feedback siguen admitiendo las demás operaciones. El coste crece con el número de vueltas y de nodos. El monitor agrupa el tiempo de la pila iterativa en la primera casilla.

## Lienzo GPU y vista previa

Haz clic derecho en una casilla para añadir o sustituir un operador. El inspector y la ayuda de **F1** usan los mismos grupos. Pasa el ratón por un operador para leer su función. Las cámaras se añaden desde la línea de tiempo.

| Grupo | Operadores |
|---|---|
| Geometry | Surface, Instances, Transform, Ribbon |
| Rendering | Material, Draw, Indirect, Background, Cave |
| Images & filters | Texture, Canvas, Snapshot, Filter |
| Lighting | Directional, Bounce GI, Volumetric light |
| Simulation | Simulation, Feedback, Particles |
| Compute & buffers | Dispatch, Store, Recall, Load buffer |
| Events & code | Event, Call, Shared HLSL |

El fondo punteado conserva las posiciones A–H y el orden del proyecto. Los nodos rectangulares se tocan y cada marco identifica una familia de operadores. Pasa el ratón por un hueco para ver su dirección y pulsa el botón derecho para añadir un operador. Usa el botón central para desplazarte, Ctrl + rueda para cambiar el zoom y Fit para encuadrar los nodos.

Al seleccionar un nodo, **Node preview** muestra la textura o el estado acumulado de la escena hasta ese pase, antes del postprocesado final. Pasa el ratón sobre la miniatura para ampliarla. Para los buffers se proyectan hasta 1024 posiciones de la página en curso. Pulsa XY, XZ o YZ para cambiar de plano. Al pasar el ratón sobre un punto aparecen su índice, posición y tamaño. Para examinar otras páginas usa F4. Los materiales y superficies se ven en el pase que los dibuja.

Arrastra el logotipo o la zona del nombre del proyecto para mover la ventana. Haz doble clic ahí para maximizar o restaurar. Los controles de ventana están a la derecha.

## GPU Monitor

Abre **Flux**, pulsa **F4** o elige **View > GPU Monitor**. La ventana se puede acoplar y sigue la selección del panel GPU.

- En **A2** encontrarás 24 576 instancias. **Page** recorre el búfer en grupos de 1024. Cada fila ocupa 32 bytes e incluye posición, tamaño, color y ángulo en radianes. La memoria indicada corresponde a los elementos activos. En **Indirect** se muestra la entrada antes de compactar.
- En **A1** puedes ver la paleta de Canvas y en **C5** la captura HDR de Snapshot. También puedes seleccionar Texture. La vista directa no aplica el postprocesado del visor y puede saturar los valores superiores a 1.
- **GPU timings** mide en milisegundos los pases de GPU, incluida la composición final. Pulsa una fila para seleccionar su celda. Las barras se comparan con el pase más lento de la muestra. Surface y Material se miden dentro del dibujo que los usa. La suma excluye la interfaz, el modo de malla y el trabajo fuera de los pases medidos.

Las lecturas se recogen en fotogramas posteriores. Los valores pueden ir ligeramente por detrás del visor. Si falla la compilación, el monitor identifica el último grafo válido. Cierra la ventana para dejar de solicitar datos y marcas de tiempo. Los reproductores exportados no incluyen el monitor.

## Guardar y compilar

- Ctrl+S guarda el archivo actual. Ctrl+Mayús+S permite crear una variante. Si quieres conservar intactos los ejemplos, usa Save as antes de modificarlos.
- **F7** abre **Export EXE / MP4**. En **Video resolution** elige 720p, 900p, 1080p (predeterminado), 1440p o 2160p. Ajusta entre 1 y 60 fps y pulsa **Export MP4**. El render usa la resolución elegida independientemente del EXE y del visor. Requiere FFmpeg en PATH. Guarda un MP4 H.264 sin audio (CRF 15) en `build/exports`. El proceso toma una copia del proyecto con los cambios sin guardar y calcula cada fotograma en su instante exacto. Puedes cerrar el panel y seguir editando.
- Para exportar en 4K desde la raíz, ejecuta `build\lazytool.exe --mp4 projects/Octopoda_Fractal.project 24 build/exports/fractal4k.mp4 3840`. El último argumento acepta 1280, 1600, 1920, 2560 o 3840. Si lo omites, la línea de comandos mantiene 720p.
- En [Beacon Glass](projects/Beacon_Glass.project), E4 genera las gotas, E5 calcula la refracción local y E6 dibuja en el destino de pantalla `rain`. E2 lee `tex_rain` para componer la lluvia sobre la escena con niebla. En Draw, deja el destino vacío para dibujar en la escena.
- La exportación EXE guarda el proyecto activo y genera `build/demos/<nombre>.exe`. Los proyectos con el mismo nombre base comparten ruta de salida. Cierra el reproductor antes de volver a generarlo.
- El ejecutable integra la escena, los shaders comprimidos, los operadores habilitados y los eventos. No necesita ImGui, archivos de proyecto ni shaders externos.
- La compilación bloquea el editor unos segundos. Los diagnósticos quedan en `.build-cache/gpu.log`. Compila de uno en uno porque se reutilizan archivos intermedios.

Para compilar desde PowerShell desde la raíz, con rutas relativas a la raíz o absolutas, usa los siguientes comandos.

```powershell
.\build_editor.bat
Start-Process .\build\lazytool.exe -ArgumentList '--compile','projects\Orbital.project' -Wait -PassThru
Start-Process .\build\lazytool.exe -ArgumentList '--compile','projects\Strata.project' -Wait -PassThru
```

El código de salida debe ser 0. Usa `.\build.bat` para recompilar el editor y las trece escenas registradas de projects, o `--compile-all` en el editor para regenerar solo los reproductores.

## Flux y los recursos GPU

Abre **Flux** y selecciona A2. Ajusta **Thickness** para separar los 48 filamentos del nudo. Con Ctrl y la rueda puedes cambiar el zoom del panel GPU. Arrastra con el botón central para desplazarte.

- A1 genera la paleta con **Canvas**. A2 usa **Dispatch** para escribir 24 576 elementos en `result[id]` y toma el color de `tex_spectrum`. A3 guarda el búfer con **Store**.
- B1 recupera el búfer con **Recall**. B4 usa **Indirect** para dibujar solo los elementos de tamaño positivo. B5 usa **Feedback** y lee `buf_knot` para que 384 partículas sigan el nudo. B6 las dibuja.
- C1 genera 8192 partículas de fondo. C5 captura el fotograma HDR con **Snapshot**. C6 lee `tex_direct` para desplazar el canal rojo.
- **Feedback** y **Particles** conservan el estado entre fotogramas. El shader recibe `dt` en segundos y `reset` al empezar, al retroceder o al avanzar más de 0,25 s de golpe. En pausa se mantiene el estado.

Cada grafo admite hasta ocho búferes guardados, ocho texturas con nombre entre Canvas y Snapshot y ocho simulaciones persistentes entre Feedback y Particles.

## Chamber y las estelas

Abre **Chamber** con Ctrl+O. Sus 16 esferas arrancan en una distribución de ángulo áureo y siguen órbitas independientes. El historial conserva 48 entradas por paso. Las otras 32 quedan fuera de cámara.

- **A2 / Simulation** guarda en cada esfera su contacto más fuerte del paso. La parte entera de `vi.w` identifica a la otra esfera más uno. La fracción representa la velocidad de aproximación normalizada. **A3 y A4** usan esa información para iluminar ambas caras durante unas décimas de segundo.
- **A6–A9** dibujan 4096 motas en profundidad. Ajusta Size, Swirl, Drift y Light en **A7**. El campo de movimiento deriva de dos potenciales de ruido suave y se evalúa en el tiempo del visor.
- **B1 y B5 / Instances** buscan el primer contacto válido en cada uno de 36 intervalos de 10 pasos. Solo emite el miembro de menor índice. Cada operador tiene su propio umbral de impacto.
- **B2–B4** dibujan un tubo con sección circular y reflejos por emisión. **B6 / Ribbon** añade seis trazas finas. **B7 / Shared HLSL** contiene las hélices, espirales, cambios de curvatura y desvíos de las trazas.
- **Shots** contiene diez cámaras fijas. Prueba los contactos de 2,02 s, 8,82 s y 15,36 s. Si cambias la dinámica, revisa los tiempos y objetivos de las cámaras porque están ajustados a esta simulación.
- **Parameters** permite animar Orbit scale y Trail gain mediante eventos. La saturación de Post FX está a cero para obtener una imagen monocromática.

### Reutilizar Ribbon

Añade **Instances** y **Ribbon** debajo, en una misma columna. También puedes usar **Load buffer** para partir de instancias de otra columna. Ribbon sustituye a Draw para ese flujo. Genera tiras de triángulos con prueba de profundidad y mezcla aditiva. No necesita Surface, Material ni simulación. Para que las mallas opacas oculten las curvas correctamente, dibuja primero las mallas.

En el HLSL de Ribbon, `u` va de 0 a 1. Devuelve una posición en el mundo y asigna `width` y `light`. Una instancia con `item.size <= 0` se oculta. La siguiente curva de ejemplo utiliza un parámetro de radio y uno de anchura.

```hlsl
// @params Radius|Width
float a = u * 2 * PI + item.angle;
width = k.y;
light = item.color * (1 - u);
return item.pos + float3(cos(a), sin(a), u) * k.x;
```

Asigna un valor positivo a ambos controles. La primera línea `// @params` etiqueta hasta cuatro ajustes locales. En la primera línea de un operador también se puede escribir `// @outputs Energy|Attraction|Bounce|Orbit scale|Trail gain` para nombrar las cinco salidas de escena al abrir el proyecto.

## Post FX

Pulsa **GPU → Find FX** para centrar el canvas en **Scene Color**. Cada pulsación salta a la siguiente rama. El menú contextual agrupa los operadores en **Post / optical** y **Post / color**. Los proyectos anteriores reciben una pila al abrirse y conservan sus ajustes. Al guardar quedan registrados los nodos.

La imagen fluye de arriba abajo hasta **Display**. Cambia el orden, duplica un efecto o pulsa **B** para omitirlo. Activa **Node preview** para inspeccionar el resultado intermedio. **Reset node** restaura sus controles. **Animate from Params** multiplica un campo por una señal y una ganancia. **Shutter & iris** configura el muestreo global y se admite una sola vez.

Para mezclar dos ramas, termina una con **Snapshot** llamado haloLayer. En otra columna coloca **Scene Color**, un **Filter** con `return lerp(color, tex_haloLayer.SampleLevel(linearClamp, uv, 0).rgb, .5);` y **Display**. El compilador ordena las ramas según las referencias directas del filtro. Usa un único Display. El ejemplo 18 muestra una transición animada.

**Layout → Frame** añade un marco visual. Ajusta el tamaño en celdas, el color y el nombre. Para mover el conjunto selecciona también las cajas interiores.

| Sección | Ajustes y vistas útiles |
|---|---|
| Depth of field | Apertura, límite del desenfoque, aspecto del bokeh y realce de luces. Focus map marca cerca en rojo, foco en verde y fondo en azul. DOF only aísla el pase de enfoque. |
| Bloom | Umbral y transición suave en Bright pass. Intensity ajusta la mezcla y Scatter distribuye la luz entre cinco resoluciones. |
| Lens optics | Barridos horizontales, reflejos internos, ganancia. Lens optics aísla los reflejos. |
| Chromatic fringe | Intensidad, caída radial, centro óptico y dispersión. Fringe only amplifica la diferencia. |
| Tone mapping | Filmic luma, ACES fit o exponencial. Ajusta contraste, gris medio y compresión de altas luces. Grade input muestra la señal antes de la curva, recortada para verla en pantalla. |
| Film & color | Saturación, temperatura, viñeteado y grano. |
| Finishing | Nitidez, oclusión de contacto, nivel de negro y altura visible del fotograma. |
| Shutter & iris | Duración de obturación, muestras temporales, bokeh hexagonal y destello de seis puntas. |

### Editar el HLSL de una pasada

Selecciona un operador y pulsa **Edit HLSL**. En **Depth of field**, **Chromatic fringe**, **Tone mapping**, **Film & color**, **Finishing** y **Display** se abre el código del efecto. **Bindings and helpers** muestra los parámetros del motor. El canal alfa de las imágenes intermedias contiene la profundidad. Mantén ese canal al devolver el color.

En **Bloom**, **Lens optics** y **Bounce GI** puedes editar la composición final o pulsar **Expand to pass event**. El editor sustituye la caja original por una llamada compacta y crea una definición en una columna libre. Si no hay sitio, deja libres cinco celdas verticales y una fila de separación al final. Los niveles de la pirámide reutilizan los mismos shaders de reducción y expansión. El motor gestiona la resolución de cada nivel y el orden de las pasadas internas.

- **Open passes** salta de la llamada a su definición. **Collapse passes** recoge el código en la cabecera y libera las celdas. **Expand passes** vuelve a desplegarlo si hay espacio.
- Cada llamada mantiene sus parámetros. **Make unique** crea una definición independiente para modificar solo una llamada.
- Elige una pasada y pulsa **Edit pass HLSL**. **Ctrl+Enter** compila. Si hay un error se mantiene el último grafo válido. **Restore built-in** elimina la modificación. **Use built-in shader** permite comparar sin borrar el código.
- Las miniaturas de una definición compartida muestran la última llamada activa. Reduce muestra el primer nivel reducido y Expand muestra el último nivel ampliado.
- **Shutter & iris** configura el muestreo temporal y la forma de la apertura. El shader de enfoque está en Depth of field y el de difracción está en Lens optics.

Prueba **File → Samples → 19 Spectrum**. F2 tiñe las luces que alimentan C3 y C4. Sustituye el vector de color en la última línea de Extract por `float3(2.4, .45, .05)` y pulsa Ctrl+Enter.

En Gravity y Orbital, prueba **Shutter & iris** con tres muestras y 14 ms. La geometría se dibuja varias veces con pequeños desplazamientos dentro del píxel. Las muestras se combinan en HDR antes del enfoque y del bloom. Con obturación cero solo se suavizan los bordes. Con una sola muestra se desactiva el muestreo temporal. Wireframe usa una sola muestra para alinear los contornos. Aumentar el número de muestras aumenta el trabajo de la GPU.

**DOF quality** está en **Depth of field** y **Shutter & iris**. Ambas secciones comparten el mismo ajuste. **Preview** usa 36 muestras y puede mostrar puntos en luces pequeñas. **High** es el valor predeterminado y cubre la apertura completa agrupando bloques de 2 × 2 píxeles en desenfoques amplios. **Ultra** evalúa cada píxel dentro de la apertura. El coste aumenta con el radio. La calidad es independiente de las muestras temporales y se aplica al visor, a los fotogramas exportados y al reproductor compilado.

**Hexagonal bokeh** cambia la apertura de circular a hexagonal. Prueba **DOF only** con Max blur alto y observa una luz desenfocada. **Six-ray flare** genera seis rayos a partir de las altas luces visibles. Para aislarlos, selecciona **Lens optics** y baja Streaks y Ghosts a cero. Threshold en Bloom determina qué luces producen destellos.

Aperture, Bloom y Lens flare en **Parameters** siguen multiplicando los ajustes de Post FX. Así se pueden animar sin alterar los valores de referencia de cada sección. Para exportar vuelve a Final composite si quieres comparar con el resultado. Los modos de diagnóstico solo afectan al visor.

## Editor HLSL

Haz doble clic en una celda programable o pulsa **Edit HLSL**. La ventana muestra una guía en inglés, variables disponibles, sintaxis en color y números de línea. Tras editar, pulsa **Ctrl+Enter** para compilar. Un error muestra la celda, la línea y el diagnóstico. El visor conserva el último grafo válido. **Reset shader** reemplaza el contenido por la plantilla del tipo de operador.


## Crear una escena GPU

Pulsa **File > New empty scene** o **Ctrl+N**. La plantilla contiene una malla esférica, un generador de instancias, un material, un fondo, una cámara y una orden de dibujo. **Save as** crea un archivo `.project` de formato STRATA11 que incluye el HLSL de las celdas, el grid, los parámetros y los clips. **F7** compila el proyecto y guarda `build/demos/<nombre>.exe`. Los shaders se compilan en el arranque del reproductor mediante D3DCompiler. Abre proyectos de fuentes de confianza, ya que el visor ejecuta sus shaders.

Para ver un ejemplo completo abre **Vesper** con Ctrl+O. Su archivo `projects/Vesper.project` define los anillos, el movimiento, las luces, los materiales y cinco planos. El editor contiene dos grids para estas escenas.

- **GPU** define los recursos, operaciones de dibujo y cámaras. Clic derecho para añadir o sustituir una operación. Arrastra para intercambiar posiciones. Bypass desactiva una celda.
- **Parameters** genera señales escalares mediante el grid de la primera versión. Las salidas Control X, Y, Z y W llegan al HLSL como `controls.xyzw`. Energy llega como `effects.x`. Bloom, flare, apertura, exposición, lente y foco actúan en el render compartido.

### Primera modificación

1. Abre Vesper y guarda una copia. En GPU, selecciona A1 y arrastra `k.x` para cambiar el grosor de los anillos.
2. En A2 cambia Instance count. B2 lee la salida de A, por lo que también cambia el número de puntos luminosos.
3. En B3, haz doble clic para abrir el código. Cambia `item.size` o su posición y pulsa **Ctrl+Enter** o **Apply**. Los errores identifican la celda y la línea. Si falla una modificación se conserva el último grafo compilado del proyecto actual.
4. En Parameters, B08 suma los eventos Pulse a Control X. Cambia su amplitud y busca el segundo 4. El generador A2 lee `controls.x` para animar el radio.
5. Selecciona una cámara en **Shots** y ajusta el corte, el radio, el ángulo, la altura y la lente. La línea de tiempo refleja los instantes de corte. Antes del primer corte se utiliza una cámara predeterminada.

### Operadores y orden de ejecución

El grid GPU tiene ocho columnas de 32 celdas y hasta 512 planos en **Shots**. La textura y el fondo se generan primero. Las columnas geométricas se ejecutan de A a H, de arriba abajo. Los filtros se aplican después de dibujar, por filas de izquierda a derecha, antes del postproceso común. Cada operador con código recibe `time` en segundos y `k` con sus cuatro parámetros locales.

| Operador | Entrada y resultado |
|---|---|
| Surface | Devuelve `float3` desde `uv` e `id`. Malla UV de resolución 3 a 26 754, con normales por diferencias finitas. Incluye esfera, toro, plano y cubo. |
| Instances | Compute shader que escribe de 1 a 4 194 240 elementos. Usa `id` y `count`. Modifica `item.pos`, `item.size`, `item.color` y `item.angle` en radianes sobre Y. |
| Transform | Otro pase de compute sobre el búfer actual. Lee y escribe búferes distintos. |
| Load buffer | Lee el último búfer publicado por una columna a la izquierda. Los cambios posteriores se escriben en la columna receptora. |
| Material | Devuelve color RGB HDR a partir de posición mundial `p`, normal `n`, dirección a cámara `v`, `uv`, `color` e `id`. |
| Draw | Usa la última Surface, el búfer de instancias y el material de la columna. Sin material usa el color de instancia. Admite varios dibujos con profundidad compartida. |
| Texture | Genera una textura HDR compartida de resolución configurable, inicialmente 512 × 512. En los demás pases usa `image.SampleLevel(linearClamp,uv,0).rgb`. Sin textura se usa blanco. |
| Background | Devuelve el fondo HDR en función de `uv`. |
| Filter | Devuelve RGB a partir de `uv` y `color`. Permite leer vecinos con `inputFrame.SampleLevel(linearClamp,uv,0)`. El canal alfa conserva profundidad. |
| Camera | Cámara cilíndrica con objetivo ajustable y claves interpoladas. |

El archivo `src/gpu.hlsl` contiene las firmas y funciones auxiliares. Existe una textura compartida y se pueden añadir hasta 104 texturas con nombre entre Canvas y Snapshot. Texture y Canvas admiten lados de 1 a 16 384 píxeles. La resolución efectiva depende de la memoria gráfica disponible. Cada textura HDR usa ocho bytes por píxel. Las superficies de más de 64 subdivisiones generan sus vértices sin búfer de índices. Cada copia añade dos triángulos por celda. Aumenta la resolución gradualmente para evitar saturar la GPU. Orbital y Chamber usan la simulación PBD con historial. Para componer una escena nueva usa File > Templates o una copia de Vesper. Un proyecto con mucho HLSL puede superar los 64 KiB. Comprueba el tamaño que informa Compile.

## ORBITAL

Con Ctrl+O abre `projects/Orbital.project` en la página GPU y selecciona A2. Los programas HLSL, la malla, los eventos y los siete planos se guardan en ese archivo. F7 genera `build/demos/Orbital.exe`.

| Celdas GPU | Qué puedes editar |
|---|---|
| A1 | Superficie paramétrica y resolución de la malla. |
| A2 | Simulation. Pull scale y Bounce scale modulan las curvas de atracción y rebote. Separation separa los dos centros y Current cambia la corriente. Doble clic abre el solver HLSL. |
| A3 | Instances. Cada esfera toma su centro y radio de `sampleBody(id).pr`. |
| A4 y A5 | Material y dibujo instanciado. El material usa el historial para oclusión, sombras y brillo de los impactos. |
| B1 y B2 | Shared HLSL define el cielo que comparten los reflejos y el fondo. Background proyecta la atmósfera. |
| Shots | Cámaras, cortes y enfoque. |

Para reutilizar la física en otro proyecto GPU, inserta **Simulation** en una celda libre. Selecciona **Instances** y pulsa **Use simulated bodies**. La plantilla `src/pbd.hlsl` se copia al proyecto al crear el operador. Se admite un historial de hasta 1024 elementos por escena. El solver inicial usa 48 cuerpos. El cómputo se ejecuta antes del dibujo. El búfer `states` se lee en t8 y `drive` en t5. El solver escribe en u1. Sus parámetros locales se llaman `pbdParams`. Las curvas en X e Y se evalúan en cada paso físico. Usa **Shared HLSL** para declarar funciones comunes a varios operadores.

En la página **Parameters** se conservan los controles de la versión anterior.

Las esferas son instancias de una malla indexada de 64 meridianos y 40 paralelos. Un compute shader resuelve las colisiones con diez iteraciones de proyección de posiciones por paso a 90 Hz. Dos centros de atracción se separan y convergen. Los radios determinan las masas. Las esferas reflejan el cielo procedural y los impactos añaden un breve brillo cálido.

- B07 regula Attraction y B08 aplica los eventos Pulse a la atracción. C08 controla Bounce.
- A10 y A11 ajustan las nubes y su oscilación. B10 regula el sol. A01 controla la bruma.
- Las posiciones y velocidades quedan en la GPU. Al retroceder se consulta el historial. Cambiar la fuerza o el rebote invalida los pasos posteriores al primer cambio.

## Interacción

Espacio reproduce o pausa. Inicio vuelve al principio. Arrastra la regla para buscar un instante. Selecciona un clip y cambia su instante, longitud o envolvente. + Event crea una instancia y Duplicate la repite. Si se solapan clips del mismo tipo se usa la amplitud máxima. La pista Camera muestra las claves y su interpolación.

Las tres columnas del grid se evalúan de arriba abajo. Cada columna empieza en 1. Value sustituye el valor, Multiply lo multiplica, Sine suma una onda en Hz y Event suma la envolvente elegida por su amplitud. Las celdas vacías dejan pasar el valor. Output escribe en un parámetro de la escena y reinicia la columna a 1. Si se repite un destino, gana la última salida activa en orden de lectura por filas. Un Output desactivado sigue separando cadenas.

Clic derecho para insertar o cambiar un operador. Elegir Empty lo elimina. Arrastrar una celda intercambia su contenido con otra. Para animar la exposición, coloca Sine en B05 entre Value y Exposure. El visor permite aislar escena, bloom, óptica y profundidad.

## Comprobaciones

`build/lazytool.exe --test-library` compila y comprueba el guardado y la recarga de cada archivo de projects, templates y samples.

`build/lazytool.exe --test-samples` recorre solo los ejemplos. Comprueba también que cada tipo de nodo GPU y operador de parámetros esté activo en dos archivos distintos como mínimo.

`build/lazytool.exe --test-sim` verifica el guardado, los valores finitos, el rebobinado y el cambio de parámetros de las simulaciones en Fluid 2D, Fluid 3D, FLIP 3D, Grid 2D, Smoke 3D, Faultline, Confluence, Caldera y Orbital.

`build/lazytool.exe --test-motion` comprueba las siete plantillas, el guardado, las curvas, la captura de cámara y deshacer.

`build\lazytool.exe --test-monitor` comprueba en Flux la lectura de la segunda página de instancias, las dimensiones de Canvas y Snapshot y los tiempos de GPU. Guarda una captura en `.build-cache/editor.raw` cuando el monitor recibe los resultados.

`build\lazytool.exe --test-edit` simula clics, arrastres y atajos de teclado en el lienzo y comprueba la selección, el pegado, el historial y el cambio de proyecto sin abrir el visor. Devuelve 0 si las comprobaciones pasan.

`build\lazytool.exe --test` ejecuta la prueba oculta de renderizado y serialización. El código de salida 0 indica éxito. Genera `.build-cache/editor.raw` en RGBA a 1440 × 900. El diseño de ventanas se guarda en `.build-cache/console-layout.ini`. Usa **View > Reset layout** para recuperar la distribución inicial.



## MCP de lazyTool

El editor de Windows crea un canal local por proceso. **View → Local MCP** permite desactivarlo en esa instancia. El indicador **MCP** aparece al recibir solicitudes. La conexión está habilitada por defecto para procesos locales de la misma cuenta. Una aplicación conectada puede leer el proyecto, capturar imágenes y modificar shaders, así que desactívala cuando quieras aislar el editor. No hay servidor HTTP. Las demos exportadas no incluyen el canal.

El adaptador [server.py](src/mcp/server.py) usa el SDK de MCP por stdio. Si cambias de carpeta o borras la caché, ejecuta `./src/mcp/install.ps1` desde PowerShell con Python 3.12 y Codex CLI. Abre otra sesión de Codex para cargar el servidor. Para retirar el registro usa `codex mcp remove lazytool`.

1. Usa **list_instances** para obtener los PID disponibles. **launch_editor** inicia una instancia con la plantilla de inicio. Mantén la ventana sin minimizar y cierra los diálogos antes de editar.
2. **get_project**, **get_graph** y **get_node** devuelven el estado, las celdas, los recursos, los parámetros y el HLSL. Usa el PID y la revisión recibida para modificar el documento.
3. **set_time** mueve el cabezal. **set_camera** modifica la vista libre. Sin argumentos de cámara vuelve al plano animado. **get_viewport** devuelve un PNG sin interfaz o la imagen de una celda. **get_gpu_profile** mide tiempos GPU en milisegundos y agrupa el postproceso.
4. **create_node**, **set_parameter** y **edit_shader** editan una celda. **apply_edits** agrupa varias acciones en un solo cambio. Si falla la compilación, **get_errors** devuelve el diagnóstico. **undo** y **redo** usan el mismo historial que el editor. Los cambios se guardan en memoria hasta que pulses Ctrl+S en el editor.

Para probar el protocolo con un cliente real, ejecuta `./.build-cache/mcp-env/Scripts/python.exe src/mcp/smoke.py`. La prueba usa una instancia oculta con una copia de Spectrum.
