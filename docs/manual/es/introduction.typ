#import "../lib.typ": *

= Introducción

tg-expert escucha un reloj mecánico por la entrada de audio del ordenador y mide
cómo funciona el movimiento. Hace el trabajo de un cronocomparador, con un
micrófono en lugar de un sensor específico.

Para medir un reloj ahora mismo, vaya a @quick-start.

== Qué mide un cronocomparador

Un movimiento mecánico produce dos sonidos por cada oscilación del volante, el
*tic* y el *toc*. Cada uno de ellos es un *batido*: un grupo de chasquidos breves
del escape. A partir de los tiempos de los batidos, el programa obtiene:

/ Marcha: cuánto adelanta o atrasa el reloj, en segundos por día (s/día). Una
  marcha de +5 s/día significa que el reloj adelanta 5 segundos cada día.
/ Amplitud: cuánto gira el volante desde su posición de reposo, en grados. Un
  movimiento sano y con toda la cuerda suele dar entre 270° y 310° con la esfera
  arriba. Una amplitud baja suele indicar un muelle real débil, aceite sucio o
  desgaste.
/ Error de batido: cuánto difieren los intervalos de tic a toc y de toc a tic, en
  milisegundos. Cero significa que el volante está centrado.

Para calcularlos hacen falta dos datos del movimiento:

/ Frecuencia de batido: el número de batidos por hora (bph) para el que está
  diseñado el movimiento, como 18000, 21600, 28800 o 36000. La marcha se calcula
  respecto a este valor, así que debe ser correcto.
/ Ángulo de alzamiento: el ángulo, en grados, en el que el volante está en contacto
  con el escape. Lo publica el fabricante. Un ángulo de alzamiento equivocado da una
  amplitud equivocada, pero no afecta a la marcha ni al error de batido.

== Qué puede hacer tg-expert

- Medir la marcha, la amplitud y el error de batido en tiempo real y en cualquier
  posición.
- Detectar la frecuencia de batido de un movimiento desconocido.
- Mostrar los batidos en un diagrama de marcha, donde se ven las irregularidades.
- Grabar hasta 100 horas, con estadísticas por posición.
- Guiarle por una secuencia de posiciones y comparar los resultados con los
  criterios del COSC.
- Analizar archivos de audio WAV y FLAC.
- Guardar en un solo archivo todo lo medido en un reloj y exportarlo como informe
  PDF o como datos CSV.

== En qué se diferencia de un cronocomparador físico

- *El micrófono importa.* Un cronocomparador físico tiene un sensor piezoeléctrico
  que sujeta el reloj. Un micrófono capta también el ruido de la sala, así que hay
  que cuidar más el montaje (consulte @microphone).
- *Hay que calibrar.* Un cronocomparador físico tiene su propio oscilador de
  referencia. tg-expert depende del reloj de la tarjeta de sonido, que puede
  desviarse varios segundos por día (consulte @calibration).
- *No hay soporte de posiciones.* Usted coloca el reloj en cada posición e indica al
  programa cuál es.
- *La exactitud depende del montaje.* Con un buen micrófono contra la caja, una sala
  silenciosa y la tarjeta de sonido calibrada, las lecturas se repiten con una
  diferencia de una fracción de segundo por día. Con un mal montaje, las cifras
  pueden engañar.
