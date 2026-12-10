#import "../lib.typ": *

#set heading(numbering: "A.1")
#counter(heading).update(0)

= Límites

#table(
  columns: 2,
  table.header([Elemento], [Rango]),
  [Frecuencia de batido], [de 8100 a 72000 bph],
  [Ángulo de alzamiento], [de 10° a 90°, 52° de forma predeterminada],
  [Valor cal], [de −100.0 a +100.0 s/d],
  [Frecuencias de muestreo], [22.05, 32, 44.1 y 48 kHz, si el dispositivo las admite],
  [Registro de la tendencia], [una lectura cada 2 s, hasta 100 horas],
  [Calibración], [unos 15 minutos de forma predeterminada (900 tics de una referencia de cuarzo de 1 Hz)],
)

= Glosario

/ Amplitud: el giro del volante desde su posición de reposo, en grados.
/ Ángulo de alzamiento: el ángulo en el que el volante está en contacto con el escape, en
  grados.
/ Archivo de ajustes: `tg-expert.ini`, donde el programa guarda sus ajustes.
/ Archivo de audio: un archivo WAV o FLAC con el sonido de un reloj.
/ auto: el ajuste de BEAT con el que el programa encuentra la frecuencia de batido.
/ Batido: un tic o un toc. El volante hace dos batidos por oscilación.
/ bph: batidos por hora, la unidad de la frecuencia de batido.
/ Calibración: el procedimiento que mide el valor cal con un reloj de cuarzo.
/ Captura: un momento de un tramo, conservado en su propia pestaña.
/ dBFS: decibelios respecto al fondo de escala. 0 dBFS es la señal más fuerte que puede
  grabar la entrada.
/ Diagrama de marcha: la representación de los tiempos de los batidos, equivalente a las
  tiras de papel de los cronocomparadores antiguos.
/ Error de batido: cuánto difieren los intervalos de tic a toc y de toc a tic, en ms.
  Siempre es positivo.
/ Error posicional: la mayor diferencia de marcha media entre posiciones.
/ Frecuencia de batido: el número de batidos por hora para el que está diseñado el
  movimiento.
/ Marcha: lo que el reloj adelanta o atrasa, en s/d.
/ Modo completo: la forma predeterminada de analizar el sonido, con supresión de ruido.
/ Modo ligero: una forma más rápida de analizar el sonido, menos estable y más sensible al
  ruido.
/ Período: el tiempo de un tic al tic siguiente. Contiene dos batidos.
/ Pestaña de tiempo real: la primera pestaña, con la medición en curso.
/ Posición: cómo está colocado el reloj: esfera arriba (DU), esfera abajo (DD), corona
  arriba (CU), corona abajo (CD), corona izquierda (CL) o corona derecha (CR).
/ s/d: segundos por día, la unidad de la marcha.
/ Sesión: todo lo medido en un reloj, guardado como un solo archivo `.tgj`.
/ Tendencia: la evolución de las lecturas de un tramo.
/ .tgj: el formato de archivo de Tg, tg-timer y tg-expert.
/ Tic, toc: los dos batidos alternos de un reloj.
/ Tiempo de alzamiento: el tiempo que tarda el volante en recorrer el ángulo de
  alzamiento. Con él se calcula la amplitud.
/ Tiempo de estabilización: los segundos que se excluyen de las estadísticas tras un
  inicio o un cambio de posición.
/ Tramo: un período de grabación, de #ui[Grabar] a #ui[Detener]. #ui[Pausar] lo
  interrumpe sin terminarlo.
/ Valor cal: el error del reloj de la tarjeta de sonido, en s/d, con el que se corrige
  la marcha.

= Créditos y licencia

tg-expert se basa en *Tg*, escrito por Marcello Mamino y los colaboradores de
#link("https://github.com/vacaboja/tg")[vacaboja/tg], y en *tg-timer*, la continuación de
Tg de Alejandro Grigera. jefebus mantiene tg-expert en
#link("https://github.com/jefebus/tg-expert")[github.com/jefebus/tg-expert].

tg-expert es software libre, distribuido con la Licencia Pública General de GNU, versión 2.
Se entrega sin ninguna garantía. La licencia completa está en el archivo `LICENSE` que
se distribuye con el programa.

Este manual se distribuye con la misma licencia.

tg-expert utiliza bibliotecas y componentes de terceros, como GTK, GLib, Cairo,
FFTW, PortAudio y GStreamer, que pertenecen a sus respectivos autores y se
distribuyen con sus propias licencias. Esas licencias se respetan y no cambian la
licencia de tg-expert. En las ediciones para Windows y macOS, los textos de las
licencias y los avisos están en la carpeta `third-party` de la instalación
(`share\doc\tg-expert\third-party` en Windows, `Resources/third-party` dentro de la
aplicación en macOS), con la lista en `THIRD-PARTY-NOTICES.txt`. En Linux, las
bibliotecas vienen de los paquetes de su distribución, con sus licencias en
`/usr/share/doc`.
