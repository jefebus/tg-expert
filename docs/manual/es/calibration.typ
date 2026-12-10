#import "../lib.typ": *

= Calibración <calibration>

== Por qué

tg-expert mide los tiempos de los batidos con el reloj de la tarjeta de sonido. Como
cualquier reloj de cuarzo barato, tiene un error, que puede ser de varias decenas de
partes por millón (ppm) y cambia ligeramente con la temperatura.

Ese error pasa directamente a RATE: 10 ppm son 0.864 s/d, y 50 ppm son 4.32 s/d.
La calibración lo mide con un reloj de cuarzo. El resultado es el *valor cal*, en
s/d, con el que el programa corrige todas las mediciones posteriores. En la
práctica, la amplitud y el error de batido no necesitan calibración.

== Cómo

Necesita un reloj de cuarzo, de pulsera o de pared, que haga un tic por segundo, como
uno analógico con segundero. Su exactitud será la de la calibración, normalmente mejor
que 0.5 s/d.

1. Coloque el reloj de cuarzo muy cerca del micrófono, a ser posible tocándolo.
2. Trabaje en una sala silenciosa. Apague los ventiladores y altavoces cercanos y no
  toque la mesa.
3. Elija #ui[Iniciar calibración] en el menú #ui[Herramientas]. La parte derecha de la
  ventana muestra las instrucciones.
4. Observe el estado en la tabla de resultados:
  - *cal (wait)*: todavía no se ha encontrado un tic estable por segundo. Compruebe el
    montaje.
  - *cal (acq.) NN %*: se están reuniendo tics. No toque nada.
  - *Estimación provisional*: aparece aparte cuando hay suficientes observaciones
    válidas. Está marcada con `≈`, puede cambiar y todavía no se aplica. Las
    líneas discontinuas del diagrama de marcha siguen su pendiente.
  - *cal (done) ±X.X s/d*: ha terminado. El valor se copia en el campo #ui[cal] y se
    guarda.
  - *cal (fail)*: la señal era demasiado irregular. Mejore el montaje y empiece de
    nuevo.
5. Cuando aparezca *done*, haga clic en el botón #ui[Detener calibración], bajo la
  estimación provisional, o elíjalo en el menú #ui[Herramientas], para volver a la
  medición normal.

Si la detiene antes de que termine y hay una estimación utilizable, tg-expert pregunta
si desea aplicarla. Si acepta, pasa a ser el valor cal. Si no acepta, o no hay una
estimación utilizable, se mantiene el valor cal anterior.

Con los ajustes predeterminados del algoritmo, la calibración dura unos 15 minutos
(900 tics). Otros ajustes pueden cambiar la duración. Repítala una vez para confirmar
el resultado. Los dos resultados deben coincidir con una diferencia de pocas décimas
de segundo por día.

#shot("calibration.png", [La calibración en curso, al 40 %. El diagrama
de marcha muestra los tics de referencia, y la parte derecha, las instrucciones.])

El signo del valor cal es el de la tarjeta de sonido, así que los tics de referencia
se inclinan al revés. Una tarjeta que va lenta tiene un valor cal negativo, y en el
diagrama de marcha los tics del cuarzo se inclinan como un reloj que adelanta; una
que va rápida tiene un valor positivo, y los tics se inclinan como un reloj que
atrasa. El programa lo indica bajo la estimación.

== Cuánto dura su validez

El valor cal pertenece a la tarjeta de sonido y a su reloj, no al reloj medido. Se
guarda y se usa en cada inicio. Calibre de nuevo:

- cuando cambie la entrada de audio o la frecuencia de muestreo;
- cuando use otro ordenador u otra tarjeta de sonido;
- si la temperatura de la sala es muy distinta, porque el cuarzo varía un poco con
  ella;
- de vez en cuando, para comprobarlo. Una vez al año es una costumbre razonable.

Si conoce el valor cal de una calibración anterior, puede escribirlo en el campo
#ui[cal].

Los detalles del procedimiento se pueden ajustar, pero rara vez hace falta (consulte
@calibration-parameters).
