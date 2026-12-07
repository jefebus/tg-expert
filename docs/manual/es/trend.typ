#import "../lib.typ": *

= Medición a largo plazo <trend>
La marcha de un reloj cambia a medida que se desarma el muelle real y cuando
el reloj cambia de posición. La página #ui[Tendencia] registra la medición a
lo largo de horas, para que estos cambios se hagan visibles.
#shot("trend.png", [La página Tendencia con estadísticas y gráficas de las
lecturas registradas.])
== Registro
Cada 2 segundos, mientras la señal es buena, el programa registra la marcha, la
amplitud y el error de batido, junto con la posición seleccionada. Los
períodos sin una buena señal se omiten.
El registro vuelve a empezar cuando cambia un ajuste que modifica los
resultados: los bph, el ángulo de alzamiento, cal, la entrada de audio, la
frecuencia de muestreo o el algoritmo ligero. #ui[Reiniciar] lo reinicia a
mano. El registro se detiene a las 100 horas.
Con #ui[BEAT] ajustado a #ui[auto], el programa puede reconocer brevemente otra
frecuencia de batido mientras se gira el reloj o cuando la señal es débil.
Esas lecturas se omiten y el registro continúa. Solo una frecuencia de batido
detectada que se mantenga distinta durante un minuto reinicia el registro.
Para registros largos, ajuste la frecuencia de batido a mano.
Durante la calibración no se registra nada.

== Estabilización al inicio y tras cambiar de posición

En la página de tendencia en tiempo real, ajusta #ui[Tiempo de estabilización
(s)] (0 por defecto, lo que la desactiva). El ajuste se guarda entre
sesiones y los cambios se aplican a la siguiente cuenta atrás.

La cuenta atrás comienza al iniciar la aplicación y continúa incluso sin
buena señal, para excluir las primeras lecturas afectadas por la ventana de
suavizado.
Selecciona la nueva posición en el programa *antes* de mover físicamente el
reloj. Al cambiar desde una posición definida a otra, incluida #ui[sin
definir], la cuenta atrás empieza inmediatamente y continúa incluso sin buena
señal. Volver a una posición usada anteriormente la inicia de nuevo. La
posición seleccionada al iniciar el registro no necesita cambiarse para que
se aplique la cuenta atrás inicial. #ui[Reiniciar] no inicia ni reinicia la
cuenta atrás; si hay una activa, continúa.

Las lecturas con buena señal durante la cuenta atrás se conservan, se
resaltan en las gráficas y se marcan como #ui[Estabilización] en el CSV. Se
excluyen de las estadísticas generales y por posición, incluidos el error
posicional y las medias de las gráficas. La columna *actual* sigue mostrando
la última lectura. Las capturas guardan estas marcas; las versiones antiguas
del programa pueden ignorarlas.

== Estadísticas desde el inicio
La tabla de la parte superior muestra, para la marcha (s/día), la amplitud (°)
y el error de batido (ms):
- *actual*: la última lectura;
- *media*: el promedio;
- *mín.* y *máx.*;
- *rango*: máx. menos mín.;
- *σ*: la desviación típica.

Cuando las amplitudes de tic y toc se miden por separado, aparecen dos filas
indentadas bajo la fila de amplitud, con las mismas estadísticas para cada
golpe de forma independiente.
Debajo, la página muestra cuánto tiempo lleva el registro, el porcentaje de
ese tiempo con buena señal, y los bph, el ángulo de alzamiento y el valor cal
usados.
== Estadísticas por posición
Cuando se ha indicado la posición durante el registro, una segunda tabla
muestra, para cada posición: el tiempo que se ha pasado en ella, y la marcha,
la amplitud y el error de batido medios. Las lecturas tomadas sin posición
indicada aparecen como #ui[sin definir].
Con dos o más posiciones, la página muestra el *error posicional*: la mayor
diferencia entre las marchas medias de las posiciones. Un error posicional
pequeño indica que el reloj está bien ajustado.

== Evaluación por posiciones <positional>

Elija #ui[Evaluación por posiciones…] en el menú #ui[Herramientas] para
comparar las estadísticas por posición de la tendencia con los criterios de
cronómetro de la COSC (ISO 3159, movimientos de más de 20 mm). La ventana
queda abierta junto a la principal. Muestra la tendencia de la pestaña
seleccionada, la de tiempo real o un tramo, y se actualiza con cada nueva
lectura y al seleccionar otra pestaña. Una captura no tiene tendencia, así que
no se puede evaluar.

La primera tabla lista las posiciones medidas: el tiempo en cada una, la
marcha media y su σ, la amplitud (con tic y toc cuando se miden por separado)
y el error de batido. Una posición solo cuenta si se ha medido al menos 2
minutos; las más cortas se marcan #ui[demasiado breve], y las posiciones que
no se cuentan aparecen en gris. Una
σ de más de 5 s/d se marca #ui[marcha inestable]: la media de esa posición es
menos fiable.

La segunda tabla compara los resultados con los límites:

#table(
  columns: (2.4fr, 1fr, 2.6fr),
  [*Criterio*], [*Límite*], [*Cómo se calcula aquí*],
  [Marcha diaria media], [−4 / +6 s/d], [La media de las marchas medias de
    las posiciones; cada posición cuenta lo mismo.],
  [Diferencia horizontal − vertical], [−6 / +8 s/d], [La media de las
    posiciones horizontales (DU, DD) menos la media de las verticales (CU, CD,
    CL, CR).],
  [Mayor diferencia entre posiciones], [≤ 10 s/d], [La mayor marcha media
    menos la menor.],
)

Los valores se comparan tal como se muestran, redondeados a 0,1 s/d, y cada
uno se marca #ui[dentro] o #ui[fuera].

Lo que se puede evaluar depende de las posiciones medidas:

- Con una sola posición, o sin posición indicada, solo se evalúa la marcha
  diaria media: la de esa posición, o la de todas las lecturas. Los demás
  criterios muestran #ui[requiere dos o más posiciones].
- Con dos o más posiciones se evalúa también la mayor diferencia, y la
  diferencia horizontal − vertical cuando hay al menos una posición
  horizontal y una vertical. Las lecturas sin posición quedan entonces
  marcadas #ui[no se cuenta].

La ISO 3159 mide las dos posiciones horizontales y tres verticales; con menos,
la ventana indica cuántas se han contado. Con varias posiciones muestra además
dos indicadores que la norma no limita: la caída de amplitud de las posiciones
horizontales a las verticales y el mayor error de batido de las posiciones.

#note[La evaluación es solo una orientación, no una certificación. La ISO 3159
ensaya un movimiento sin caja durante 15 días, en cinco posiciones y a tres
temperaturas, con marchas diarias. Aquí las marchas son las del
cronocomparador, y no se pueden evaluar la variación media ni la mayor
variación de las marchas, la variación térmica ni la recuperación de la
marcha.]

El informe PDF incluye la evaluación en su primera página para cada tramo
elegido medido en dos o más posiciones (véase @files).

Para que la evaluación sea útil, indique la posición en la barra de medición
antes de girar el reloj, use un tiempo de estabilización y mida cada posición
durante varios minutos. #ui[Medición guiada…] lo hace paso a paso (véase
@guided).

== Medición guiada <guided>

Elija #ui[Medición guiada…] en el menú #ui[Herramientas] para medir el reloj
en una secuencia de posiciones, una tras otra, en un solo tramo. Una ventana
flotante le guía. Lo mismo puede hacerse a mano con #ui[Grabar]/#ui[Pausar]
y el selector de posición; la ventana solo lo facilita.

Primero elija:

/ Posiciones: una de las secuencias de la tabla.
/ Tiempo por posición (min): cuánto se mide cada posición, sin contar la
  estabilización; de 2 a 60 minutos, 5 por defecto. Al menos 2 minutos, para
  que cada posición cuente en la evaluación por posiciones.
/ Tiempo de estabilización (s): los segundos que se descartan tras iniciar
  cada posición. Es el tiempo de estabilización de la página Tendencia y
  también cambia allí. Si la estabilización está desactivada, se sugieren
  30 s.

#table(
  columns: (1.6fr, 2fr),
  [*Secuencia*], [*Posiciones, en este orden*],
  [2 posiciones], [DU, CD],
  [3 posiciones (taller)], [DU, CD, CL],
  [5 posiciones (COSC, ISO 3159)], [DU, DD, CU, CD, CL],
  [6 posiciones], [DU, DD, CU, CD, CL, CR],
)

#ui[Iniciar] selecciona la pestaña de tiempo real, donde puede seguirse la
medición. La ventana muestra el tiempo total y qué tramo se usa. La medición se graba
en el tramo en curso si está vacío: sin lecturas, sin capturas y sin notas.
Si no, ese tramo se cierra en su pestaña y empieza un tramo nuevo. La
primera línea de las notas del tramo describe la medición. El programa
recuerda sus elecciones.

Después, para cada posición:

1. La ventana muestra la posición y el programa la indica en la barra
  superior. El tramo está en espera: no se graba nada.
2. Coloque o gire el reloj y pulse #ui[Iniciar la medición ahora]. No hay
  continuación automática: el programa siempre le espera.
3. Transcurre el tiempo de estabilización y después el de medición. La
  cuenta atrás sigue las lecturas de la posición, el mismo tiempo que cuenta
  la evaluación por posiciones: sin señal, el tiempo no avanza y la ventana
  lo indica. No toque el reloj.
4. Al completarse el tiempo, el tramo vuelve a quedar en espera y la ventana
  pasa al frente con la posición siguiente; #ui[Iniciar la medición ahora]
  tiene el foco, así que Intro la inicia.

Tras la última posición, la ventana muestra la evaluación por posiciones del
tramo (véase @positional). #ui[Cerrar] cierra el tramo en su pestaña; el
informe PDF muestra la evaluación en su primera página.

Mientras dura la medición quedan bloqueados #ui[Grabar]/#ui[Pausar], el
selector de posición de la pestaña de tiempo real, la calibración e
#ui[Importar archivo de audio…]. Se pueden seguir tomando capturas.
#ui[Detener…] pregunta antes, conserva en el tramo las posiciones ya medidas
y lo cierra en su pestaña; cerrar la ventana hace lo mismo. Si la tendencia
vuelve a empezar, porque cambia un ajuste de la medición o se pulsa
#ui[Reiniciar], la medición se detiene y las posiciones medidas se pierden.
La medición guiada no está disponible con una grabación importada, porque
sus posiciones son las de un reloj real. Una posición no puede volver a
medirse dentro de la misma medición: empiece una nueva.
== Gráficas
En la parte inferior, tres gráficas comparten el eje de tiempo: marcha,
amplitud y error de batido. Cada una muestra una línea discontinua con su
media cuando esta cabe en la escala visible. Una línea vertical con el código
de posición (DU, DD, ...) marca cada cambio de posición. Los controles
situados bajo la página establecen:
/ Marcha: el intervalo vertical de la gráfica de marcha: #ui[Auto], ±10 s/día
  o ±50 s/día.
/ B.E.: #ui[Todo] ajusta automáticamente la escala del error de batido;
  < 1 ms y < 2 ms fijan su límite superior. Los valores mayores aparecen en
  el borde, sin cambiar los datos ni las estadísticas. El ajuste también se
  aplica a Correlaciones.
/ Mostrar: el tiempo mostrado: #ui[Todo], o la última 1, 6 o 24 horas.

== Borrar un intervalo

Un intervalo de lecturas malas, por ruido, una mala captación o los minutos
que se tarda en recolocar el reloj, puede quitarse de la tendencia sin perder
el resto de la medición. Arrastre sobre las gráficas, en cualquier sentido y a
cualquier altura: el intervalo se sombrea en las tres gráficas a la vez, y la
línea bajo la página muestra sus tiempos y cuántas lecturas contiene. También
puede seleccionarse un intervalo sin lecturas, un silencio. Un clic o #ui[Esc]
cancela la selección, y arrastrar no borra nada por sí solo.

#ui[Borrar intervalo seleccionado] pregunta antes, mostrando el intervalo y el
número de lecturas, y luego lo recorta. Las lecturas posteriores se desplazan
hacia atrás tanto como dura el intervalo, de modo que las dos partes se juntan
sin hueco,
y el registro se acorta en ese tiempo. Las estadísticas, las estadísticas por
posición, la evaluación por posiciones, las correlaciones, los datos
exportados y el informe PDF se calculan de nuevo con las lecturas que quedan,
con las mismas reglas (las lecturas en estabilización y las que no tienen
amplitud siguen sin contar). Los bph, el ángulo de alzamiento, la calibración
y las lecturas de la barra de resultados no cambian. En la pestaña en tiempo
real el registro continúa tras la unión.

No se puede deshacer. El archivo de sesión solo cambia al guardarlo; al
guardarlo y volver a abrirlo, el recorte se conserva. No se puede borrar
durante la calibración ni durante una medición guiada.

== Correlaciones

La página #ui[Correlaciones] usa las mismas lecturas registradas. Sus tres
diagramas de dispersión muestran amplitud → marcha, error de batido → marcha
y error de batido → amplitud. Los puntos no se unen y una relación no
demuestra causalidad. El selector muestra todas las posiciones como series
separadas o una sola posición. Los colores y símbolos son iguales en las tres
gráficas. #ui[(sin definir)] indica una posición desconocida, no otra posición
física.

#shot("correlations.png", [La página Correlaciones con sus tres diagramas de
dispersión y el filtro de posición.])

El selector #ui[Mostrar] y los rangos de los ejes se comparten con Tendencia,
independientemente del filtro de posición. Los valores fuera de esos rangos
se muestran en el borde. Al pasar sobre un punto se muestran el tiempo
transcurrido, la posición registrada y los valores disponibles. Una lectura
sin amplitud puede aparecer en error de batido → marcha; cero es válido para
la marcha y el error de batido. Se excluyen las lecturas marcadas como en
estabilización, aunque siguen influyendo en los rangos de Tendencia. Los
archivos antiguos sin marcas de estabilización no permiten identificarlas.
Las lecturas de solo marcha no se registran en Tendencia.

Cada lectura conserva la posición seleccionada al registrarla. El historial
no guarda el inicio de la ventana de audio del detector, por lo que no se
pueden identificar ni excluir de forma fiable las ventanas que cruzan un
cambio de posición. Los archivos antiguos sin posiciones registradas se
muestran como #ui[(sin definir)]; los que no tienen historial de Tendencia
no pueden proporcionar puntos.

== Exportar datos

Elige #ui[Exportar datos…] en el menú #ui[Archivo] para guardar
los datos de tendencia de la pestaña activa. Los valores de tiempo son los
segundos transcurridos desde el inicio del registro, no la hora del reloj. El
archivo incluye los códigos de posición y los ajustes de medición. Solo se
registran las lecturas con buena señal, por lo que los períodos omitidos
aparecen como saltos; las filas se marcan como válidas o en estabilización. La
amplitud queda vacía cuando no está disponible.

El algoritmo aparece como #ui[Ligero (personalizado)] o #ui[Completo
(personalizado)] si algún parámetro de medición utilizado en ese modo difiere
del predeterminado. No cuentan los parámetros de calibración ni los de
supresión de ruido en modo ligero. Las capturas conservan esta información;
las capturas antiguas que no la contienen se exportan como #ui[Ligero] o
#ui[Completo].

En el diálogo para guardar, elige CSV portable (separador coma y punto
decimal) o, si la interfaz está en español o alemán, CSV localizado
(separador punto y coma y coma decimal). La opción elegida se guarda y se
reutiliza en las siguientes exportaciones, incluso después de reiniciar el
programa. Los nombres de las columnas y los valores descriptivos siguen el
idioma de la interfaz; los códigos de posición se mantienen sin cambios.
Ambos formatos usan UTF-8 con marca de orden de bytes para que Excel reconozca
los caracteres acentuados.

== Medir la reserva de marcha
1. Dé cuerda completa al reloj y ajuste la posición.
2. Inicie la medición y deje el reloj sin tocarlo.
3. Vuelva al cabo de unas horas. La gráfica de amplitud muestra cómo cae la
  amplitud a medida que se desarma el muelle real, y la gráfica de marcha
  muestra cómo la sigue la marcha.
4. Haga una captura y guárdela. Los datos de tendencia se guardan con ella.

#note[*Antes de cambiar ajustes:* haz una captura y guárdala si necesitas conservar el registro actual. Cambiar bph, ángulo de alzamiento, cal, entrada de audio, frecuencia de muestreo o ajustes del algoritmo reinicia la tendencia. Para registros largos, introduce los bph conocidos en lugar de depender de la detección automática.]
