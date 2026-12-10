#import "../lib.typ": *

= El micrófono <microphone>

La mayoría de las malas lecturas se deben al montaje de audio y no al programa: un
micrófono débil o ruidoso, un micrófono demasiado lejos del reloj o el ruido de la
sala.

== Qué micrófono usar

Mejores opciones:

- un micrófono de contacto o una pastilla piezoeléctrica;
- el micrófono de unos auriculares apretado contra la caja;
- un micrófono USB decente apoyado en el reloj.

Suelen ser peores:

- el micrófono integrado de un portátil;
- un micrófono de mesa a distancia;
- los micrófonos con cancelación de ruido o ganancia automática activadas.

El sencillo micrófono de unos auriculares apoyado en la caja suele funcionar mejor
que un micrófono caro a unos centímetros.

== Colocación

- Ponga el micrófono en contacto con la caja, el fondo o el portamovimientos.
- Mantenga quietos el reloj y el micrófono. Un pequeño soporte o una pinza ayudan.
- Si la señal es débil, pruebe en otros puntos de la caja. Un pequeño cambio de sitio
  puede suponer una gran diferencia.
- Al medir posiciones (consulte @measuring), vuelva a comprobar la señal después de
  girar el reloj.

#shot("microphone-setup.jpg", [Un micrófono piezoeléctrico montado en una caja para
medir relojes, con interfaz USB.], width: 60%, shared: true)

== Ganancia

Suba la ganancia hasta que los batidos se vean con claridad en los paneles de formas
de onda y los picos de los tics queden entre −18 y −12 dBFS en el medidor de nivel de
entrada, muy por encima del ruido. Demasiada ganancia amplifica el ruido de la sala y
puede recortar los batidos. #ui[Ajustar], en los ajustes de audio, pone el nivel del
sistema por usted (consulte @audio-setup); la ganancia de un preamplificador sigue
siendo cosa suya.

Desactive las "mejoras" de audio del sistema operativo: la supresión de ruido, el
control automático de ganancia y la cancelación de eco modifican la señal y perturban
la medición.

== Escucha en directo <live-listening>

Pulse #ui[Escuchar LIVE] para oír la entrada actual del micrófono por la salida
seleccionada. Use auriculares: los altavoces pueden realimentar el micrófono, y
tg-expert no puede saber cuál de los dos está conectado. Siempre se oye la entrada
actual, aunque esté seleccionada la pestaña de un tramo o de una captura.

Elija el dispositivo de salida y el volumen de escucha en los ajustes de audio. El
volumen está limitado a propósito, y no cambia la ganancia ni la señal que se mide. Si
el dispositivo de salida desaparece, la escucha se detiene: elija otro y vuelva a
pulsar #ui[Escuchar LIVE].

La escucha le ayuda a:

- oír la fuerza de los batidos en comparación con el ruido de la sala;
- comparar distintos puntos de la caja y distintas presiones de contacto;
- notar golpes o el roce de un cable.

== Ruido

- Trabaje en una sala silenciosa. Apague los ventiladores, los altavoces y los
  aparatos ruidosos cercanos.
- No toque la mesa ni los cables mientras mide.
- Una base blanda bajo el soporte aísla el reloj de las vibraciones de la mesa.
- Deje desactivado el modo ligero salvo que el ordenador sea demasiado lento: omite la
  supresión de ruido (consulte @modes).
