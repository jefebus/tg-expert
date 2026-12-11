#import "../lib.typ": *

= Sesiones y archivos <files>

== Sesiones

Una sesión es un archivo `.tgj` con todo lo medido en un reloj: los datos del
proyecto, el reloj, sus tramos y sus capturas. La barra de título muestra el nombre del
proyecto y el archivo; `*` significa que hay cambios sin guardar.

/ Sesión nueva: empieza una sesión vacía para el reloj seleccionado en la barra
  superior.
/ Abrir sesión…: sustituye la sesión actual por la de un archivo.
/ Guardar: escribe toda la sesión en su archivo, sea cual sea la pestaña mostrada. La
  primera vez funciona como #ui[Guardar como…].
/ Guardar como…: escribe la sesión en otro archivo, que pasa a ser el de la sesión.

El programa pregunta por los cambios sin guardar antes de cerrar o sustituir una
sesión. Cuenta cualquier cambio en los tramos, las capturas o los datos del proyecto.
También cuentan las lecturas nuevas mientras se graba en una sesión que tiene tramos,
capturas o archivo. Observar la pestaña de tiempo real en pausa o detenida no cuenta.

== Tramos y capturas <runs>

=== Tramos

Un tramo es un período de grabación. #ui[Grabar] lo empieza y #ui[Detener] lo termina.
#ui[Pausar], en el mismo botón que #ui[Grabar], lo interrumpe sin terminarlo. El título
de la pestaña de tiempo real muestra el estado: #ui[Tiempo real ● Tramo 2] mientras se
graba, #ui[Tiempo real ❚❚ Tramo 2] en pausa, y #ui[Tiempo real ■ detenido] cuando no
hay ningún tramo abierto.

- *Inicio.* El programa y #ui[Sesión nueva] empiezan a grabar el tramo 1 por sí solos.
  Al abrir una sesión, queda detenida.
- *#ui[Pausar]* deja el tramo abierto, pero no registra lecturas: para atender una
  llamada, abrir la caja o mover el soporte. Después, #ui[Grabar] sigue con el mismo
  tramo y la misma tendencia, tras el tiempo de estabilización (consulte @settling),
  porque el reloj puede haberse movido. La tendencia muestra la pausa como un hueco.
- *#ui[Detener]* termina el tramo y lo pasa a su propia pestaña, #ui[Tramo 1],
  #ui[Tramo 2]…, con su tendencia, sus correlaciones y la pestaña de tiempo real tal
  como estaba al final.
- *#ui[Grabar]* tras #ui[Detener] empieza un tramo nuevo, con la tendencia vacía. Los
  tramos son mediciones separadas y nunca se unen. Tras una interrupción de más de 10
  minutos, un aviso indica cuánto duró.
- *En pausa o detenido*, la pestaña de tiempo real sigue analizando el sonido, para
  que pueda colocar el reloj y el micrófono, pero no se graba nada ni se pueden hacer
  capturas.

Un tramo terminado se puede eliminar, y se le puede dar un nombre en el campo
#ui[Tramo actual], como en #ui[Tramo 2 tras el ajuste]. Su posición no se puede
cambiar, porque un tramo puede medirse en varias; su tendencia las muestra.

=== Capturas

Una captura conserva un momento: las lecturas, el diagrama de marcha y las formas de
onda. No detiene la grabación.

#note[Una captura no tiene tendencia. La tendencia pertenece al tramo. Para
conservarla, guarde la sesión.]

Las capturas se numeran dentro de su tramo: #ui[2.1] y #ui[2.2] son la primera y la
segunda captura del tramo 2. Si hay una posición definida, aparece a continuación,
como en #ui[2.3 (DU)], y el nombre va tras el número: #ui[2.3 tras el ajuste (DU)].

=== Orden de las pestañas

Después de #ui[Tiempo real] están las capturas del tramo que se está grabando, luego el
tramo más reciente con sus capturas, luego el anterior, y así sucesivamente. La
captura más reciente de cada tramo va primero. Las pestañas de las capturas muestran
una cámara, y su descripción emergente nombra el tramo.

#shot("tabs.png", [Una sesión detenida con dos tramos. La pestaña seleccionada es la
primera captura del tramo 2.], width: 100%)

== Eliminar tramos y capturas <delete>

Hay tres maneras, que hacen lo mismo:

- la × de la pestaña;
- el botón de eliminar junto al campo #ui[Tramo actual] o #ui[Captura actual];
- #ui[Eliminar tramo o captura…] en el menú #ui[Editar].

#note[Una pestaña nunca se cierra sin más: al cerrarla se elimina de la sesión su tramo
o su captura. El programa pregunta antes.]

- Al eliminar una captura se mantienen su tramo y las demás capturas.
- Al eliminar un tramo se eliminan también sus capturas. La pregunta indica cuántas
  hay.
- El tramo que se está grabando no se puede eliminar. Pulse antes #ui[Detener].
- No se cambia la numeración, y el número de un tramo eliminado no se vuelve a usar en
  la sesión.
- El archivo solo cambia con el siguiente #ui[Guardar]. Hasta entonces, al volver a
  abrirlo se recupera lo que contenía.

== Combinar tramos <combine>

Cuando una posición de una medición salió mal, mida de nuevo solo esa posición en un
tramo propio y añádalo al primero, en lugar de repetirlas todas. Elija #ui[Editar] →
#ui[Combinar tramos…], con dos tramos cerrados o más, y elija cuál va #ui[Primero] y
cuál #ui[Después]. Se propone el tramo a la vista detrás del grabado antes que él.

- Las lecturas del segundo tramo van justo detrás de las del primero, con sus
  posiciones, en un único tramo con el número y el nombre del primero. La evaluación
  por posiciones (consulte @positional) tiene entonces las posiciones de ambos.
- Una marca con el título del segundo tramo indica dónde empieza en la tendencia
  (consulte @marks). Sus propias marcas van con sus lecturas.
- La pestaña de tiempo real del tramo combinado es la del segundo, donde terminó. Se
  conservan las notas de ambos, y las capturas del segundo pasan al tramo combinado,
  numeradas después de las del primero.
- Si el segundo se midió con otro ángulo de alzamiento, sus amplitudes se recalculan
  con el del primero. No se pueden combinar tramos medidos con frecuencias distintas.
- Los dos tramos se sustituyen por el combinado. El archivo de la sesión no cambia
  hasta que se guarde.

#note[Todas las lecturas de una posición en ambos tramos cuentan para ella. Para dejar
fuera la posición que salió mal, borre su intervalo de la tendencia del primer tramo
antes de combinar (consulte @delete-range).]

== Guardar

#ui[Guardar] escribe los tramos, las capturas y el tramo que se está grabando, con su
tendencia hasta ese momento. Puede guardar tantas veces como quiera: el tramo en curso
no se duplica. Durante la calibración, la pestaña de tiempo real no se guarda.

El nombre de archivo propuesto es `AAAA-MM-DD nombre del proyecto.tgj`, con la fecha de
hoy, o el nombre del reloj si el proyecto no tiene nombre. Los caracteres que no se
admiten en los nombres de archivo se sustituyen por `_`.

Si no se puede guardar, el archivo anterior queda como estaba y la sesión conserva sus
cambios sin guardar.

== Guardado automático <autosave>

Mientras la sesión tiene cambios sin guardar, o graba un tramo y aún no tiene
archivo, el programa la guarda cada 2 minutos en un archivo de recuperación, `tg-expert-recovery.tgj`, en la carpeta de
configuración. El archivo de la sesión no se modifica y los cambios siguen sin
guardar.

#ui[Guardar], #ui[Sesión nueva], #ui[Abrir sesión…] y salir del programa eliminan el
archivo de recuperación. Si sigue ahí al iniciar el programa, este no se cerró de
forma normal: falló, se fue la luz o se apagó el sistema. El programa ofrece
entonces la sesión:

/ Recuperar: la sesión tal como estaba en el último guardado automático, con su
  archivo, si lo tenía, y sus cambios sin guardar. Guárdela para conservarlos.
/ Eliminar: se elimina el archivo de recuperación y esos cambios se pierden.

Si cierra la pregunta sin responder, el archivo de recuperación se conserva y la
pregunta vuelve al iniciar el programa. Como mucho se pierden los últimos 2
minutos de medición.

== Abrir

- #ui[Abrir sesión…] en el menú #ui[Archivo].
- #ui[Abrir reciente] en el menú #ui[Archivo]: las 4 últimas sesiones abiertas o
  guardadas, la más reciente primero. La descripción emergente muestra la ruta
  completa. Un archivo que no se encuentra sigue en la lista, porque puede estar en una
  unidad sin conectar.
- Doble clic en un archivo `.tgj`, en los sistemas donde está registrado el tipo de
  archivo. El instalador de Windows y `make install` lo registran.
- Indicar un archivo en la línea de comandos: `tg-expert archivo.tgj`. Si indica
  varios, solo se abre el primero.

Cada tramo y cada captura se abren en su propia pestaña, y la sesión queda detenida.
Puede cambiarles el nombre y eliminarlos, pero no cambiar su posición.

=== Continuar una sesión

Pulse #ui[Grabar]. Empieza un tramo nuevo, con el número siguiente; un tramo guardado
no se puede reanudar. El siguiente #ui[Guardar] conserva todo lo del archivo y añade
el tramo nuevo y sus capturas.

Abrir una sesión no cambia el reloj, la frecuencia de batido, el ángulo de alzamiento
ni el valor cal de la barra superior. Un aviso indica si el reloj de la sesión está
entre los relojes guardados y tiene los mismos ajustes. #ui[Usar este reloj] lo
selecciona, para seguir midiendo.

== El reloj de una sesión

El reloj de una sesión es el seleccionado en la barra superior. Si elige otro cuando
la sesión ya tiene capturas o archivo, el programa pregunta si quiere empezar una
#ui[Sesión nueva] para él o #ui[Asociar] con él esta sesión. En ambos casos, las
capturas conservan su nombre, su frecuencia de batido y su ángulo de alzamiento.

== Corregir el reloj o el ángulo de alzamiento <lift-angle-correction>

Si midió con otro reloj seleccionado o con un ángulo de alzamiento equivocado, no tiene
que medir de nuevo:

+ Seleccione la pestaña del tramo o de la captura.
+ Elija #ui[Corregir el reloj o el ángulo de alzamiento…] en el menú #ui[Editar].
+ Elija el reloj guardado correcto, o #ui[(solo el ángulo de alzamiento)] y escriba el
  ángulo.
+ Si hay otros tramos y capturas medidos con el mismo ángulo de alzamiento, elija si
  corrige solo este o todos.
+ Si eligió un reloj, deje marcado #ui[Hacerlo también el reloj de la sesión] para
  usarlo en los datos del proyecto y en el informe.
+ Pulse #ui[Aplicar] y guarde la sesión.

Qué cambia:

- Las amplitudes se recalculan con exactitud, también en la tendencia, en cada posición
  y en el tic y el toc. La marcha y el error de batido no dependen del ángulo de
  alzamiento.
- Una amplitud que queda fuera del rango aceptado, del mínimo configurado a 360°, deja
  de estar disponible. Las amplitudes rechazadas al medir no se pueden recuperar.
- Una línea en las notas deja constancia de la corrección.

#note[La frecuencia de batido no se puede corregir: mida de nuevo. Por eso solo puede
elegir un reloj con la frecuencia de batido de la medición, o con #ui[auto], y las
mediciones con otra frecuencia de batido quedan como están.]

Para corregir el tramo que se está grabando, cambie el ángulo de alzamiento en la barra
superior. Su tendencia empieza de nuevo.

== Informe (PDF) <report>

#ui[Exportar informe…], en el menú #ui[Archivo] (Ctrl+P), escribe un informe PDF de la
sesión en páginas A4. El informe no es un certificado de conformidad con ninguna norma.

#shot("pdf-export.png", [Ejemplo de la primera página de un informe PDF exportado.],
width: 70%)

=== Elegir el contenido

Arriba se elige el tipo de informe:

- #ui[Compacto]: solo la primera página, con el proyecto, las notas, la tabla de
  los tramos, la evaluación por posiciones y la comparación.
- #ui[Completo]: la primera página y después cada tramo con sus tendencias, su
  estado final y sus capturas. Es como se abre el diálogo.
- #ui[Personalizado]: se elige solo en cuanto cambia cualquier casilla de abajo.

#ui[Membrete del taller] pone su taller en el informe (consulte @letterhead). Está
marcado cuando el membrete está en uso, y ningún tipo de informe lo cambia.

La sección #ui[Primera página] elige lo que muestra la primera página:

#table(columns: (34%, 66%),
  table.header([Opción], [Qué incluye]),
  [#ui[Incluir el propietario]], [El nombre del propietario en los datos del proyecto, que de otro modo se omite. Ningún tipo de informe lo cambia.],
  [#ui[Notas del proyecto]], [Las notas generales del proyecto.],
  [#ui[Tabla de los tramos]], [Un resumen de cada tramo y de sus capturas.],
  [#ui[Evaluación por posiciones]], [Para cada tramo medido el tiempo suficiente en dos o más posiciones (consulte @positional).],
  [#ui[Comparación de dos tramos]], [Los tramos #ui[Antes] y #ui[Después] lado a lado (consulte @compare). Se eligen entre los tramos marcados en #ui[Tramos], y el mismo tramo no puede estar en los dos lados. Si #ui[Comparar tramos] está abierta, se eligen sus tramos; si no, los dos últimos. La comparación no se parte: si no cabe en la primera página, empieza en la siguiente.],
)

La sección #ui[Tramos] muestra los tramos en el orden en que se grabaron, con su
duración, incluido el que se está grabando. Al desmarcar un tramo se omite del
informe, también de la primera página. Bajo cada tramo, las partes que tienen
páginas propias:

#table(columns: (34%, 66%),
  table.header([Opción], [Qué incluye]),
  [#ui[Tendencias]], [Las estadísticas, los gráficos de marcha, amplitud y error de batido, y las correlaciones, de todo el tramo.],
  [#ui[Estado final]], [La pestaña de tiempo real tal como estaba al terminar el tramo o al guardar la sesión. En el tramo que se está grabando es #ui[Estado al exportar].],
  [#ui[Capturas]], [Un menú con #ui[Marcar todas], #ui[Desmarcar todas] y una casilla para cada captura del tramo, que se desplaza si hay muchas; el botón indica cuántas están elegidas.],
  [#ui[Estado actual]], [La pestaña de tiempo real en el momento de exportar. Desmarcado de forma predeterminada; no está disponible sin una medición válida ni durante la calibración.],
  [#ui[Otras capturas (archivos antiguos)]], [Las capturas de archivos guardados antes de que existieran los tramos, si las hay.],
)

Abajo, #ui[Color] o #ui[Monocromo] (gráficos en negro y gris, para imprimir), y
el número de páginas que tendrá el informe.

#shot("report-dialog.png", [El diálogo que elige el contenido del informe.], width: 55%)

=== Estructura

+ *Primera página:* la tarjeta del taller (con membrete), los datos del proyecto,
  las notas generales y la tabla de los tramos. Para cada tramo medido el tiempo suficiente en dos o más posiciones, también
  su evaluación por posiciones (consulte @positional).
+ *Cada tramo*, en el orden en que se grabó y en una página nueva: sus datos, sus notas
  y sus tendencias, y después su estado final y sus capturas, cada uno en su página.
+ *Al final:* el estado actual y las otras capturas.

Cada medición se muestra con su propia frecuencia de batido, su ángulo de alzamiento y
su valor cal. Los datos se toman al pulsar #ui[Exportar], así que el informe muestra un
único momento aunque la medición continúe. Exportar nunca cambia la sesión.

=== Membrete del taller <letterhead>

#ui[Membrete del informe…], en el menú #ui[Ajustes], define los datos de su taller
para el informe:

- *En todas las páginas*, la cabecera muestra su logotipo y su empresa en lugar del
  icono y el nombre del programa. El pie sigue indicando que el informe se hizo con
  tg-expert.
- *En la primera página*, una tarjeta como una tarjeta de visita muestra el
  logotipo, la empresa, el nombre del relojero, la dirección, el teléfono, el correo
  electrónico y el NIF.

Marque #ui[Usar el membrete de mi taller] para editar los datos y usarlos. Si lo
desmarca, el informe vuelve a llevar la cabecera del programa, y los datos se
conservan, en gris, para la próxima vez que lo marque.

#shot("report-letterhead.png", [Los datos del taller para el informe.], width: 55%)

Rellene solo lo que quiera mostrar: los campos vacíos no aparecen. El logotipo puede
ser una imagen PNG, JPEG o SVG, también apaisada. #ui[Elegir…] guarda una copia con
los ajustes, así que después el original se puede mover o borrar, y #ui[Quitar] lo
elimina. Nada cambia hasta pulsar #ui[Aplicar].

El membrete es suyo, no de una sesión: es el mismo en todos los informes y no se
guarda en los archivos de sesión. Un informe monocromo muestra el logotipo en grises.
Para exportar un informe sin él, desmarque #ui[Membrete del taller] en el diálogo de
exportación.

=== Formato de las notas <report-notes>

El informe interpreta esta parte de Markdown en las notas:

#table(columns: (46%, 54%),
  table.header([Lo que escribe], [Lo que obtiene]),
  [Una línea en blanco], [Un párrafo nuevo. Un salto de línea simple se conserva.],
  [`#`, `##` o `###` al principio de una línea], [Un título.],
  [`**negrita**`], [Texto en negrita.],
  [`*cursiva*` o `_cursiva_`], [Texto en cursiva.],
  [`-`, `*`, `+` o `1.` y un espacio, al principio de una línea], [Una lista.],
)

Todo lo demás se muestra tal como lo escribió.

== Qué contiene un archivo

De cada tramo y de cada captura:

- su número, su nombre y sus notas, y la posición en el caso de una captura;
- cuándo se hizo, o cuándo empezó y terminó el tramo;
- la marcha, la amplitud, el error de batido, la frecuencia de batido, el ángulo de
  alzamiento y el valor cal;
- el diagrama de marcha, con su zoom y su desplazamiento, y las formas de onda
  promediadas;
- de un tramo, sus estadísticas y su tendencia.

El archivo contiene también los datos del proyecto y las notas generales. No contiene
el sonido.

== Compatibilidad con otras versiones

*Abrir archivos antiguos.* Los archivos guardados con Tg, tg-timer y versiones
anteriores de tg-expert se abren en tg-expert. Algunas cosas pueden faltar o ser
distintas:

- no tienen datos del proyecto y pueden no tener fechas;
- las capturas sin tramo conservan su nombre y van las últimas en las pestañas;
- las capturas guardadas con tendencia la conservan; sin ella, la página
  #ui[Tendencia] muestra un mensaje;
- cada #ui[Estado al guardar] se abre como un tramo;
- las capturas de un tramo guardadas sin número se numeran en el orden en que se
  hicieron.

*Abrir archivos nuevos en programas antiguos.* Los programas antiguos muestran un tramo
como una captura más y pasan por alto lo que no conocen.

#note[Si un programa antiguo vuelve a guardar el archivo, se pueden perder los datos del
proyecto, las notas y la tendencia. Trabaje con una copia.]

El reloj se guarda en el archivo como texto. Abrir un archivo nunca añade ni cambia un
reloj guardado.
