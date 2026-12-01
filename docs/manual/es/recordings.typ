#import "../lib.typ": *

= Archivos de audio (WAV y FLAC) <recordings>
Una grabación de un reloj en un archivo WAV o FLAC puede usarse como entrada de audio en lugar del micrófono. Se analiza exactamente igual que el sonido en directo: el diagrama de marcha, las lecturas, las formas de onda y la Tendencia funcionan como siempre, y los tramos y las capturas se toman del mismo modo (véase @runs). Sirve para medir una grabación hecha con otro aparato, para comparar ajustes del algoritmo sobre el mismo sonido o para analizar rápidamente una grabación larga.

== Abrir un archivo de audio
- #ui[Abrir archivo de audio…] en el menú #ui[Archivo];
- #ui[Archivo de audio…] al final de la lista #ui[Dispositivo de entrada] de los ajustes de audio;
- indicar un archivo `.wav` o `.flac` en la línea de órdenes: `tg-expert reloj.flac`. Se mezclan todos sus canales y se usa la calibración actual.

Tras elegir el archivo, un diálogo muestra su nombre, su frecuencia de muestreo y su duración, y pide:

- #ui[Canal], en archivos con más de un canal: #ui[Todos los canales mezclados] o un solo canal. Use un solo canal si solo ese lleva el micrófono, o si el otro tiene más ruido.
- #ui[Reloj]: uno de los relojes guardados, que rellena su frecuencia y su ángulo de alzamiento. Si se cambia a mano cualquiera de los dos, deja de haber un reloj elegido.
- #ui[Frecuencia (bph)] y #ui[Ángulo de alzamiento (grados)] del reloj de la grabación, como en la barra superior. Una frecuencia equivocada no da ningún resultado; #ui[auto] la detecta.
- #ui[Calibración (s/día)]: la calibración de la tarjeta de sonido con la que se hizo la grabación, medida como en @calibration. Se rellena con la calibración actual. Solo se usa mientras el archivo de audio es la entrada: el dispositivo de entrada conserva la suya, que es la que se guarda en los ajustes.

El reloj, la frecuencia y el ángulo de alzamiento elegidos pasan a ser los de la barra superior.

Las frecuencias de muestreo admitidas son 22.05, 32, 44.1 y 48 kHz. Los archivos con otras frecuencias se rechazan con un mensaje; conviértalos antes con un editor de audio. Los archivos WAV pueden ser PCM de enteros o de coma flotante; se aceptan archivos FLAC de cualquier resolución.

== Tramos
Abrir un archivo de audio comienza un tramo nuevo, desde el principio de la grabación; si se estaba grabando un tramo con la entrada anterior, termina y pasa a su pestaña. Los tiempos del tramo, de la Tendencia y del diagrama de marcha son tiempos de la grabación, no del reloj del ordenador.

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

La barra superior muestra #ui[Archivo de audio: nombre · frecuencia] en lugar del dispositivo de entrada. El campo cal muestra la calibración del archivo; cambiarlo solo cambia la calibración del archivo.

== Escucha y velocidad máxima
En tiempo real, #ui[Escuchar LIVE] reproduce el archivo por el dispositivo de salida, igual que con el micrófono.

Con #ui[Velocidad máx.] el archivo se analiza tan rápido como pueda el ordenador, normalmente muchas veces más rápido que en tiempo real. Cada parte del sonido se analiza exactamente igual que en tiempo real, así que los resultados son los mismos. La pantalla se actualiza una vez por cada segundo de la grabación, así que el diagrama de marcha y las lecturas saltan de un segundo al siguiente; la Tendencia recibe igualmente todas sus lecturas. A velocidad máxima no hay escucha. Para abrir un archivo a velocidad máxima desde la línea de órdenes, añada `--max-speed`: `tg-expert --max-speed reloj.flac`. La opción no tiene efecto si el programa ya está abierto: el archivo se abre en él, a la velocidad elegida allí.

#note[El archivo de audio no se guarda en la sesión: el archivo `.tgj` solo contiene las mediciones, igual que con el micrófono.]
