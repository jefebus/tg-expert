#import "../lib.typ": *

= Medición de larga duración <trend>

La marcha de un reloj cambia a medida que se descarga el muelle real y al cambiar de
posición. La *tendencia* registra las lecturas de un tramo durante horas, para que se
vean esos cambios.

#shot("trend.png", [La página Tendencia, con las estadísticas y los gráficos de las
lecturas registradas.])

== Registro

Cada 2 segundos, mientras la señal es buena, el programa registra la marcha, la
amplitud y el error de batido, con la posición seleccionada. Los períodos sin buena
señal se omiten.

#note(color: orange)[La tendencia del tramo actual *se borra y empieza de nuevo* cuando
cambia la frecuencia de batido, el ángulo de alzamiento, el valor cal, la entrada de
audio, la frecuencia de muestreo o cualquier ajuste del algoritmo, y cuando pulsa
#ui[Reiniciar]. Para conservarla, pulse antes #ui[Detener]: el tramo pasa a su propia
pestaña con su tendencia. Después guarde la sesión.]

Si la tendencia del tramo que se está grabando dura 10 minutos o más, el programa
pregunta antes de un cambio así: #ui[Cerrar antes el tramo] conserva el tramo, con
su tendencia, en su propia pestaña, y las lecturas nuevas van a un tramo nuevo;
#ui[Eliminar la tendencia] la empieza de nuevo; #ui[Cancelar] deja el ajuste como
estaba. Durante una medición guiada el tramo no se puede cerrar: eliminar la
tendencia detiene la medición guiada.

Mientras haya un tramo abierto, también en pausa, el ordenador no entra en suspensión, para que una
medición de horas no se corte. La pantalla sí puede apagarse.

La tendencia se detiene a las 100 horas. Durante la calibración no se registra nada.

Con #ui[BEAT] en #ui[auto], el programa puede reconocer por un momento otra frecuencia
de batido mientras se gira el reloj o la señal es débil. Esas lecturas se omiten y la
tendencia continúa. Solo empieza de nuevo si la frecuencia detectada sigue siendo
distinta durante un minuto. En mediciones largas, ponga a mano la frecuencia de batido.

== Tiempo de estabilización <settling>

Las primeras lecturas tras un inicio o un cambio de posición no suelen ser
representativas. #ui[Tiempo de estabilización (s)], en la página #ui[Tendencia] de la
pestaña de tiempo real, las excluye de las estadísticas. El valor predeterminado, 0, lo
desactiva. Un cambio se aplica a la siguiente cuenta atrás.

La cuenta atrás empieza:

- al iniciar el programa;
- con cada tramo nuevo y cada sesión nueva;
- cuando #ui[Grabar] sigue con un tramo en pausa;
- al marcar un ajuste o dar cuerda (consulte @marks);
- al cambiar de una posición a otra, o a #ui[(sin definir)].

Avanza aunque no haya buena señal. #ui[Reiniciar] no la empieza de nuevo.

#note[Seleccione la nueva posición en el programa *antes* de girar el reloj, para que la
cuenta atrás abarque el movimiento.]

Las lecturas tomadas durante la cuenta atrás se conservan, sombreadas en los gráficos y
marcadas como #ui[Estabilización] en los datos exportados, pero no entran en ninguna
estadística ni media. Solo las muestra la columna *actual*. Se guardan con el tramo.

== Marcas de sucesos <marks>

Cuando ajuste el reloj, le dé cuerda o haga cualquier otra cosa que cambie las
lecturas, márquelo en la tendencia mientras se graba un tramo o está en pausa. Pulse
#ui[Marca] junto a la posición en la barra superior, o elija #ui[Marcar un suceso…] en el
menú #ui[Editar] (Ctrl+M), que también funciona con otra pestaña a la vista. Elija qué fue:

/ Ajuste (raqueta, pitón): se ajustó la marcha o el error de batido.
/ Dar cuerda: se dio cuerda al reloj.
/ Nota: cualquier otra cosa, como abrir la caja o cambiar el micrófono.

#shot("mark-dialog.png", [El diálogo de una marca: una nota con su texto.], width: 55%)

Un texto breve es opcional, como #ui[raqueta +2]. La marca se pone al pulsar el botón,
y el tramo queda en pausa mientras el diálogo está abierto: no se graba nada hasta
cerrarlo, de modo que la marca y las lecturas siguientes se juntan. Si el tramo ya
estaba en pausa, sigue en pausa. El tipo elegido se propone la vez siguiente.

- Los gráficos muestran cada marca como una línea de puntos con su texto, o con su tipo
  si no lo tiene. Los códigos de las posiciones salen de las propias lecturas.
- Con marcas, las líneas discontinuas de los gráficos son las medias entre una marca y la
  siguiente, cada una con su número, en lugar de la media de todo el tramo: se ve de un
  vistazo qué hizo cada ajuste. Un cambio de posición también las separa, para no mezclar
  posiciones. Donde no hay sitio para el número queda solo la línea.
- Bajo las estadísticas, una línea compara la marcha, la amplitud y el error de batido
  antes y después de la última marca, con el cambio entre paréntesis:
  #ui[«raqueta +2»: marcha +1.2 → +2.0 s/d (+0.8)]. El antes llega hasta la marca anterior,
  o hasta el inicio. Con varias posiciones, los dos lados son de la actual, y se muestra su
  código. Si no hay lecturas anteriores a la marca en esa posición, la línea da las medias
  desde la marca.
- Tras un ajuste o dar cuerda vuelve a empezar el tiempo de estabilización (consulte
  @settling) al cerrar el diálogo, para dejar fuera las lecturas de un reloj recién
  tocado. Una nota, o #ui[Cancelar], sigue sin él.
- Las marcas se guardan con el tramo, aparecen en el informe PDF y en los datos
  exportados, y se eliminan con un intervalo de la tendencia que las contenga. Si la
  tendencia vuelve a empezar, sus marcas desaparecen con ella.

#note[Mida unos minutos en una posición, ajuste el reloj, marque el ajuste justo después de
hacerlo y vuelva a medir en la misma posición. Para comparar un servicio completo en varias
posiciones, use dos tramos (consulte @compare).]

== Estadísticas desde el inicio

La tabla de la parte superior muestra, para la marcha (s/d), la amplitud (°) y el
error de batido (ms):

- *actual*: la última lectura;
- *media*: el promedio;
- *mín.* y *máx.*;
- *rango*: máx. menos mín.;
- *σ*: la desviación típica.

Cuando las amplitudes del tic y del toc se miden por separado, bajo la fila de la
amplitud aparecen dos filas con sangría, con las mismas estadísticas de cada batido.

Debajo, la página muestra cuánto dura la tendencia, qué parte de ese tiempo tuvo buena
señal, y la frecuencia de batido, el ángulo de alzamiento y el valor cal usados.

== Estadísticas por posición

Si la posición estaba definida durante la grabación, una segunda tabla muestra para
cada posición el tiempo que se midió en ella y la marcha, la amplitud y el error de
batido medios. Las lecturas tomadas sin posición figuran como #ui[sin definir].

Con dos o más posiciones, la página muestra el *error posicional*: la mayor diferencia
entre las marchas medias de las posiciones. Un error posicional pequeño significa que
el reloj está bien ajustado.

== Evaluación por posiciones <positional>

Elija #ui[Evaluación por posiciones…] en el menú #ui[Herramientas] para comparar las
estadísticas por posición de la tendencia con los criterios de cronómetro del COSC
(ISO 3159, movimientos de más de 20 mm). La ventana permanece abierta junto a la
principal. Muestra la tendencia de la pestaña seleccionada, la de tiempo real o la de
un tramo, y se actualiza con cada lectura nueva y al seleccionar otra pestaña. Una
captura no tiene tendencia, así que no se puede evaluar.

La primera tabla muestra las posiciones medidas: el tiempo en cada una, la marcha media
y su σ, la amplitud (con el tic y el toc cuando se miden por separado) y el error de
batido. Una posición solo cuenta si se midió durante al menos 2 minutos; las más cortas
se marcan como #ui[demasiado breve], y las que no cuentan aparecen en gris. Una σ de
más de 5 s/d se marca como #ui[marcha inestable]: la media de esa posición es menos
fiable.

#shot("positional.png", [La evaluación de un tramo medido en cinco posiciones.], width: 75%)

La segunda tabla compara los resultados con los límites:

#table(
  columns: (2.4fr, 1.2fr, 2.6fr),
  table.header([Criterio], [Límite], [Cómo se calcula aquí]),
  [Marcha diaria media], [−4 / +6 s/d], [La media de las marchas de las posiciones;
    todas cuentan igual.],
  [Diferencia horizontal − vertical], [−6 / +8 s/d], [La media de las posiciones
    horizontales (DU, DD) menos la de las verticales (CU, CD, CL, CR).],
  [Mayor diferencia entre posiciones], [≤ 10 s/d], [La mayor marcha media menos la
    menor.],
)

Los valores se comparan tal como se muestran, redondeados a 0.1 s/d, y cada uno se
marca como #ui[dentro] o #ui[fuera].

Lo que se puede evaluar depende de las posiciones medidas:

- Con una sola posición, o sin posición definida, solo se evalúa la marcha diaria
  media: la de esa posición, o la de todas las lecturas. Los demás criterios muestran
  #ui[requiere dos o más posiciones].
- Con dos o más posiciones se evalúa también la mayor diferencia, y la diferencia
  horizontal − vertical cuando hay al menos una posición horizontal y una vertical. En
  ese caso, lo medido sin posición #ui[no se cuenta].

La norma ISO 3159 mide las dos posiciones horizontales y tres verticales; con menos, la
ventana indica cuántas se han contado. Con varias posiciones muestra también dos
indicadores que la norma no limita: la caída de amplitud de las posiciones horizontales
a las verticales y el mayor error de batido de las posiciones.

#note[La evaluación es solo orientativa, no una certificación. La norma ISO 3159 prueba
un movimiento sin caja durante 15 días, en cinco posiciones y a tres temperaturas, con
marchas diarias. Aquí las marchas son las del cronocomparador, y no se pueden evaluar la
variación media y la mayor variación de las marchas (tal como las define la norma), la
variación térmica ni la recuperación de la marcha.]

Un informe PDF incluye la evaluación en su primera página para cada tramo elegido que se
midió en dos o más posiciones (consulte @report).

Para que la evaluación sea útil, ponga la posición en la barra superior antes de girar
el reloj, use un tiempo de estabilización y mida cada posición durante varios minutos.
#ui[Medición guiada…] lo hace paso a paso (consulte @guided).

== Comparar dos tramos <compare>

Para mostrar lo que cambió un servicio o una regulación, mida el reloj en un tramo
antes y en otro después, y elija #ui[Herramientas] → #ui[Comparar tramos…]. Elija el
tramo #ui[Antes] y el tramo #ui[Después]; se propone el tramo a la vista detrás del
grabado antes que él. También se puede comparar el tramo que se está grabando, y la
ventana sigue sus lecturas.

- *Por posición*: para cada posición medida en alguno de los tramos, su tiempo,
  marcha, amplitud y error de batido, de la evaluación por posiciones de cada tramo
  (consulte @positional). Una posición medida en un solo tramo tiene un guion en el
  otro.
- *Tramo completo*: todas las lecturas estabilizadas de cada tramo, como las
  estadísticas de la página Tendencia, y con dos posiciones o más, la media de las
  posiciones y la mayor diferencia entre ellas.

#shot("compare.png", [Dos tramos comparados: antes y después de la regulación.])

Bajo cada magnitud, las columnas #ui[Antes], #ui[Después] y #ui[Cambio], que es
después menos antes. La marcha tiene una más, #ui[Hacia 0]: cuánto se acercó a 0. De
+10 a −3 s/d el cambio es −13, el reloj va ahora 13 s/d más lento, y está 7 más cerca
de 0. El color va en #ui[Hacia 0] para la marcha, y en el cambio para la amplitud y el
error de batido: verde si mejoró, rojo si empeoró: es mejor una marcha más cerca de 0, una amplitud mayor, un error de batido o
una diferencia entre posiciones menores. Los cambios pequeños, dentro de lo que
difieren dos mediciones del mismo reloj, no se colorean:

#table(columns: (40%, 34%, 26%),
  table.header([Magnitud], [Mejor cuando], [Color a partir de]),
  [Marcha], [#ui[Hacia 0] es positivo], [0,5 s/d],
  [Amplitud], [el cambio es positivo], [5°],
  [Error de batido], [el cambio es negativo], [0,05 ms],
  [Mayor diferencia entre posiciones], [#ui[Hacia 0] es positivo], [0,5 s/d],
)

De +3,0 a +2,7 s/d, o de +2 a −2, la marcha no se colorea. El informe puede incluir
la comparación en su primera página (consulte @report). Allí ▲ marca lo que mejoró y
▼ lo que empeoró, con los mismos márgenes, porque el informe puede imprimirse en
gris; no incluye el tiempo, que ya da su evaluación por posiciones.

== Medición guiada <guided>

Elija #ui[Medición guiada…] en el menú #ui[Herramientas] para medir el reloj en una
secuencia de posiciones, una tras otra, en un solo tramo. Una ventana flotante le
acompaña. Lo mismo se puede hacer a mano con #ui[Grabar], #ui[Detener] y el selector de
posición; la ventana solo lo hace más fácil.

Elija primero:

/ Posiciones: una de las secuencias de la tabla.
/ Tiempo por posición (min): cuánto se mide cada posición, sin contar la
  estabilización; de 2 a 60 minutos, 5 de forma predeterminada. Al menos 2 minutos, para
  que cada posición cuente en la evaluación por posiciones.
/ Tiempo de estabilización (s): los segundos que se excluyen tras iniciar cada
  posición. Es el tiempo de estabilización de la página #ui[Tendencia] (consulte
  @settling) y también cambia allí. Si está desactivado, se proponen 30 s.

#table(
  columns: (1.6fr, 2fr),
  table.header([Secuencia], [Posiciones, en este orden]),
  [2 posiciones], [DU, CD],
  [3 posiciones (taller)], [DU, CD, CL],
  [5 posiciones (COSC, ISO 3159)], [DU, DD, CU, CD, CL],
  [6 posiciones], [DU, DD, CU, CD, CL, CR],
)

#ui[Iniciar] selecciona la pestaña de tiempo real, donde se puede seguir la medición. La
ventana muestra el tiempo total y qué tramo se usa. La medición se graba en el tramo en
curso si está vacío: sin lecturas, sin capturas y sin notas. Si no, ese tramo se cierra
en su pestaña y empieza uno nuevo. La primera línea de las notas del tramo describe la
medición, y el tramo se llama #ui[Medición 5 pos], con el número de posiciones. El
programa recuerda lo que eligió.

Después, para cada posición:

1. La ventana muestra la posición y el programa la pone en la barra superior. El tramo
  está en espera: no se graba nada.
2. Coloque o gire el reloj y pulse #ui[Iniciar la medición ahora]. No continúa de forma
  automática: el programa siempre le espera.
3. Transcurre el tiempo de estabilización y después el de medición. La cuenta atrás
  sigue las lecturas de la posición, el mismo tiempo que cuenta la evaluación por
  posiciones: sin señal, el tiempo no avanza y la ventana lo indica. No toque el reloj.
4. Cuando se completa el tiempo, el tramo vuelve a quedar en espera y la ventana pasa
  al frente con la siguiente posición; #ui[Iniciar la medición ahora] tiene el foco, así
  que basta con pulsar Intro.

#shot("guided.png", [La medición guiada en la tercera de cinco posiciones.], width: 55%)

Tras la última posición, la ventana muestra la evaluación por posiciones del tramo
(consulte @positional). Como último paso, #ui[Guardar sesión] y
#ui[Exportar informe…] hacen lo mismo que #ui[Guardar] y #ui[Exportar informe…] en el
menú #ui[Archivo] (consulte @report); el informe muestra la evaluación en su primera
página. #ui[Cerrar] cierra la ventana. El tramo se cierra en su pestaña con el primero
de estos botones que se pulse, y la ventana sigue abierta hasta que la cierre.

Durante la medición están bloqueados #ui[Detener], el selector de posición de la
pestaña de tiempo real, la calibración e #ui[Importar archivo de audio…].
#ui[Grabar]/#ui[Pausar] solo está disponible mientras una posición se estabiliza o se
mide. Sí puede hacer capturas.

- #ui[Pausar], en la ventana o en la barra superior, pausa la posición: para atender
  una llamada o tocar el reloj. Su tiempo no avanza y no se graba nada, pero lo medido
  se conserva. #ui[Continuar] en la ventana, o #ui[Grabar] en la barra superior, sigue con la
  misma posición: se estabiliza de nuevo y después sigue su medición.
- #ui[Detener…] pregunta antes, conserva las posiciones ya medidas y cierra el tramo en
  su pestaña. Cerrar la ventana hace lo mismo.
- Una posición no se puede medir otra vez en la misma medición: empiece una nueva.
- La medición guiada no está disponible con un archivo de audio importado.

#note(color: orange)[Si la tendencia empieza de nuevo, porque cambia un ajuste o pulsa
#ui[Reiniciar], la medición guiada se detiene y se pierden las posiciones medidas.]

== Gráficos

En la parte inferior, tres gráficos comparten un eje de tiempo: marcha, amplitud y error
de batido. Cada uno tiene una línea discontinua en su media cuando esta cae en el rango
visible; con marcas de sucesos, una por cada intervalo entre ellas. Una línea vertical con el código de posición (DU, DD, ...) marca cada cambio de
posición, y una línea de puntos cada marca de suceso (consulte @marks). Los controles
bajo la página ajustan:

/ Marcha: el rango vertical del gráfico de marcha: #ui[Auto], ±10 s/d o ±50 s/d.
/ B.E.: #ui[Todo] escala automáticamente el error de batido; elija < 1 ms o < 2 ms para
  un rango vertical fijo. Los valores mayores aparecen en el borde; los datos
  registrados y las estadísticas no cambian. Este ajuste también se aplica a las
  correlaciones.
/ Mostrar: el tiempo mostrado: #ui[Todo], o las últimas 1, 6 o 24 horas.

== Borrar un intervalo <delete-range>

Un intervalo de malas lecturas, por ruido, por un mal contacto o por los minutos
dedicados a colocar el reloj, se puede recortar de la tendencia sin perder el resto de
la medición:

+ Arrastre sobre los gráficos. El intervalo se sombrea en los tres, y la línea bajo la
  página muestra sus tiempos y cuántas lecturas contiene. También puede ser un silencio,
  sin lecturas. Un clic o #ui[Esc] anulan la selección.
+ Elija #ui[Borrar intervalo seleccionado] en el menú #ui[Editar] y confirme.

Las lecturas posteriores al intervalo se adelantan lo que este duraba, de modo que las
dos partes se unen sin hueco y la tendencia se acorta en ese tiempo. Las estadísticas,
las estadísticas por posición, la evaluación por posiciones, las correlaciones, los
datos exportados y el informe PDF se calculan de nuevo con las lecturas restantes y las
mismas reglas (las lecturas en estabilización y las que no tienen amplitud siguen
excluidas). La tabla de resultados no cambia. En la pestaña de tiempo real, la grabación
continúa. Las marcas de sucesos del intervalo también se eliminan, y la pregunta lo
indica; las posteriores se adelantan con las lecturas.

#note[No se puede deshacer. El archivo solo cambia al guardar la sesión.]

No se puede borrar durante la calibración ni durante una medición guiada.

== Correlaciones

La página #ui[Correlaciones] usa las mismas lecturas registradas. Sus tres gráficos de
dispersión muestran amplitud → marcha, B.E. → marcha y B.E. →
amplitud. Los puntos no se unen, y una relación no demuestra una causa. El selector de
posición muestra todas las posiciones como series separadas o una sola. Los colores y
los símbolos son los mismos en todos los gráficos. #ui[(sin definir)] es una posición
desconocida, no una posición física más.

Los gráficos se actualizan con cada lectura nueva, cada 2 s. Donde las lecturas se
superponen, la más reciente queda encima.

#shot("correlations.png", [La página Correlaciones, con sus tres gráficos de dispersión
y el filtro de posición.])

El selector de tiempo #ui[Mostrar] y los rangos de los ejes se comparten con la página
#ui[Tendencia], con independencia del filtro de posición. Los valores fuera de esos
rangos aparecen en el borde.

Pase el cursor por un punto para ver el tiempo transcurrido, la posición registrada y
los valores disponibles. Una lectura sin amplitud puede aparecer en el gráfico
B.E. → marcha; cero es un valor válido para ambos. Las lecturas en estabilización se
excluyen, aunque siguen contando para los rangos de los ejes de la tendencia. Los
archivos antiguos no las marcan.

Cada lectura tiene la posición seleccionada cuando se registró. Una lectura tomada justo
después de un cambio puede incluir todavía sonido de la posición anterior; un tiempo de
estabilización excluye esas lecturas. Las lecturas de archivos antiguos sin posiciones
se muestran como #ui[(sin definir)].

== Exportar datos <export>

Elija #ui[Exportar datos…] en el menú #ui[Archivo] (Ctrl+E) para guardar la tendencia de
la pestaña seleccionada como archivo CSV.

- Los tiempos son segundos desde el inicio de la tendencia, no horas del día.
- Cada fila lleva el código de posición y los ajustes de la medición, y está marcada
  como #ui[Válido] o #ui[Estabilización].
- Los períodos sin buena señal no tienen filas.
- La amplitud queda vacía cuando no estaba disponible.
- La última columna recoge las marcas de sucesos desde la fila anterior, como
  #ui[Ajuste: raqueta +2].

El algoritmo se indica como #ui[Ligero (personalizado)] o #ui[Completo (personalizado)]
si algún parámetro de medición usado en ese modo difiere de su valor predeterminado. No
cuentan los parámetros de calibración ni, en modo ligero, los de supresión de ruido. Los
archivos antiguos no tienen esta información y se exportan como #ui[Ligero] o
#ui[Completo].

Elija CSV portable (separado por comas y con punto decimal) o, si la interfaz está en
español o alemán, CSV localizado (separado por punto y coma y con coma decimal). El
formato elegido se guarda y se usa en las exportaciones posteriores, también después de
reiniciar el programa. Los nombres de las columnas y los valores descriptivos siguen el
idioma de la interfaz; los códigos de posición son siempre los normalizados. Ambos
formatos usan UTF-8 con marca de orden de bytes, para que Excel reconozca los acentos.

== Prueba de reserva de marcha <power-reserve>

La prueba de reserva de marcha graba el reloj, con la cuerda completa, en una posición
hasta que se para, y mide cuánto tiempo funcionó y cómo cambiaron su marcha y su
amplitud al descargarse el muelle real. Elija #ui[Herramientas] → #ui[Prueba de reserva
de marcha…]. No está disponible con un archivo de audio importado ni durante una
medición guiada.

+ Dé cuerda completa al reloj y colóquelo.
+ Elija la #ui[Posición] para toda la prueba y, si la conoce, la #ui[Reserva nominal]
  que da el fabricante en horas (0 si no se conoce). Después pulse #ui[Iniciar].
+ No toque el reloj ni el micrófono. La prueba puede llevar días: el ordenador no se
  suspende, y la sesión se guarda para recuperarla cada pocos minutos (consulte
  @autosave).

Mientras dura, la ventana muestra el tiempo de marcha en cifras grandes y, con una
reserva nominal, cuánto queda aproximadamente. Debajo están la marcha, la amplitud y el
error de batido de los últimos 5 minutos y los del inicio. #ui[Grabar], #ui[Pausar],
#ui[Detener], la posición y la calibración quedan bloqueados; una marca de suceso
(consulte @marks) no pone el tramo en pausa durante la prueba.

El reloj se ha parado cuando no llega ningún batido durante 5 minutos, y la parada es
la última lectura. Una pérdida más corta de la señal, un ruido o un golpe al micrófono,
no termina la prueba: la ventana indica cuánto tiempo lleva sin batidos. Si los
batidos vuelven después de detectar la parada, la prueba sigue sola, y #ui[Seguir
esperando] sigue a mano. #ui[Terminar prueba…] la termina antes de que el reloj se
pare, con los resultados de las lecturas hasta ese momento. La tendencia admite como
máximo 100 horas: un reloj que siga en marcha entonces termina la prueba con sus
resultados.

Los resultados son los de las pruebas de isocronismo de los relojeros, que comparan el
reloj con la cuerda completa (0 h) con el reloj 24 horas después:

/ Tiempo de marcha: desde la primera lectura hasta la parada, frente a la reserva
  nominal si se indicó.
/ Inicio, A las 24 h, Final: marcha, amplitud y error de batido promediados en 10
  minutos, al inicio (tras el tiempo de estabilización), hacia las 24 horas (si
  funcionó tanto) y antes de pararse.
/ Isocronismo 0–24 h: cuánto cambiaron la marcha y la amplitud en las primeras 24
  horas.
/ Marcha media: de toda la prueba, con el tiempo que adelantó o atrasó.
/ Cambio de amplitud: grados por hora en las primeras 24 horas.
/ Amplitud por debajo de 200° y 180°: cuándo la amplitud, promediada en 10 minutos,
  bajó de esos valores. Por debajo de unos 180° la marcha deja de ser estable, y el
  final de la reserva está cerca.

#ui[Finalizar] pone los resultados en las notas del tramo, para que vayan en el
informe, marca la parada en la tendencia y cierra el tramo en su pestaña. El tramo se
llama #ui[Reserva].

#note[Es normal que la amplitud baje hasta unos 40° en las primeras 24 horas. La misma
prueba se puede hacer a mano: #ui[Detener] el tramo en curso, #ui[Grabar] y dejar el
reloj hasta que se pare.]

