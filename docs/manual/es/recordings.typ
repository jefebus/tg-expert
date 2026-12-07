#import "../lib.typ": *

= Archivos de audio (WAV y FLAC) <recordings>
Una grabación de un reloj en un archivo WAV o FLAC puede usarse como entrada de audio en lugar del micrófono. Se analiza exactamente igual que el sonido en directo: el diagrama de marcha, las lecturas, las formas de onda y la Tendencia funcionan como siempre, y los tramos y las capturas se toman del mismo modo (véase @runs). Sirve para medir una grabación hecha con otro aparato, para comparar ajustes del algoritmo sobre el mismo sonido o para analizar rápidamente una grabación larga.

== Importar un archivo de audio
Un archivo de audio se importa, no se abre: pasa a ser la entrada de audio de la sesión en uso, que conserva sus tramos y capturas. Las sesiones se abren con #ui[Abrir sesión…] (véase @files).

- #ui[Importar archivo de audio…] en el menú #ui[Archivo];
- #ui[Archivo de audio…] al final de la lista #ui[Dispositivo de entrada] de los ajustes de audio;
- indicar un archivo `.wav` o `.flac` en la línea de órdenes: `tg-expert reloj.flac`. Se mezclan todos sus canales y se usa la calibración actual.

Tras elegir el archivo, un diálogo muestra su nombre, su frecuencia de muestreo y su duración, y pide:

- #ui[Canal], en archivos con más de un canal: #ui[Todos los canales mezclados] o un solo canal. Use un solo canal si solo ese lleva el micrófono, o si el otro tiene más ruido.
- #ui[Reloj]: uno de los relojes guardados, que rellena su frecuencia y su ángulo de alzamiento. Si se cambia a mano cualquiera de los dos, deja de haber un reloj elegido.
- #ui[Frecuencia (bph)] y #ui[Ángulo de alzamiento (grados)] del reloj de la grabación, como en la barra de medición. Una frecuencia equivocada no da ningún resultado; #ui[auto] la detecta.
- #ui[Calibración (s/día)]: la calibración de la tarjeta de sonido con la que se hizo la grabación, medida como en @calibration. Se rellena con la calibración actual. Solo se usa mientras el archivo de audio es la entrada: el dispositivo de entrada conserva la suya, que es la que se guarda en los ajustes.

El reloj, la frecuencia y el ángulo de alzamiento elegidos pasan a ser los de la barra de medición.

Las frecuencias de muestreo admitidas son 22.05, 32, 44.1 y 48 kHz. Los archivos con otras frecuencias se rechazan con un mensaje; conviértalos antes con un editor de audio. Los archivos WAV pueden ser PCM de enteros o de coma flotante; se aceptan archivos FLAC de cualquier resolución.

== Tramos
Importar un archivo de audio comienza un tramo nuevo, desde el principio de la grabación; si se estaba grabando un tramo con la entrada anterior, termina y pasa a su pestaña. Los tiempos del tramo, de la Tendencia y del diagrama de marcha son tiempos de la grabación, no del reloj del ordenador.

Un tramo grabado desde un archivo lleva su nombre, sin la extensión y recortado a 40 caracteres: #ui[Tramo 3 take_01]. Sus notas empiezan por #ui[Creado a partir del archivo de audio: take_01.flac]. Ambos pueden cambiarse como los de cualquier otro tramo.

Al final del archivo, la reproducción se detiene y el tramo se cierra en su propia pestaña, como con #ui[Pausar]. El archivo sigue abierto: puede reproducirse de nuevo desde el principio, en un tramo nuevo.

== El reproductor de archivo de audio
Mientras un archivo de audio es la entrada, se muestra sobre la ventana principal una pequeña ventana #ui[Reproductor de archivo de audio] con sus controles. Puede moverse a cualquier sitio y vuelve a mostrarse donde se dejó.

- El nombre del archivo.
- La barra de progreso muestra la posición en el archivo y su duración, en `minutos:segundos`.
- #ui[Reproducir / Pausar] reproduce o pausa el archivo. Al final, lo reproduce de nuevo desde el principio, en un tramo nuevo.
- #ui[⏮] reproduce el archivo de nuevo desde el principio, en un tramo nuevo, con el mismo canal y la misma calibración.
- #ui[Velocidad máx.] analiza el archivo tan rápido como pueda el ordenador, en lugar de en tiempo real (véase más abajo).
- #ui[Cerrar] cierra el archivo de audio y vuelve al dispositivo de entrada de los ajustes de audio. Cerrar la ventana, o elegir otro dispositivo en los ajustes de audio, hace lo mismo.

La barra de medición muestra #ui[Archivo de audio: nombre · frecuencia] en lugar del dispositivo de entrada. El campo cal muestra la calibración del archivo; cambiarlo solo cambia la calibración del archivo.

== Escucha y velocidad máxima
En tiempo real, #ui[Escuchar LIVE] reproduce el archivo por el dispositivo de salida, igual que con el micrófono.

Con #ui[Velocidad máx.] el archivo se analiza tan rápido como pueda el ordenador, normalmente muchas veces más rápido que en tiempo real. Las lecturas de la Tendencia son las mismas que en tiempo real: cada una analiza el sonido que termina en el mismo instante de la grabación, cada 2 s, vaya tan rápido como vaya el análisis, y son las mismas que da `tg-expert-cli`. La pantalla se actualiza cada 2 s de la grabación, así que el diagrama de marcha y las lecturas saltan; la Tendencia recibe igualmente todas sus lecturas. A velocidad máxima no hay escucha. Para abrir un archivo a velocidad máxima desde la línea de órdenes, añada `--max-speed`: `tg-expert --max-speed reloj.flac`. La opción no tiene efecto si el programa ya está abierto: el archivo se importa en él, a la velocidad elegida allí.

#note[El archivo de audio no se guarda en la sesión: el archivo `.tgj` solo contiene las mediciones, igual que con el micrófono.]

== Desde la línea de órdenes <cli>
`tg-expert-cli` analiza un archivo de audio sin abrir la ventana, sin dispositivo de audio y sin esperar al tiempo real, e imprime un resumen de toda la grabación. Se instala junto a `tg-expert` (en macOS, en `tg-expert.app/Contents/MacOS`). Sus textos están en inglés en todos los sistemas, con punto decimal, para que puedan leerlos los scripts.

```
tg-expert-cli --bph 21600 --lift-angle 52 --cal 0 toma.flac
tg-expert-cli --watch "Reverso" --cal +1.5 --tgj toma.tgj toma.wav
```

- El reloj: o bien `--watch NOMBRE`, un reloj guardado con sus bph y su ángulo de alzamiento, o bien `--bph` (un número, o `guess`) y `--lift-angle` juntos.
- `--cal`: la calibración de la tarjeta de sonido con la que se hizo la grabación, en s/día, como en el programa. Sin ella se usa 0; el resumen muestra el valor usado.
- `--channel N` analiza un solo canal, desde 1; por defecto se mezclan todos.
- `--settling SEGUNDOS` deja fuera las lecturas de los primeros segundos de la grabación (véase @trend), en lugar del tiempo de estabilización guardado en el programa. `--settling 0` las conserva todas.
- `--tgj ARCHIVO` guarda además la grabación como una sesión con un tramo, con el nombre de la grabación, como hace el programa al final de un archivo de audio. Un archivo existente solo se sustituye con `--force`.
- Mientras analiza, una línea en la salida de errores muestra el progreso: la parte y los segundos de la grabación analizados, la velocidad y qué parte ha tenido hasta ese momento una señal buena. Se muestra cuando la salida de errores es un terminal; `--progress` la muestra siempre, `-q` nunca.
- `--diagnose` imprime además en la salida de errores cómo terminaron los ciclos de análisis (uno por lectura de la Tendencia, cada 2 s de grabación), con el estado de detección del programa, y por qué los ciclos con marcha no tuvieron amplitud.

El resumen tiene este aspecto:

```
Recording:    toma.flac
              48000 Hz, 2 channels, all mixed, 1200.0 s
Beat rate:    21600 bph
Lift angle:   52 deg
Calibration:  +0.0 s/d
Algorithm:    full, default settings
Settling:     none (tg-expert.ini)
Summarised:   4.0 s to 1198.0 s of the recording, 100% with signal

                       mean       sd      min      max
Rate (s/d)             +3.1     0.52     +2.0     +4.2
Amplitude (deg)         243      1.8      239      247
  tic (deg)             246      2.1      241      251
  toc (deg)             240      1.9      236      244
Beat error (ms)        0.05    0.012     0.03     0.08

Analysed in 21.4 s (56.1x real time)
```

Las filas de tic y toc aparecen cuando ambos golpes se midieron por separado
durante la mayor parte de la grabación. Muestran las mismas estadísticas que
la fila de amplitud, para cada golpe de forma independiente.

Qué incluye, para comparar una grabación con otros cronocomparadores: las lecturas de la Tendencia (véase @trend), una cada 2 s de la grabación mientras la señal es buena, tal como las registra el programa al reproducir el archivo a velocidad máxima. Se dejan fuera las lecturas sin señal estable, las que solo tienen marcha y las del tiempo de estabilización; la amplitud se deja fuera donde no está disponible. Las estadísticas son las de la página Tendencia: media, desviación típica, mínimo y máximo. #ui[Summarised] indica la parte de la grabación que abarcan y, como la página Tendencia, qué parte de ella tuvo una señal buena: las primeras lecturas llegan cuando el análisis tiene sonido suficiente, y con `--bph guess` una frecuencia que cambia durante más de un minuto hace empezar de nuevo las lecturas. Una medida sin lecturas muestra `no data`, no cero.

Se usan los ajustes de `tg-expert.ini` como en el programa: la configuración del algoritmo, el algoritmo ligero, el tiempo de estabilización y los relojes guardados. El archivo no se modifica.

El código de salida es 0 si se analizó la grabación, también sin lecturas; 2 si las opciones no son válidas o el reloj no está guardado; 3 si el archivo de audio no puede leerse o tiene una frecuencia de muestreo no admitida; 4 si el archivo de sesión no puede escribirse, ya existe o no hay nada que guardar en él; 1 si hay un error interno. Los mensajes van a la salida de errores.
