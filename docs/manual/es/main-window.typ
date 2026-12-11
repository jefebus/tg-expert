#import "../lib.typ": *

= La ventana principal <main-window>

#shot("main-window.png", [La ventana principal mientras se mide un reloj de 28800 bph.])

La ventana tiene una barra de menús, una barra superior, una fila de pestañas, la
tabla de resultados, el diagrama de marcha a la izquierda y, a la derecha, la página
#ui[Formas de onda], #ui[Tendencia] o #ui[Correlaciones]. La primera pestaña es la
*pestaña de tiempo real*, con la medición en curso. Las demás contienen tramos y
capturas (consulte @concepts).

== La barra superior

De izquierda a derecha:

/ Reloj: la lista de relojes guardados. Al seleccionar uno se ponen su frecuencia de
  batido y su ángulo de alzamiento. El botón de guardar conserva los valores actuales
  con un nombre, y el de borrar elimina el reloj seleccionado.
/ BEAT: la frecuencia de batido en bph. Elija un valor de la lista, escriba otro o
  elija #ui[auto] para que el programa la encuentre.
/ L.A.: el ángulo de alzamiento en grados, de 10 a 90.
/ Botón de audio: muestra la entrada de audio en uso. Haga clic en él para abrir los
  ajustes de audio.
/ Escuchar LIVE: reproduce la entrada de audio por los auriculares (consulte
  @live-listening).
/ cal: el valor cal, de −100 a +100 s/d. Lo rellena la calibración; también se
  puede escribir.
/ Posición: la posición del reloj: esfera arriba, esfera abajo, corona arriba, corona
  abajo, corona izquierda, corona derecha o sin definir.
/ Marca: marca un suceso en la tendencia del tramo: un ajuste, dar cuerda o una nota
  (consulte @marks).
/ Grabar / Pausar: empieza un tramo, lo pausa y sigue con él (consulte @runs).
/ Detener: termina el tramo, que pasa a su propia pestaña.
/ Capturar medición: conserva la medición actual en una pestaña nueva, sin detener la
  grabación. Solo está disponible mientras se graba.
/ Captura actual / Tramo actual: el nombre de la captura o del tramo de la pestaña
  seleccionada, que se puede editar, con un botón para eliminarlo.

== Los menús

#block(breakable: false, table(columns: (18%, 82%),
  table.header([Menú], [Entradas]),
  [Archivo], [#ui[Sesión nueva], #ui[Abrir sesión…], #ui[Abrir reciente],
    #ui[Importar archivo de audio…] (consulte @recordings), #ui[Guardar],
    #ui[Guardar como…], #ui[Exportar datos…] (consulte @export),
    #ui[Exportar informe…] (consulte @report) y #ui[Salir].],
  [Editar], [#ui[Marcar un suceso…] (consulte @marks),
    #ui[Borrar intervalo seleccionado] (consulte @delete-range),
    #ui[Eliminar tramo o captura…] (consulte @delete), #ui[Combinar tramos…]
    (consulte @combine) y
    #ui[Corregir el reloj o el ángulo de alzamiento…] (consulte
    @lift-angle-correction).],
  [Ver], [#ui[Panel de proyecto y notas] (consulte @notes-panel).],
  [Ajustes], [#ui[Ajustes de audio…] (consulte @audio-setup),
    #ui[Configuración del algoritmo…] (consulte @algorithm-configuration) y
    #ui[Membrete del informe…] (consulte @letterhead).],
  [Herramientas], [#ui[Iniciar calibración] o #ui[Detener calibración] (consulte
    @calibration), #ui[Medición guiada…] (consulte @guided), #ui[Prueba de reserva de
    marcha…] (consulte @power-reserve), #ui[Evaluación por posiciones…] (consulte
    @positional) y #ui[Comparar tramos…] (consulte @compare).],
  [Ayuda], [#ui[Manual de usuario] y #ui[Acerca de tg-expert], con la versión, la
    licencia y un enlace al código fuente.],
))

== Atajos de teclado

#table(columns: (22%, 28%, 22%, 28%),
  table.header([Atajo], [Acción], [Atajo], [Acción]),
  [Ctrl+Espacio], [Hacer una captura], [Ctrl+E], [Exportar datos],
  [Ctrl+N], [Sesión nueva], [Ctrl+P], [Exportar informe],
  [Ctrl+O], [Abrir sesión], [F1], [Manual de usuario],
  [Ctrl+S], [Guardar], [Ctrl+Q], [Salir],
  [Ctrl+Mayús+S], [Guardar como], [Ctrl+M], [Marcar un suceso],
)

Un atajo solo funciona mientras está disponible su entrada de menú o su botón.

== La tabla de resultados

La tabla de la parte superior de cada pestaña muestra:

/ RATE: la marcha en s/d (segundos por día), corregida con el valor cal.
/ AMP.: la amplitud en grados, cuando se puede medir. Cuando el tic y el toc se miden
  por separado, ambos aparecen entre paréntesis tras la media: `244° (246°/242°)` son
  246° del tic y 242° del toc.
/ B.E.: el error de batido en ms.
/ L.A.: el ángulo de alzamiento usado.
/ BEAT: la frecuencia de batido usada, en bph. Un valor marcado con \~ es una
  estimación libre, que aparece cuando la señal no coincide con la frecuencia de
  batido seleccionada.

A la izquierda de la tabla, un icono de reloj muestra el estado de la señal:

#block(breakable: false, table(columns: (22%, 78%),
  table.header([Icono de reloj], [Estado]),
  [#clock-icon("no-input") *0*], [No hay entrada de audio.],
  [#clock-icon("no-beat") *?*], [Hay audio, pero todavía no se ha reconocido una frecuencia de batido.],
  [#clock-icon("other-beat") *!*], [No hay un ritmo válido a la frecuencia de batido seleccionada.],
  [#clock-icon("ok")], [Se detectan audio y un período de batido válido.],
))

Los cuatro cuadrados de al lado son las cuatro ventanas de análisis; un cuadrado se
enciende cuando su ventana tiene un período válido. Pase el cursor por el icono para
ver esta explicación en el programa.

== El diagrama de marcha

El diagrama de marcha dibuja cada batido como un punto. El batido más reciente está
abajo, y los anteriores van subiendo. Las marcas de la izquierda son el tiempo desde que
empezó la medición, en minutos y segundos.

#shot("paper-strip.png", [El diagrama de marcha con sus controles. El tic y el toc
forman dos líneas próximas, y al lado se ve la evolución de la amplitud.],
width: 45%)

Cómo leerlo:

- *Líneas verticales:* el reloj va en hora.
- *Líneas que hacia arriba se inclinan a la derecha:* el reloj adelanta.
- *Líneas que hacia arriba se inclinan a la izquierda:* el reloj atrasa.
- *Dos líneas separadas*, una del tic y otra del toc en otro color: hay error de
  batido.
- *Puntos dispersos:* la señal es mala o el movimiento es irregular.

#strips([El mismo reloj en hora, adelantando 20 s/d, atrasando 20 s/d, con error de
batido y con mala señal.],
  on-time: [En hora],
  gains: [Adelanta],
  loses: [Atrasa],
  beat-error: [Error de batido],
  poor-signal: [Mala señal],
)

La leyenda de la parte inferior indica las demás líneas:

- *amplitud*: la línea rosa, que se lee en la escala de grados de arriba;
- *guía de marcha*: las líneas azules discontinuas, que se inclinan según la marcha
  medida, suavizada durante unos 10 segundos. Cuando los puntos van paralelos a
  ellas, la marcha es estable.

Dos escalas en la parte superior comparten las líneas verticales de la cuadrícula: la
amplitud en grados y el tiempo en ms. Un punto que cruza un margen lateral reaparece
en el opuesto. Cerca de un margen, un punto puede aparecer en los dos lados.

Los botones bajo el diagrama:

/ < y >: desplazan el diagrama una división de la cuadrícula.
/ Borrar: borra el diagrama y lo empieza de nuevo (solo en la pestaña de tiempo real).
/ Centrar: pone el batido más reciente en el centro del diagrama.
/ −, 1x, +: zoom, de 0.25× a 8×. A 1×, el diagrama tiene unos 30 ms de ancho. #ui[1x]
  vuelve a ese nivel.

Los ajustes bajo los botones:

/ Marca Y (s): el tiempo entre las marcas del eje vertical, en segundos. + y − lo
  cambian en 1 s. Puede escribir valores menores, como 0.5.
/ Ventana Y (s): el tiempo que se muestra en vertical, en segundos.

== Los paneles de formas de onda <waveforms>

La página #ui[Formas de onda] muestra el sonido promediado de los batidos:

/ Tic: el sonido promediado del primer batido.
/ Toc: el sonido promediado del segundo batido.
/ Período completo: el tic y el toc juntos, ambos resaltados.

#shot("waveform-panels.png", [Los paneles de formas de onda. En cada batido se ven los
chasquidos separados del escape.])

Unos chasquidos nítidos y separados indican una buena señal. Una forma de onda plana o
borrosa indica que el micrófono no capta bien el reloj.

Los paneles del tic y del toc tienen una escala en ms abajo y una escala de amplitud
en grados arriba. Cuando la amplitud se acepta, muestran también cómo se midió:

- la *línea azul* marca el inicio del tiempo de alzamiento, cerca del desbloqueo;
- la *línea del color de la amplitud* marca su final, en el grupo de impulsos final;
- la *curva verde* es la forma de onda suavizada con la que se encuentran ambos. Las
  capturas de versiones anteriores pueden no tenerla.

Las dos escalas parten de 0 ms, la media de los finales del tiempo de alzamiento
detectados hasta el momento. Permanecen quietas: si un análisis encuentra otro final,
solo se mueve su línea. La amplitud que aparece en AMP. sale de la distancia entre las
dos líneas. La media empieza de nuevo con #ui[Borrar], con una sesión nueva o con
otro reloj, otra entrada, otra frecuencia u otro ángulo de alzamiento. También tras unos
cinco segundos sin batido, o cuando el sonido cambia durante unos dos segundos.

La vista se amplía hacia la izquierda cuando hace falta para incluir la amplitud
mínima configurada. Esto solo cambia la presentación.

La línea bajo los paneles indica lo que falta. Pase el cursor por ella si el texto
aparece cortado.

/ Amplitud no disponible: se detecta el batido, pero no se puede medir la amplitud.
  RATE y B.E. siguen disponibles, aunque B.E. es menos preciso.
/ Solo marcha: el período es estable, pero no se pueden separar el tic y el toc. Solo
  se actualiza RATE: no hay error de batido, amplitud ni forma de onda, y el diagrama
  de marcha y la tendencia no reciben nada nuevo hasta que se vuelven a detectar el
  tic y el toc.

Las páginas #ui[Tendencia] y #ui[Correlaciones] se describen en @trend.

== El panel de proyecto y notas <notes-panel>

Este panel contiene los datos de la sesión y sus notas. Muéstrelo u ocúltelo con
#ui[Panel de proyecto y notas] en el menú #ui[Ver]. Flota sobre la parte derecha de
las pestañas; arrastre su borde izquierdo para cambiar el ancho.

/ Proyecto: #ui[Nombre del proyecto], #ui[Referencia del trabajo], #ui[Propietario] y
  #ui[Último servicio], en el grupo plegable #ui[Identificación]; el reloj de la
  sesión, que se elige en la barra superior; y las #ui[Notas generales].
/ Medición: las notas del tramo o de la captura de la pestaña seleccionada. En la
  pestaña de tiempo real son las del tramo que se está grabando, y pasan con él a su
  pestaña al pulsar #ui[Detener]. Detenido no hay ningún tramo en el que escribir
  notas, y la página lo indica.

#shot("notes_project.png", [La página Proyecto, con los datos de identificación y las
notas generales.], width: 50%)

#shot("notes_measurement.png", [La página Medición, con las notas de una
captura.], width: 55%)

Escriba #ui[Último servicio] como `AAAA`, `AAAA-MM` o `AAAA-MM-DD`. Una fecha no
válida se muestra en rojo y no se guarda.

Lo que escribe cambia la sesión enseguida; no hay botón Aplicar. Las notas son texto
sin formato, de hasta 64 KiB cada una, y admiten un formato sencillo para el informe
PDF (consulte @report-notes).
