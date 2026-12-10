#import "../lib.typ": *

= Preparar el audio <audio-setup>

Al iniciarse, tg-expert abre el dispositivo de entrada predeterminado del sistema de
audio predeterminado. Si no se puede abrir ninguna entrada, muestra el mensaje
#ui[No se pudo abrir ninguna entrada de audio.] con un botón que lleva a los ajustes
de audio.

== El diálogo de ajustes de audio

Ábralo con #ui[Ajustes de audio…] en el menú #ui[Ajustes], o haga clic en el botón de
audio de la barra superior, que muestra la entrada en uso.

#shot("audio-settings.png", [El diálogo de ajustes de audio. La línea cercana al
borde inferior muestra la entrada en uso.], width: 55%)

/ Sistema de audio: el sistema de sonido usado para grabar y para la escucha en
  directo. En Windows son MME, DirectSound, WASAPI y WDM-KS. En Linux, ALSA, y JACK si
  está en ejecución. Al elegir otro sistema de audio se seleccionan su entrada y su
  frecuencia predeterminadas. La lista de dispositivos de salida también sigue a este
  sistema.
/ Dispositivo de entrada: el micrófono o la entrada de línea desde la que se graba.
/ Dispositivo de salida: el dispositivo de la escucha en directo. Solo se muestran
  los del sistema de audio seleccionado.
/ Frecuencia de muestreo: la frecuencia con la que se graba la entrada. Solo se
  muestran las que admite el dispositivo, entre 22.05, 32, 44.1 y 48 kHz. 44.1 kHz es
  un buen valor de partida. Una frecuencia mayor no siempre es mejor, sobre todo con
  un micrófono ruidoso: use la más baja que dé una lectura estable.
/ Nivel de entrada: los picos de la señal recibida, en dBFS, actualizados mientras
  el diálogo está abierto. La barra sube con cada tic y baja deprisa. Una marca se
  queda un momento en el pico más alto y luego desciende despacio, como la aguja de
  picos de un vúmetro; la cifra de al lado de la barra es esa marca. #ui[RECORTE] se enciende
  unos segundos cuando una muestra llega al fondo de escala. Debajo, el pico más alto y
  las muestras recortadas de los últimos 5 segundos.
/ Nivel de entrada del sistema: el volumen de entrada del micrófono en los ajustes de
  sonido del sistema, que este ajuste también cambia, también para otros programas.
  #ui[Ajustar] lo mueve solo (vea más abajo). En Linux necesita una versión con
  PulseAudio, que PipeWire también ofrece. Cuando la entrada no se encuentra en el
  sistema, el diálogo lo indica, y el nivel se ajusta en los ajustes del sistema.

Los cambios se aplican enseguida y se conservan para el próximo inicio.

#note[Al cambiar la entrada o la frecuencia de muestreo, la medición se reinicia y la
tendencia empieza de nuevo.]

Los ajustes de entrada solo se pueden cambiar en la pestaña de tiempo real, y durante
la calibración no se puede cambiar nada. El diálogo lo indica en esos casos.

== Comprobar el nivel de entrada

Sujete el reloj contra el micrófono y observe el medidor. Los tics se miden mejor
con picos entre −18 y −12 dBFS. Eso deja margen: los picos de un reloj cambian varios dB
de una posición a otra, son más fuertes con la cuerda completa, y un golpe en el soporte
se les suma, mientras que recortar estropea la forma de los tics. Un nivel algo más bajo
cuesta poco. La barra se vuelve ámbar por encima de −12 dBFS, donde queda poco margen, y
roja por encima de −6 dBFS, donde una posición más fuerte puede recortar.

- Si apenas se mueve, está seleccionado otro dispositivo o el nivel es demasiado
  bajo. Suba el #ui[Nivel de entrada del sistema].
- Si se enciende #ui[RECORTE], los picos de los tics se recortan y la medición puede
  fallar. Baje el nivel.
- Al dar un golpecito al micrófono, el medidor debe saltar. Si no lo hace, el
  programa está escuchando otro dispositivo.

#ui[Ajustar] lo hace por usted: con el reloj sonando sobre el micrófono, en silencio,
sube los picos hasta −12 dBFS y no más. Empieza siempre en el 50 %, fuera cual fuera el
nivel, y mide los picos durante segundo y medio cada vez. El nivel del sistema no va
en decibelios y cada sistema tiene su curva, así que no supone nada de ella: cada paso
parte por la mitad el intervalo entre el nivel más alto encontrado por debajo de
−12 dBFS y el más bajo encontrado por encima, y termina cuando los dos están a un 2 %,
quedándose con el de abajo. Así, el mismo reloj y micrófono acaban en el mismo nivel.
Cada paso indica qué midió y qué prueba después; son seis o siete, unos quince
segundos. Al final indica cómo ha ido: ajustado, o que el nivel está en su extremo y
hay que acercar o alejar el micrófono. Ajuste en la posición en la que los tics suenen
más fuerte, para que las demás queden por debajo.
#ui[Detener] lo para donde esté. El nivel es el de la entrada en el sistema, así que
también lo reciben otros programas.

El icono de reloj de la tabla de resultados indica si el programa reconoce un batido
(consulte @main-window).

#note(color: orange)[Calibre la tarjeta de sonido antes de fiarse de la marcha, y otra
vez después de cambiar la entrada de audio o la frecuencia de muestreo (consulte
@calibration).]
