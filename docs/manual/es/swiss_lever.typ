#import "../lib.typ": *
#import "../diagrams.typ": pulses-diagram, sound-diagram

= El sonido del escape suizo de áncora <swiss-lever>

Este capítulo explica qué representan las formas de onda, cómo se relacionan con el escape suizo de áncora y cómo saber si una medición es fiable. Es una lectura de fondo: no hace falta para las mediciones habituales.

La idea principal es que un tic o un toc no es un único golpe. Cada batido contiene varias acciones mecánicas muy próximas. En el sonido suelen distinguirse tres impulsos acústicos principales. tg-expert procesa todo el sonido del batido y extrae de él referencias de tiempo repetibles.

== Cómo produce el escape el tic y el toc

El escape suizo de áncora conecta el tren de rodaje, que entrega la energía del muelle real, con el órgano regulador formado por el volante y la espiral. En cada batido, la elipse del volante mueve el áncora, la rueda de escape se desbloquea, se transmite un impulso y la rueda de escape vuelve a quedar bloqueada. En el batido siguiente se repite la misma secuencia en la paleta opuesta.

=== Las cinco fases mecánicas

#table(
  columns: (25mm, 50mm, 50mm, 50mm),
  inset: 5pt,
  stroke: rgb("B7C1CA"),
  align: (left, left, left, left),
  table.header(
    [Fase], [Qué ocurre], [Sonido probable], [Diagrama]
  ),

  [*1. Desbloqueo*],
  [La elipse entra en contacto con la horquilla del áncora. El áncora empieza a girar y el diente de la rueda de escape abandona la cara de bloqueo de la paleta.],
  [Primer sonido, normalmente bien definido en el tiempo pero más débil que el final.],
  [#align(center, image("../images/fase_1.png", width: 50%))],

  [*2. Impulso*],
  [El diente recorre la cara de impulso. La energía pasa de la rueda de escape a la paleta, al áncora, a la elipse y, por último, al volante.],
  [Un impulso repartido e irregular, que puede fundirse con el sonido del desbloqueo.],
  [#align(center, image("../images/fase_2.png", width: 50%))],

  [*3. Caída*],
  [Al terminar el impulso, la rueda de escape gira libremente un pequeño ángulo hasta que el siguiente diente alcanza la paleta opuesta.],
  [El movimiento libre produce poco sonido. El sonido que se suele asociar a la caída se produce sobre todo al final de esta fase.],
  [#align(center, image("../images/fase_3.png", width: 50%))],

  [*4. Bloqueo*],
  [El siguiente diente golpea la cara de bloqueo de la paleta opuesta y detiene la rueda de escape.],
  [Un golpe fuerte y brusco.],
  [#align(center, image("../images/fase_4.png", width: 50%))],

  [*5. Recorrido hasta el tope*],
  [Tras el primer contacto de bloqueo, el diente se asienta y el áncora recorre todavía un pequeño ángulo hasta llegar al tope.],
  [Ocurre muy cerca del bloqueo. El bloqueo y el tope suelen formar un solo impulso fuerte.],
  [#align(center, image("../images/fase_5.png", width: 50%))],
)

La secuencia exacta es:

#align(center)[
  #box(fill: rgb("F3F5F7"), inset: 9pt, radius: 3pt)[
    *desbloqueo → impulso → caída → bloqueo → recorrido hasta el tope*
  ]
]

El bloqueo empieza antes de que el áncora alcance el tope. Son sucesos consecutivos, pero el intervalo entre ellos es muy corto y sus vibraciones se solapan en una grabación acústica convencional.

=== Los tres impulsos acústicos

La literatura sobre medición de relojes suele describir tres impulsos acústicos principales en cada tic o toc:

+ *Desbloqueo.* La elipse entra en la horquilla e inicia el movimiento del áncora. Este primer sonido da una referencia de tiempo precisa, aunque puede ser relativamente débil.
+ *Impulso.* El diente de la rueda de escape recorre la cara de impulso y el áncora transmite energía al volante. El sonido es menos regular y no siempre aparece como un pico aislado.
+ *Bloqueo y tope.* La caída termina cuando el siguiente diente de la rueda de escape alcanza la cara de bloqueo. Inmediatamente después, el áncora completa su recorrido contra el tope. Este tercer impulso suele ser el más fuerte.

#pulses-diagram([Los tres impulsos acústicos de un tic o un toc, simplificados.])

La forma de onda real contiene oscilaciones bipolares, rebotes y colas de resonancia. Un golpe mecánico breve excita muchas frecuencias en el movimiento, los puentes, la platina, la caja, el cristal y el propio sensor. Por eso la altura de cada pico no depende solo del contacto mecánico, sino también del punto de contacto, la posición del reloj, la presión del micrófono y la respuesta en frecuencia del sistema de grabación.

#note[No interprete cada pico como una pieza concreta. La forma de onda es la respuesta conjunta del escape, el movimiento, la caja, el soporte y el micrófono. El desbloqueo, el impulso y el bloqueo se identifican por sus tiempos. Una oscilación aislada de la forma de onda no se puede atribuir sin ambigüedad a un contacto mecánico concreto.]

=== Diferencias entre el tic y el toc

El tic y el toc corresponden a las acciones alternas de las paletas de entrada y de salida. Lo ideal es que sus tiempos sean simétricos respecto a la posición de equilibrio del volante, pero su forma acústica y su nivel eléctrico pueden diferir. Las causas posibles son las diferencias geométricas entre las paletas, la profundidad del bloqueo, la posición del reloj y una transmisión desigual de las vibraciones al micrófono.

Una diferencia de altura entre los picos del tic y del toc no indica por sí sola un defecto. Son más importantes la estabilidad en el tiempo, la repetibilidad en cada sentido y la separación correcta entre los dos sucesos.

=== Qué se mide en el sonido

#sound-diagram([Cómo se obtienen del sonido la marcha, el error de batido y la amplitud.])

== Cómo procesa el sonido tg-expert

El algoritmo de tg-expert procede del programa de código abierto tg. No clasifica piezas mecánicas ni fases del escape. Convierte el audio en una envolvente, busca la repetición periódica del patrón y mide referencias de tiempo. @algorithm describe los ajustes de cada paso.

=== Pasos del proceso

#table(
  columns: (12mm, 45mm, 99mm),
  inset: 5pt,
  stroke: rgb("B7C1CA"),
  table.header([N.º], [Operación], [Finalidad]),
  [1], [Filtro paso alto], [Reduce la deriva, las vibraciones lentas y el ruido de manipulación.],
  [2], [Supresión de ruido], [Silencia los pasajes de energía anormalmente alta. Solo en modo completo.],
  [3], [Rectificación], [Hace positiva toda la señal.],
  [4], [Filtro paso bajo], [Extrae la envolvente temporal del sonido.],
  [5], [Autocorrelación mediante FFT], [Encuentra la periodicidad sin necesitar una forma de tic fija.],
  [6], [Plegado de ciclos], [Alinea muchos ciclos para crear una forma de onda representativa.],
  [7], [Media recortada], [Descarta los valores más altos (el 20 % de forma predeterminada) para reducir el efecto de los golpes accidentales.],
  [8], [Separación tic/toc], [Busca el batido opuesto cerca de la mitad del período.],
  [9], [Tiempo de alzamiento], [Localiza el principio y el final del alzamiento en cada batido.],
  [10], [Correlación con plantilla], [Localiza los batidos individuales que se dibujan en el diagrama de marcha.],
)

=== Filtrado y envolvente

El filtro paso alto conserva los golpes rápidos y reduce los movimientos lentos y la deriva. La rectificación elimina el signo de la vibración. El filtro paso bajo suaviza la señal rectificada y produce una envolvente de energía. La detección posterior trabaja sobre todo con esta envolvente, no con cada oscilación de alta frecuencia de la señal de audio original.

Esta transformación hace más robusta la detección, pero también significa que tg-expert no intenta separar de forma explícita el desbloqueo, el impulso, la caída, el bloqueo y el tope.

=== Marcha y período

El programa calcula la autocorrelación de la envolvente. Una señal periódica se parece a sí misma cuando se desplaza un número de muestras igual a su período, así que la autocorrelación contiene picos repetidos. Los desplazamientos examinados llegan a dos tercios del sonido analizado, de modo que cada uno compara al menos un tercio de él.

En cada ciclo, el período y el batido se buscan a la vez en cuatro duraciones de sonido. Se elige la más larga que tenga un período estable, y la amplitud y los batidos individuales se obtienen solo de ella.

Cuando se selecciona la frecuencia de batido, el algoritmo busca alrededor del período esperado. Un reloj de 28800 bph hace ocho batidos por segundo:

$ 28800 / 3600 = 8 " batidos/s" $

La separación entre un tic y el toc siguiente es aproximadamente:

$ 1 / 8 = 0.125 " s" $

El período, de un tic al tic siguiente, es de unos 0.25 s. El programa mide este período y busca el toc cerca de su mitad.

La medición de la marcha depende sobre todo de que el patrón se repita de manera uniforme. Por eso un sonido puede dar una marcha convincente aunque el primer sonido, el del desbloqueo, no se distinga del todo bien.

#note(
  [Una buena medición de la marcha no valida automáticamente la de la amplitud. El algoritmo puede seguir la periodicidad con una parte fuerte y estable del sonido. La amplitud, en cambio, depende de que se localicen bien los límites del intervalo de alzamiento.]
)

=== Error de batido

El error de batido describe cuánto difieren los dos intervalos alternos: del tic al toc, y del toc al tic siguiente. tg-expert los compara y muestra B.E. como un valor positivo en milisegundos.

=== Amplitud

La amplitud no se calcula con la altura de la forma de onda. tg-expert estima el tiempo que tarda el volante en recorrer el ángulo de alzamiento y lo combina con el ángulo de alzamiento configurado para el movimiento.

El cálculo supone un movimiento aproximadamente sinusoidal del volante. Con el mismo ángulo de alzamiento, un volante que oscila con una amplitud alta cruza la zona central *a mayor velocidad*. Por tanto:

- un tiempo de alzamiento corto corresponde a una amplitud mayor;
- un tiempo de alzamiento largo corresponde a una amplitud menor.

El tiempo de alzamiento de cada batido se mide en una forma de onda suavizada:

+ *Principio:* un máximo local temprano, después de que el sonido supere un umbral.
  Normalmente está cerca del desbloqueo.
+ *Final:* el primer máximo local del grupo de impulsos final. El grupo más fuerte no
  siempre es el último, así que se comparan hasta cuatro grupos por batido y se usan los
  grupos del tic y del toc cuyas amplitudes coinciden mejor.

Si no se encuentra una pareja aceptable, la amplitud no está disponible. Los dos puntos
son estimaciones acústicas, no una prueba del instante exacto del desbloqueo, del bloqueo
o del tope.

#note(
  [*Si no se detecta el sonido del desbloqueo, la amplitud sale demasiado alta.* Si el primer sonido queda por debajo del umbral de detección, tg-expert empieza a medir demasiado tarde. El tiempo de alzamiento estimado se acorta y la fórmula da una amplitud artificialmente alta. El valor puede seguir pareciendo razonable.]
)

El ángulo de alzamiento también es decisivo. Como multiplica directamente en la ecuación, un error del 4 % en el ángulo introducido produce un error de alrededor del 4 % en la amplitud calculada, con el mismo tiempo de alzamiento medido.

=== Qué distingue el algoritmo

#table(
  columns: (70mm, 86mm),
  inset: 5pt,
  stroke: rgb("B7C1CA"),
  table.header([Elemento], [Tratamiento en tg-expert]),
  [Tic y toc], [Se localizan y se mantienen separados.],
  [Tres impulsos acústicos], [No se clasifican uno a uno. Forman parte de una envolvente compuesta.],
  [Altura del pico], [Influye en la detección y en los umbrales, pero no determina la amplitud.],
  [Tiempo de alzamiento], [Se estima con el principio del sonido y su grupo de impulsos final.],
  [Amplitud del volante], [Se deduce del tiempo de alzamiento, el período y el ángulo de alzamiento configurado.],
)

== ¿Es fiable la medición?

Compruébelo antes de interpretar las cifras.

#table(
  columns: (35mm, 61mm, 60mm),
  inset: 5pt,
  stroke: rgb("B7C1CA"),
  table.header([Indicador], [Buena medición], [Medición dudosa]),
  [Fondo], [Bajo y estable entre batidos.], [Ruido continuo, golpes o nivel de ruido variable.],
  [Desbloqueo], [Inicio visible, limpio y repetible.], [Inicio enterrado, intermitente o variable.],
  [Impulso final], [Fuerte, pero sin recorte.], [Pico plano, saturación o cola de resonancia excesiva.],
  [Tic y toc], [Ambos se detectan siempre.], [Uno desaparece o cambia continuamente.],
  [Diagrama de marcha], [Líneas bien definidas.], [Nubes, saltos o líneas duplicadas.],
  [Marcha], [Estable durante varias ventanas de medición.], [Cambios bruscos sin un cambio físico en el reloj.],
  [Amplitud], [Verosímil y coherente en ventanas de medición equivalentes.], [Saltos grandes mientras la marcha sigue estable.],
)

== Lo que el sonido no puede decirle

La forma de onda de tg-expert sirve para valorar la periodicidad, la estabilidad y la calidad de la detección. También permite relacionar, en general, el principio del sonido con el desbloqueo, la zona intermedia con el impulso y el impulso final con el bloqueo y el tope. Sin embargo, por sí sola no puede diagnosticar una pieza concreta a partir de una resonancia acústica, ni sustituye la inspección directa del escape cuando la señal muestra anomalías persistentes.

== Referencias

1. Witschi Electronic AG. _Testing Methods for Mechanical Watches_. Büren an der Aare, 2025. Secciones “Acoustic Measurement”, “The Beat Noise of the Swiss Lever Escapement”, “Rate Measurement”, “Beat Error” y “Amplitude”.\
   #link("https://www.witschi.com/wp-content/uploads/firmwares/8Z1UtLGf/20251118_witschi_testing-methods-for-mechanical-watches_en.pdf")

2. Israel, Robin. “The Swiss lever escapement - Part 1: For everyone”. _R.I.O. Uhrenwerkstätte_, 28 de octubre de 2026.\
   #link("https://www.rio-uhren.de/en/blog/2026/10/28/schweizer-ankerhemmung/")

3. Velásquez Enriquez, Guido Alfonso. “The Beat Noise Of The Swiss Lever Escapement”. Vídeo, 21 de octubre de 2013. Fuente secundaria basada, según su descripción, en documentación de Witschi, Audemars Piguet y manuales de cronocomparadores.\
   #link("https://www.youtube.com/watch?v=_h6s_-78IwY")
