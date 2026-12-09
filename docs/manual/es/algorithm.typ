#import "../lib.typ": *

= El algoritmo de medición <algorithm>

Este capítulo es para quien quiera saber cómo se obtienen las lecturas o necesite
ajustar la detección. No hace falta para las mediciones habituales.

tg-expert usa el sonido del escape para medir la marcha, el error de batido y la
amplitud. Compara varios batidos para distinguir el tic del toc. Sus sonidos deben
repetirse con suficiente claridad, así que un buen contacto del micrófono suele ayudar
más que cambiar los ajustes del algoritmo.

== Cómo se obtiene la medición

=== La señal que se mide

Antes de medir, el programa filtra las vibraciones lentas y forma una envolvente que
destaca los sonidos de cada batido. El modo completo elimina además los pasajes de
energía inusualmente alta, para reducir las interferencias. La supresión de ruido no
puede distinguir por sí sola una interferencia de un tic muy fuerte: si desaparecen
batidos auténticos, compruebe su umbral.

La detección compara la señal con copias desplazadas en el tiempo para encontrar una
repetición regular. Un sonido más fuerte no da necesariamente una medición mejor.

=== Frecuencia de batido y marcha

El período medido es un ciclo completo, de *tic a tic*: *7200/bph segundos*. El intervalo
medio entre batidos contiguos es la mitad, *3600/bph segundos*. A 14400 bph, por ejemplo,
el ciclo dura 500 ms, con una media de 250 ms entre el tic y el toc.

Si conoce la frecuencia de batido del movimiento, selecciónela, para que el programa
busque cerca de ese período. #ui[auto] estima el ritmo y lo asocia al valor más próximo
de la lista. Compare un resultado inesperado con los datos del reloj: incluso una
estimación estable puede corresponder a otro ritmo. La estimación marcada con \~ no
cambia la frecuencia de batido seleccionada.

RATE muestra cuánto adelanta o atrasa el reloj respecto a ese ritmo nominal. También
depende de la exactitud del reloj de la tarjeta de sonido; @calibration explica cómo
corregirla.

El modo completo analiza los últimos 2, 4, 8 y 16 segundos de sonido; el modo ligero, los
últimos 1, 2, 4 y 8. Los resultados se eligen por su estabilidad. Después de cambiar
ajustes, espere a que esas ventanas se llenen de nuevo.

=== Formas de onda y error de batido

Las formas de onda reúnen muchos ciclos en una sola imagen. Antes de promediar se
descartan los valores más altos de cada posición, para reducir los golpes aislados. Lo
que se muestra es un sonido representativo, no la grabación de un tic concreto.

El toc se localiza cerca de la mitad de ese ciclo. Si los intervalos de tic a toc y de
toc a tic son desiguales, hay error de batido. Ampliar esta búsqueda puede ayudar con
batidos realmente desiguales, pero no corrige un adelanto o un atraso constante.

=== Amplitud y puntos del diagrama de marcha

La amplitud se estima con el tiempo de alzamiento acústico y el ángulo de alzamiento
seleccionado, que debe ser el del movimiento. El detector comprueba que las estimaciones
del tic y del toc superen el mínimo, queden por debajo de 360° y no difieran demasiado.
Aun así, una cifra verosímil no demuestra que se hayan identificado los impulsos
correctos.

Los tiempos de alzamiento detectados también afinan B.E. y los tiempos de los puntos del
diagrama de marcha. Sin amplitud se muestra igualmente un error de batido preliminar. Si
no se pueden separar el tic y el toc pero el período es estable, RATE se sigue
actualizando ("Solo marcha"), sin error de batido, amplitud ni puntos nuevos.

Los puntos se buscan uno a uno, así que pueden faltar algunos aunque el ritmo esté
reconocido, sobre todo antes de que haya suficiente audio alrededor de un batido.

== Modo completo y modo ligero <modes>

El modo completo es el predeterminado y el habitual. El modo ligero reduce la carga de
cálculo y da lecturas antes, pero suele ser menos estable y más sensible al ruido:
procesa la mitad de las muestras y omite la supresión de ruido.

Para cambiar de modo, marque o desmarque #ui[Algoritmo ligero] en la pestaña #ui[Básico]
de #ui[Configuración del algoritmo…]. En modo ligero, los tres controles de supresión de
ruido están inactivos, pero conservan sus valores.

== Parámetros de configuración <algorithm-configuration>

#note(color: orange)[*Para usuarios con experiencia:* cambie los parámetros del algoritmo
solo si entiende qué controlan y cómo afectan a la detección. Si no, déjelos en sus
valores predeterminados. Cambiarlos por ensayo y error puede dar lecturas incorrectas que
parezcan verosímiles.]

=== Diálogo, niveles y aplicación de los cambios

Abra #ui[Configuración del algoritmo…] en el menú #ui[Ajustes]. #ui[Básico] permite elegir
el modo ligero; #ui[Avanzado] muestra los seis controles de movimiento más útiles. Para
investigar una etapa concreta, #ui[Mostrar ajustes de experto] añade otros dieciséis bajo
los mismos títulos. Cambiar los controles que se muestran no cambia ni aplica sus valores.

Puede plegar cada grupo; pase el cursor por un parámetro, o ponga el foco en su control,
para ver su ayuda y su valor predeterminado. Los valores distintos del predeterminado se
resaltan para revisarlos con facilidad. La frecuencia de batido y el ángulo de alzamiento
siguen en la barra superior, y la frecuencia de muestreo, en los ajustes de audio.
#ui[Calibración] tiene su propia pestaña, descrita en @calibration-parameters.

- #ui[Aplicar] aplica los cambios y los guarda, y deja abierto el diálogo.
- #ui[Guardar] también los aplica y los guarda, y después cierra el diálogo.
- #ui[Restablecer valores predeterminados] restablece los controles de movimiento y el
  modo. Solo restablece los de calibración si su edición está activada. No se aplica hasta
  que elige #ui[Aplicar] o #ui[Guardar].
- #ui[Cancelar] descarta los cambios sin aplicar, pero no deshace un #ui[Aplicar]
  anterior.

#note[Al aplicar cambios, el análisis se reinicia y se borra la tendencia del tramo
actual. Para conservarla, pulse antes #ui[Detener]: el tramo pasa a su propia pestaña. Si
solo quiere comparar lecturas, haga una captura.]

Si no se puede guardar la configuración, se muestra un error y los cambios no se aplican.

=== Unidades, rangos y valores guardados

Use las tablas para consultar el valor original y el rango de ajuste. Fíjese sobre todo
en *± ms*: 20 significa 20 ms a cada lado, no una búsqueda de 20 ms en total. Sin ±, los
milisegundos indican la duración de una ventana o de un segmento. *×* es un
multiplicador; cada porcentaje se refiere a la magnitud que se compara. La amplitud está
en grados, y la calibración usa también segundos y s/d. Todos los números usan el punto
decimal.

No siempre basta con que un valor esté en su rango: una vez convertidas en muestras, las
ventanas deben caber en el audio disponible. El programa comprueba que quede al menos un
segmento de referencia de ruido, que haya espacio para el suavizado y que las posiciones
de calibración estén ordenadas en la zona central del segundo plegado.

El archivo de ajustes guarda los cambios en `[algorithm]`, con las claves de las tablas.
Al devolver un parámetro a su valor predeterminado se elimina su entrada, de modo que solo
quedan las personalizaciones. Los ajustes antiguos válidos y las claves desconocidas se
conservan. Un valor antiguo no válido produce un aviso, y se mide con el predeterminado.
Guardar los ajustes de movimiento no sobrescribe los valores de calibración bloqueados y
sin editar.

=== Controles avanzados de movimiento

#table(
  columns: (2.8fr, 1.2fr, 0.65fr, 0.95fr),
  table.header([Parámetro], [Clave en el archivo], [Valor pred.], [Rango]),
  [Frecuencia de corte del audio y la envolvente (Hz)], [`filter`], [3000], [500–5000],
  [Umbral de rechazo de ruido (× referencia)], [`noise_threshold`], [2], [1–3],
  [Semiancho de búsqueda del período (± ms)], [`guess_search`], [20], [10–30],
  [Semiancho de búsqueda del batido opuesto (± ms)], [`be_search`], [20], [10–30],
  [Intensidad del suavizado de amplitud (%)], [`amp_smooth_strength`], [85], [0–100],
  [Amplitud mínima aceptada del volante (°)], [`amp_min`], [135], [90–135],
)

/ Frecuencia de corte del audio y la envolvente:
  Si el micrófono recoge vibraciones lentas, una frecuencia mayor puede
  ayudar a rechazarlas y conservar un detalle más fino en la envolvente.
  El mismo valor se usa para el paso alto del audio y el paso bajo de la
  envolvente; no es un control de volumen.
/ Umbral de rechazo de ruido:
  En modo completo se silencian los pasajes cuya energía supera este
  múltiplo de la referencia. Si desaparecen tics auténticos e intensos,
  pruebe a subirlo: *un valor mayor silencia menos*. Bajarlo refuerza el
  rechazo. No tiene una opción de desactivación independiente y no actúa
  en modo ligero.
/ Semiancho de búsqueda del período:
  Da margen para encontrar un reloj cuyo período se aparta del nominal.
  Con una frecuencia de batido seleccionada, el centro es 7200/bph segundos: a 14400 bph y ±20 ms se
  busca entre 480 y 520 ms, no entre 230 y 270. Amplíelo si el ciclo real
  queda fuera de esa ventana. También se usa con #ui[auto], al comprobar
  los candidatos.
/ Semiancho de búsqueda del batido opuesto:
  El toc se busca cerca de la mitad del ciclo medido. Darle más margen
  puede ayudar si tic y toc están realmente descompensados, pero también
  permite escoger un pico ajeno y falsear el error de batido. Una marcha
  que adelanta o atrasa de forma constante no es motivo para ampliarlo.
/ Intensidad del suavizado de amplitud:
  Controla el suavizado antes de buscar los impulsos. Con 0% se usa la
  onda sin suavizar; 100% es el suavizado completo. Valores mayores pueden
  reducir ondulaciones, pero también unir rasgos próximos, como un sonido de
  desbloqueo corto con el impulso que le sigue: el alzamiento empieza
  entonces tarde en ese batido, lo que sube su amplitud y el error de batido.
/ Amplitud mínima aceptada del volante:
  Puede bajarlo para medir un movimiento de amplitud realmente baja.
  Tanto la estimación del tic como la del toc deben superar este valor;
  reducirlo no ayuda a encontrar mejor los impulsos. Las vistas tic/toc
  se amplían a la izquierda cuando lo requiere el mínimo elegido, y los
  resaltados del período completo las acompañan. Esa ampliación solo
  cambia la presentación, no confirma una detección correcta.

=== Controles expertos de movimiento

#table(
  columns: (2.8fr, 1.2fr, 0.65fr, 0.95fr),
  table.header([Parámetro], [Clave en el archivo], [Valor pred.], [Rango]),
  [Ventana de energía del ruido (ms)], [`noise_window`], [20], [10–30],
  [Longitud del segmento de referencia del ruido (ms)], [`noise_segment`], [500], [300–700],
  [Semiancho de ajuste del período (± ms)], [`period_refine`], [20], [10–30],
  [Pico mínimo de período más corto (%)], [`harmonic`], [90], [80–100],
  [Umbral de comprobación de doble detección (%)], [`double_trigger`], [20], [10–30],
  [Suavizado de alineación tic/toc (ms)], [`tic_smoothing`], [0.5], [0.1–1],
  [Muestras altas descartadas por intervalo de fase (%)], [`trim`], [20], [10–30],
  [Semiancho de búsqueda de eventos de la traza (± ms)], [`event_search`], [20], [10–30],
  [Ventana de suavizado de amplitud (ms)], [`amp_smoothing`], [1], [0.5–2],
  [Umbral del grupo de impulsos final (% del pico)], [`amp_fall_threshold`], [75], [5–90],
  [Umbral inicial del impulso de elevación (% del pico)], [`amp_initial`], [1], [0.1–5],
  [Multiplicador del fondo del impulso de elevación (×)], [`amp_noise`], [1.4], [1.2–2],
  [Límite del umbral del impulso de elevación (% del pico)], [`amp_limit`], [20], [10–30],
  [Diferencia máxima de amplitud tic/toc (°)], [`amp_difference`], [60], [60–100],
  [Silencio tras un sonido de arranque aislado (ms)], [`amp_onset_gap`], [1], [0.2–5],
  [Sonido de arranque más corto (% del alzamiento más corto)], [`amp_onset_burst`], [40], [0–80],
)

/ Ventana de energía del ruido:
  Indica cuánto audio entra en cada medida de energía local. Una ventana
  más larga hace que un impacto breve influya durante más tiempo. Úsela
  junto al umbral de ruido para entender qué pasajes se silencian; solo
  interviene en modo completo.
/ Longitud del segmento de referencia del ruido:
  La referencia no es el volumen medio del micrófono: se toma la mayor
  energía local de cada segmento y después la mediana de esos máximos.
  Al alargar los segmentos habrá menos medidas de referencia en cada
  bloque. Como los otros controles de ruido, no actúa en modo ligero.
/ Semiancho de ajuste del período:
  Una vez encontrado el período, el programa lo afina buscando los siguientes
  picos de correlación cerca de sus posiciones previstas. Este margen
  pertenece a esa segunda búsqueda. Ampliarlo tiene sentido si el pico
  correcto queda fuera; si no, puede hacer que se elija un vecino.
/ Pico mínimo de período más corto:
  Con #ui[auto], hace más o menos exigente la elección de un período más corto.
  Su pico de correlación debe superar este porcentaje del pico original.
  Al subirlo pasan menos candidatos cortos. Se comparan picos de correlación,
  no el volumen de los sonidos captados por el micrófono.
/ Umbral de comprobación de doble detección:
  Ayuda a decidir si conviene probar un período doble. Se compara la
  correlación cerca de 1.5 veces el período candidato con la de ese período;
  si la relación queda por debajo del umbral, se comprueba el doble.
  Subirlo hace esa prueba más probable, no establece otro umbral de volumen.
  Este control y el anterior también intervienen en la estimación
  marcada con \~, pero no en la búsqueda principal alrededor de la frecuencia
  de batido seleccionada.
/ Suavizado de alineación tic/toc:
  Antes de fijar la referencia temporal se suaviza la envolvente combinada
  de tic y toc. Un suavizado mayor reduce detalles finos, pero puede desplazar
  el punto elegido para alinearlos. No conviene aumentarlo solo para que
  la imagen parezca más limpia.
/ Muestras altas descartadas por intervalo de fase:
  Al formar la onda representativa, se eliminan las muestras más altas de
  cada posición antes de promediar los ciclos. Subir el porcentaje reduce
  golpes aislados, aunque también resta peso a batidos excepcionalmente
  intensos. La cantidad descartada se redondea hacia arriba; incluso con
  pocas muestras se conserva al menos una.
/ Semiancho de búsqueda de eventos de la traza:
  Si faltan puntos, un margen mayor alrededor de cada batido previsto puede
  recuperarlos. También puede elegir otro rasgo acústico del mismo tic.
  Este ajuste afecta a los puntos individuales del diagrama, no a la
  búsqueda inicial del período.
/ Ventana de suavizado de amplitud:
  El detector busca los impulsos en una forma de onda suavizada. Ampliar
  la ventana puede quitar ondulaciones, pero, si dos rasgos están muy
  próximos, también puede unirlos y dificultar su identificación.
/ Umbral del grupo de impulsos final:
  Cada grupo continuo de impulsos cercano a un batido se delimita con este
  porcentaje de su pico. Solo se consideran los grupos que pueden cerrar un
  tiempo de alzamiento dentro del rango de amplitud aceptado (de la amplitud
  mínima a 360°), y se conservan hasta cuatro de los más fuertes de cada
  batido; los más débiles que este porcentaje del más fuerte se ignoran. Se usan los grupos del tic y del toc cuyas amplitudes coinciden
  mejor dentro del rango aceptado, y el primer máximo local de cada grupo es
  el extremo de la amplitud. Así se resuelve un impulso final más débil que
  el sonido de impulso anterior y un impulso final con doble máximo. Nunca se
  usa un grupo más débil que una cuarta parte del sonido más fuerte de su
  batido, para que el ruido anterior al batido no se tome por un impulso
  final; y se rechazan los impulsos de elevación que darían un error de
  batido mayor que el semiancho de búsqueda del batido opuesto, de modo que la
  búsqueda sigue con un umbral más alto. Un valor
  menor puede unir sonidos vecinos; uno mayor puede excluir un pico temprano.
  Si no se puede separar ningún grupo en la ventana de búsqueda, la amplitud
  no está disponible.
/ Umbral inicial del impulso de elevación:
  Es el punto de partida de la búsqueda, expresado como porcentaje del
  pico más fuerte de la onda suavizada. No siempre será el umbral usado:
  si el calculado a partir del fondo es mayor, la búsqueda empieza con este último.
/ Multiplicador del fondo del impulso de elevación:
  El fondo estimado se multiplica por este valor para obtener un umbral
  de detección. Subirlo hace más difícil aceptar rasgos débiles como
  impulsos de elevación; no aumenta la señal captada.
/ Límite del umbral del impulso de elevación:
  La búsqueda prueba umbrales crecientes hasta llegar a este porcentaje
  del pico. Un límite mayor permite más pruebas a umbrales altos, no una
  amplitud máxima mayor. Si el umbral de partida ya alcanza el límite,
  no se hacen pruebas con un umbral más bajo.
/ Diferencia máxima de amplitud tic/toc:
  Para aceptar el par, la diferencia entre las dos amplitudes debe ser
  menor que este límite. Subirlo permite que discrepen más; no las hace
  más precisas. Aunque superen esta comprobación, aún pueden proceder
  de impulsos mal identificados.
/ Silencio tras un sonido de arranque aislado y sonido de arranque más corto:
  El desbloqueo y el impulso son un sonido continuo. Un sonido corto antes
  del batido que vuelve al nivel de fondo, como un chasquido de ruido, no es
  el inicio del alzamiento. Cuando el sonido encontrado como arranque dura
  menos que el porcentaje indicado del alzamiento más corto posible (el de
  una amplitud de 360°) y le sigue el silencio indicado, se salta y el
  arranque se busca después. Solo cuenta la duración del sonido de
  arranque, no la fuerza de los sonidos posteriores: el silencio antes de la
  caída fuerte de un reloj de bolsillo o de sobremesa no influye. Si al
  saltarlo no queda ninguna amplitud aceptable, se usa el arranque tal como
  se encontró. Con 0% se desactiva; un porcentaje mayor puede saltar un
  desbloqueo débil pero real que va seguido de un silencio.

=== Controles de calibración <calibration-parameters>

Normalmente no hace falta cambiar estos valores. Si necesita hacerlo, detenga primero la
calibración. En la pestaña #ui[Calibración],
#ui[Editar ajustes de calibración (Experto)] habilita los seis controles. Al desmarcarlo
se bloquean, sin descartar ni aplicar los cambios. Mantenga activada la edición si quiere
que #ui[Restablecer valores predeterminados] incluya estos controles.

Estos ajustes pertenecen a la referencia de cuarzo, no al movimiento que medirá después.
La referencia sigue dando un tic por segundo; el programa reúne esos sonidos en una forma
de onda de un segundo y sigue su desplazamiento en el tiempo para calcular el valor cal.
Compruebe la colocación y el ruido (consulte @calibration) antes de ajustar nada aquí.

#table(
  columns: (2.8fr, 1.2fr, 0.65fr, 0.95fr),
  table.header([Parámetro], [Clave en el archivo], [Valor pred.], [Rango]),
  [Número de observaciones], [`cal_count`], [900], [300–3600],
  [Umbral de flanco de calibración (%)], [`cal_edge`], [5], [3–10],
  [Intervalo mínimo entre observaciones (s)], [`cal_interval`], [0.9], [0.5–2],
  [Precisión de aceptación del ajuste (s/d)], [`cal_precision`], [0.1], [0.1–0.5],
  [Posición inferior en el segundo plegado (%)], [`cal_lock_low`], [40], [35–45],
  [Posición superior en el segundo plegado (%)], [`cal_lock_high`], [60], [55–65],
)

/ Número de observaciones:
  Indica cuántas observaciones válidas se reúnen antes de calcular el
  ajuste. No es una duración en segundos: aumentar la cantidad obliga
  normalmente a mantener la referencia estable durante más tiempo.
/ Umbral de flanco de calibración:
  Sirve para localizar el comienzo del impulso de referencia. El umbral
  se sitúa por encima del máximo del fondo circundante, añadiendo este
  porcentaje de la distancia hasta el pico del impulso plegado. No expresa
  un volumen absoluto del micrófono ni una posición dentro del segundo.
/ Intervalo mínimo entre observaciones:
  Evita aceptar observaciones demasiado próximas. Debe transcurrir más
  de este tiempo desde la anterior para admitir otra. No garantiza ese
  ritmo de actualización: los impulsos que no se detectan o un intervalo
  mayor alargan la recogida.
/ Precisión de aceptación del ajuste:
  Es el margen de incertidumbre que se admite para dar por buena la
  calibración. La incertidumbre calculada debe quedar por debajo de él,
  en s/d. Aumentarlo permite aceptar un ajuste menos preciso, pero no
  mejora la referencia ni fija el valor cal.
/ Posición inferior en el segundo plegado:
  Marca el comienzo de la zona donde se admite el pico de referencia;
  el flanco ascendente elegido debe quedar después de esa posición.
  El 40% habitual corresponde a 400 ms dentro de la onda de un segundo,
  no al tiempo entre observaciones.
/ Posición superior en el segundo plegado:
  Cierra la zona permitida para el pico de referencia. Con el 60%
  predeterminado, el límite son 600 ms dentro de la onda de un segundo.
  Junto al límite inferior delimita dónde se espera el pico; no añade
  otro umbral para detectar el flanco.

== La vista de diagnóstico <diagnostic-view>

Mientras #ui[Configuración del algoritmo…] está abierto, la pestaña de tiempo real muestra
cómo se procesa el sonido, etapa por etapa. Espere a la siguiente medición para verlo. Al
cerrar el diálogo se restaura la vista anterior. La vista de diagnóstico consume más CPU y
memoria, no se guarda y no cambia los resultados.

#shot("algorithm-diagnostic.png", [La vista de diagnóstico de un reloj con buena señal.], width: 85%)

- #ui[Opciones de visualización] selecciona las etapas que se muestran, cada una con su
  color.
- *El gráfico de tiempo* muestra como máximo el último segundo de sonido. Todas las etapas
  comparten una escala. Los tiempos son relativos al tic o, si no se conoce, al final del
  sonido. #ui[Ventana temporal] y el control deslizante de al lado eligen la parte
  mostrada; las zonas sin sonido captado quedan en blanco. En modo ligero no hay etapa de
  supresión de ruido.
- *Los gráficos del tic y del toc* muestran la forma de onda plegada y la salida del
  detector de amplitud, cada una con su propia escala vertical. El umbral mostrado es el
  último probado, aunque la amplitud se haya rechazado.
- #ui[Intervalo de alzamiento] muestra, con las amplitudes aceptadas, una flecha doble
  sobre el tiempo de alzamiento medido, con la amplitud de ese batido. Va del pico
  detectado cerca del desbloqueo al primer máximo local del grupo de impulsos final. Son
  referencias acústicas: no demuestran qué suceso mecánico produjo el sonido.
- *Autocorrelación* tiene su propio eje, el desplazamiento en el tiempo.

== Pruebe un cambio cada vez

1. Parta de los valores predeterminados, la frecuencia de batido y el ángulo de alzamiento
  correctos, y un audio limpio. Mejore el contacto del micrófono antes de relajar la
  detección. Haga una captura para comparar.
2. Identifique la etapa que falla y cambie un solo control relacionado. Aplíquelo, espere a
  que las lecturas se estabilicen y compare: no se fíe de la primera cifra verosímil.
3. Conserve el cambio solo si ayuda; si no, restablezca y aplique de nuevo. Para
  restablecer la calibración debe estar marcada su casilla de edición.

Para medir solo la marcha, deje los controles de impulsos en sus valores predeterminados.
Con un movimiento de amplitud realmente baja, pruebe primero el mínimo de #ui[Avanzado], en
lugar de varios umbrales de impulsos. Que un resultado se acepte no demuestra que sea
exacto.
