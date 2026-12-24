#import "../lib.typ": *

= Archivos de audio (WAV y FLAC) <recordings>

Un archivo WAV o FLAC con el sonido de un reloj puede ser la entrada de audio en lugar
del micrófono. Se analiza exactamente igual que el sonido en directo: el diagrama de
marcha, las lecturas, las formas de onda y la tendencia funcionan como siempre, y los
tramos y las capturas se hacen de la misma manera. Úselo para:

- medir un sonido grabado con otro aparato;
- comparar ajustes del algoritmo con el mismo sonido;
- analizar con rapidez una grabación larga.

== Importar un archivo de audio

Un archivo de audio se importa, no se abre: pasa a ser la entrada de audio de la sesión
actual, que conserva sus tramos y capturas. Hay tres maneras:

- #ui[Importar archivo de audio…] en el menú #ui[Archivo];
- #ui[Archivo de audio…] al final de la lista #ui[Dispositivo de entrada] de los ajustes
  de audio;
- un archivo `.wav` o `.flac` en la línea de comandos: `tg-expert reloj.flac`. Se mezclan
  todos sus canales y se usa el valor cal actual.

Un diálogo muestra entonces el nombre, la frecuencia de muestreo y la duración del
archivo, y pide:

/ Canal: en archivos con más de un canal, #ui[Todos los canales mezclados] o uno solo.
  Use uno solo cuando el micrófono esté únicamente en él o cuando el otro tenga más
  ruido.
/ Reloj: uno de los relojes guardados, que rellena su frecuencia de batido y su ángulo
  de alzamiento. Si cambia uno de los dos a mano, no queda ningún reloj seleccionado.
/ Frecuencia (bph) y Ángulo de alzamiento (grados): los del reloj del archivo de audio.
  Una frecuencia de batido equivocada no da resultados; #ui[auto] la detecta.
/ Calibración (s/d): el valor cal de la tarjeta de sonido con la que se hizo el
  archivo. Empieza con el valor cal actual y solo se usa para este archivo: el valor cal
  de su propio dispositivo de entrada no cambia.

#shot("import-recording.png", [El diálogo al importar un archivo de audio de un canal.], width: 55%)

El reloj, la frecuencia de batido y el ángulo de alzamiento que elija se ponen también en
la barra superior.

Las frecuencias de muestreo admitidas son 22.05, 32, 44.1 y 48 kHz. Convierta antes con un
editor de audio los archivos que tengan otra. Los archivos WAV pueden ser PCM de enteros
o de coma flotante, y los FLAC pueden tener cualquier profundidad de bits.

== Tramos de un archivo de audio

- Al importar un archivo de audio empieza un tramo nuevo, desde el principio del archivo.
  Si se estaba grabando un tramo de la entrada anterior, termina y pasa a su pestaña.
- Los tiempos del tramo, de la tendencia y del diagrama de marcha son tiempos del archivo
  de audio, no horas del día.
- El tramo recibe el nombre del archivo, sin la extensión y cortado a 40 caracteres:
  #ui[Tramo 3 take_01]. Sus notas empiezan con #ui[Creado a partir del archivo de audio:
  take_01.flac]. Puede cambiar ambas cosas.
- Al final del archivo, la reproducción se detiene y el tramo pasa a su propia pestaña,
  como con #ui[Detener]. El archivo sigue abierto y se puede reproducir otra vez en un
  tramo nuevo.

#note[El archivo de audio no se guarda en la sesión. El archivo `.tgj` solo conserva las
mediciones, igual que con el micrófono.]

== El reproductor de archivo de audio

Mientras la entrada es un archivo de audio, una pequeña ventana #ui[Reproductor de
archivo de audio] muestra el nombre del archivo, la posición en él y su duración. Puede
moverla a cualquier sitio.

/ Reproducir / Pausar: reproduce el archivo o lo detiene. Al final, lo reproduce otra vez
  desde el principio, en un tramo nuevo.
/ ⏮: reproduce otra vez el archivo desde el principio, en un tramo nuevo, con el mismo
  canal y el mismo valor cal.
/ Velocidad máx.: analiza el archivo tan rápido como pueda el ordenador.
/ Cerrar: cierra el archivo de audio y vuelve al dispositivo de entrada de los ajustes de
  audio. Cerrar la ventana o elegir otro dispositivo de entrada hace lo mismo.

#shot("recording-player.png", [El reproductor de archivo de audio.], width: 45%)

El botón de audio de la barra superior muestra #ui[Archivo de audio: nombre · frecuencia].
El campo #ui[cal] muestra el valor cal del archivo; cambiarlo solo afecta al archivo.

== Escucha y velocidad máxima

En tiempo real, #ui[Escuchar LIVE] reproduce el archivo de audio por el dispositivo de
salida.

Con #ui[Velocidad máx.], el análisis suele ser muchas veces más rápido que el tiempo real,
y no hay escucha. Las lecturas de la tendencia son las mismas que en tiempo real, una por
cada 2 s del archivo, y las mismas que las de `tg-expert-cli`. La pantalla también se
actualiza cada 2 s del archivo, así que el diagrama de marcha y las lecturas avanzan a
saltos. Lo que tarda depende de la duración del archivo, de su frecuencia de muestreo y
del ordenador; otros programas en uso lo retrasan. El modo ligero es más rápido, pero
menos estable (consulte @modes).

Para importar a velocidad máxima desde la línea de comandos, añada `--max-speed`:
`tg-expert --max-speed reloj.flac`. Si el programa ya está abierto, el archivo se importa
en él a la velocidad elegida allí, y la opción no tiene efecto.

== Desde la línea de comandos <cli>

`tg-expert-cli` analiza un archivo de audio sin ventana ni dispositivo de audio, más
rápido que en tiempo real, y escribe un resumen de todo el archivo. Se instala junto a
`tg-expert` (en macOS, en `tg-expert.app/Contents/MacOS`). Su texto está siempre en
inglés, con punto decimal, para que puedan leerlo los scripts.

```
tg-expert-cli --bph 21600 --lift-angle 52 --cal 0 take.flac
tg-expert-cli --watch "Reverso" --cal +1.5 --tgj take.tgj take.wav
```

Indique `--watch`, o bien `--bph` y `--lift-angle` juntos.

#table(columns: (30%, 70%),
  table.header([Opción], [Significado]),
  [`--watch NAME`], [Un reloj guardado, con su frecuencia de batido y su ángulo de alzamiento.],
  [`--bph N`], [La frecuencia de batido en bph, o `auto` para detectarla.],
  [`--lift-angle N`], [El ángulo de alzamiento en grados.],
  [`--cal N`], [El valor cal de la tarjeta de sonido con la que se hizo el archivo, en s/d. Predeterminado: 0.],
  [`--channel N`], [Analiza un solo canal, contando desde 1. Predeterminado: todos los canales mezclados.],
  [`--settling SECONDS`], [Excluye los primeros segundos del archivo, en lugar de usar el tiempo de estabilización guardado en el programa. `0` conserva todo.],
  [`--tgj FILE`], [Guarda además una sesión con un tramo, que recibe el nombre del archivo de audio.],
  [`--force`], [Permite que `--tgj` sustituya un archivo existente.],
  [`--progress`, `-q`], [Muestra siempre, o nunca, el progreso. De forma predeterminada se muestra cuando la salida de error es un terminal.],
  [`--diagnose`], [Escribe además en la salida de error cómo terminaron los ciclos de análisis y por qué no tuvieron amplitud los que tenían marcha.],
)

Los parámetros del algoritmo, el modo, el tiempo de estabilización y los relojes guardados
proceden del archivo de ajustes (consulte @settings-file), que no se modifica.

=== El resumen

#block(breakable: false)[
```
Recording:    take.flac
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
]

Las estadísticas son las de la página #ui[Tendencia]: media (`mean`), desviación típica
(`sd`), mínimo y máximo de las lecturas, una cada 2 s mientras la señal es buena.

- Se excluyen las lecturas sin señal estable, las que solo tienen marcha y las del tiempo
  de estabilización. La amplitud se excluye donde no está disponible.
- `Summarised` indica la parte del archivo que se abarca y cuánta tuvo buena señal. Las
  primeras lecturas llegan cuando el análisis tiene suficiente sonido.
- Las filas tic y toc aparecen cuando ambos se midieron por separado en la mayor parte del
  archivo.
- Con `--bph auto`, si la frecuencia de batido cambia durante más de un minuto, las
  lecturas empiezan de nuevo.
- Una fila sin lecturas muestra `no data`, no cero.

=== Código de salida

#table(columns: (14%, 86%),
  table.header([Código], [Significado]),
  [0], [El archivo de audio se analizó, aunque no hubiera lecturas.],
  [1], [Error interno.],
  [2], [Opciones no válidas, o un reloj que no está guardado.],
  [3], [El archivo de audio no se puede leer, o su frecuencia de muestreo no se admite.],
  [4], [El archivo de sesión no se puede escribir, ya existe o no hay nada que guardar.],
)

Los mensajes van a la salida de error.
