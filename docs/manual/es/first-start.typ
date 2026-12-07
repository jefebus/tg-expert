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
/ Nivel de entrada: un medidor del nivel de la señal recibida, en dBFS, que se
  actualiza mientras el diálogo está abierto.

Los cambios se aplican enseguida y se conservan para el próximo inicio.

#note[Al cambiar la entrada o la frecuencia de muestreo, la medición se reinicia y la
tendencia empieza de nuevo.]

Los ajustes de entrada solo se pueden cambiar en la pestaña de tiempo real, y durante
la calibración no se puede cambiar nada. El diálogo lo indica en esos casos.

== Comprobar el nivel de entrada

Sujete el reloj contra el micrófono y observe el medidor.

- Si apenas se mueve, está seleccionado otro dispositivo o la ganancia es demasiado
  baja. Suba la ganancia del micrófono en los ajustes de sonido del sistema
  operativo.
- Si se queda cerca de 0 dBFS, la entrada está saturada. Baje la ganancia.
- Al dar un golpecito al micrófono, el medidor debe saltar. Si no lo hace, el
  programa está escuchando otro dispositivo.

El icono de reloj de la tabla de resultados indica si el programa reconoce un batido
(consulte @main-window).

#note(color: orange)[Calibre la tarjeta de sonido antes de fiarse de la marcha, y otra
vez después de cambiar la entrada de audio o la frecuencia de muestreo (consulte
@calibration).]
