#import "../lib.typ": *
#import "../diagrams.typ": position

= Medir un reloj <measuring>

== Tramos, capturas, sesiones y tendencia <concepts>

Cuatro palabras aparecen en todo el manual:

/ Tramo: un período de grabación. Empieza con #ui[Grabar] y termina con
  #ui[Detener]; #ui[Pausar] lo interrumpe sin terminarlo.
/ Tendencia: la evolución de las lecturas de un tramo: marcha, amplitud y error de
  batido a lo largo del tiempo. Pertenece al tramo.
/ Captura: un momento de un tramo: su tabla de resultados, su diagrama de marcha y sus
  formas de onda. No tiene tendencia.
/ Sesión: todo lo medido en un reloj, con todos sus tramos y capturas. Se guarda como
  un solo archivo `.tgj`.

Los detalles están en @runs.

== Poner la frecuencia de batido y el ángulo de alzamiento

+ Busque la frecuencia de batido y el ángulo de alzamiento del movimiento. Ambos
  figuran en las hojas de datos de los movimientos y en las obras de relojería.
+ Ponga en #ui[BEAT] la frecuencia de batido. Si no la conoce, elija #ui[auto].
  Funciona con la mayoría de los relojes, pero puede equivocarse si la señal es débil.
+ Ponga en #ui[L.A.] el ángulo de alzamiento. Muchos movimientos habituales usan entre
  50° y 53°. Si no lo conoce, el valor predeterminado de 52° es razonable, pero la
  amplitud será aproximada.

#note[Al cambiar la frecuencia de batido, el ángulo de alzamiento o el valor cal, la
tendencia del tramo actual empieza de nuevo.]

== Relojes guardados

Para un reloj que mide a menudo, ponga su frecuencia de batido y su ángulo de
alzamiento, pulse el botón de guardar junto a la lista de relojes y dele un nombre. Al
seleccionar el reloj más adelante se ponen ambos valores. El botón de borrar elimina
de la lista el reloj seleccionado.

== Posiciones

Un reloj funciona de forma distinta en cada posición, porque la gravedad actúa de
forma distinta sobre el volante. Los cronocomparadores usan estas posiciones
normalizadas:

#table(
  columns: (1fr,) * 6,
  align: center + horizon,
  table.header([DU], [DD], [CU], [CD], [CL], [CR]),
  position("DU"),
  position("DD"),
  position("CU"),
  position("CD"),
  position("CL"),
  position("CR"),
  [Esfera arriba],
  [Esfera abajo],
  [Corona arriba],
  [Corona abajo],
  [Corona izquierda],
  [Corona derecha],
)

En DU y DD el reloj está tumbado. En las demás posiciones está vertical, visto de
frente, y la corona (en naranja) apunta hacia arriba, abajo, la izquierda o la derecha.

Seleccione la nueva posición en la barra superior *antes* de girar el reloj. La
posición se graba con las lecturas y las capturas. Después compruebe la señal y espere
alrededor de un minuto, para que las lecturas se estabilicen.

== Hacer capturas

#ui[Capturar medición] (Ctrl+Espacio) conserva la medición actual en una pestaña
nueva. Su título lleva el número del tramo, el número de la captura y la posición:
#ui[2.3 (DU)] es la tercera captura del tramo 2, con la esfera arriba.

En la pestaña de una captura puede:

- añadir un nombre en el campo #ui[Captura actual], que aparece tras el número;
- cambiar la posición en la barra superior, hasta que la sesión se guarde y se vuelva
  a abrir;
- eliminar la captura con la × del título de la pestaña.

#note[La × no se limita a cerrar la pestaña: elimina la captura de la sesión. El
programa pregunta antes (consulte @delete).]

== Una sesión típica

+ Seleccione esfera arriba, coloque el reloj y espere a que las lecturas se
  estabilicen.
+ Haga una captura.
+ Seleccione la siguiente posición, gire el reloj, espere y haga otra captura.
+ Repítalo con las demás posiciones.
+ Guarde la sesión. Un solo archivo contiene todas las capturas (consulte @files).

#ui[Medición guiada…], en el menú #ui[Herramientas], le lleva por las posiciones y
controla el tiempo de cada una (consulte @guided).
