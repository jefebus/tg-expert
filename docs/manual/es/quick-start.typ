#import "../lib.typ": *

= Guía rápida <quick-start>

Este capítulo le lleva desde el programa cerrado hasta una primera medición
guardada. Necesita un reloj mecánico en marcha, un micrófono y una sala silenciosa.

#shot("main-window.png", [Una buena medición: icono de estado verde, formas de onda
nítidas y líneas limpias en el diagrama de marcha.], width: 65%)

+ *Instale y abra tg-expert* (consulte @installation). Empieza a grabar
  enseguida; no hay que pulsar nada.
+ *Ponga el micrófono en contacto con la caja del reloj.* La distancia es la causa
  más frecuente de las malas lecturas.
+ *Elija el micrófono.* Haga clic en el botón de audio de la barra superior y
  seleccione su #ui[Dispositivo de entrada]. Dé un golpecito al micrófono: el
  medidor #ui[Nivel de entrada] debe saltar.
+ *Ajuste el nivel.* Con el reloj sonando sobre el micrófono, en silencio, pulse
  #ui[Ajustar] en ese mismo diálogo y espere unos quince segundos. Pone el #ui[Nivel de
  entrada del sistema] para que los picos de los tics lleguen a −12 dBFS, lo que deja
  margen para posiciones más fuertes; hágalo en la posición en la que los tics suenen
  más fuerte. Si no puede cambiar el nivel de su entrada, lo indica: entonces ajuste el
  volumen de entrada en los ajustes de sonido del sistema hasta que los picos queden
  entre −18 y −12 dBFS y #ui[RECORTE] no se encienda nunca (consulte @audio-setup).
+ *Introduzca los datos del reloj.* Ponga en #ui[BEAT] la frecuencia de batido del
  movimiento, o déjelo en #ui[auto]. Ponga en #ui[L.A.] el ángulo de alzamiento, o
  deje 52° si no lo conoce.
+ *Elija la posición* en la barra superior, por ejemplo esfera arriba, y coloque así
  el reloj.
+ *Espere alrededor de un minuto.* El icono de reloj debe mostrar la esfera sola, sin
  #ui[0], #ui[?] ni #ui[!], y los puntos del diagrama de marcha deben formar líneas
  limpias.
+ *Lea la tabla de resultados:* #ui[RATE], #ui[AMP.] y #ui[B.E.] La tabla siguiente
  explica qué significan.
+ *Conserve el resultado.* Pulse #ui[Capturar medición] (Ctrl+Espacio) y elija
  #ui[Guardar] en el menú #ui[Archivo] (Ctrl+S).

#note(color: orange)[RATE no es fiable hasta que calibre la tarjeta de sonido, lo que
lleva unos 15 minutos con un reloj de cuarzo (consulte @calibration). AMP. solo es
tan buena como el ángulo de alzamiento que introduzca.]

== Qué significan los números

#table(columns: (18%, 82%),
  table.header([Lectura], [Significado]),
  [RATE (s/d)], [Marcha: segundos que el reloj adelanta (+) o atrasa (−) por día.],
  [AMP. (°)], [Amplitud: giro del volante. Un movimiento sano y con toda la cuerda suele dar entre 270° y 310° con la esfera arriba.],
  [B.E. (ms)], [Error de batido: cuánto difieren el tic y el toc. Lo ideal es cero.],
)

== Si algo no va bien

#block(breakable: false, table(columns: (36%, 64%),
  table.header([Lo que ve], [Qué hacer]),
  [#clock-icon("no-input") *0* en el icono de reloj], [No hay entrada de audio. Elija otro dispositivo de entrada.],
  [#clock-icon("no-beat") *?* en el icono de reloj], [No se reconoce ningún batido. Acerque el micrófono y reduzca el ruido.],
  [#clock-icon("other-beat") *!* en el icono de reloj], [No hay batido a la frecuencia seleccionada. Compruebe #ui[BEAT] o elija #ui[auto].],
  [Puntos dispersos], [La señal es débil o ruidosa. Pruebe en otro punto de la caja.],
  [RATE, pero no AMP.], [La señal solo basta para la marcha. Mejore el contacto del micrófono.],
))

Encontrará más casos en @troubleshooting.

== Cómo seguir

- Conseguir una señal mejor: @microphone.
- Hacer fiable RATE: @calibration.
- Comparar posiciones paso a paso: @guided.
- Grabar durante horas: @trend.
