#import "../lib.typ": *

= Solución de problemas <troubleshooting>

== No hay entrada

*Al iniciar aparece el mensaje "No se pudo abrir ninguna entrada de audio."*

- Abra los ajustes de audio y elija otro sistema de audio u otro dispositivo de entrada.
- Compruebe que el sistema operativo detecta el micrófono y que no está silenciado ni
  desactivado.
- Compruebe que ningún otro programa usa la entrada en exclusiva.

*El medidor de los ajustes de audio no se mueve.*

- Está seleccionado otro dispositivo, o su ganancia está a cero. Dé un golpecito al
  micrófono y vea si el medidor reacciona.

*Windows: acceso al micrófono.* Windows 10 y 11 pueden impedir que los programas de
escritorio usen el micrófono. Abra *Configuración > Privacidad y seguridad > Micrófono*
y active tanto *Acceso al micrófono* como *Permitir que las aplicaciones de escritorio
accedan al micrófono*. Después reinicie tg-expert.

*Windows: entradas WDM-KS.* El sistema de audio WDM-KS muestra muchas entradas, y algunas
no se pueden abrir, o se abren pero solo dan silencio. Si una entrada falla con WDM-KS,
elija el mismo dispositivo con WASAPI o MME. MME es la opción más compatible.

*Windows: "mejoras".* Algunos controladores aplican al micrófono supresión de ruido o
ganancia automática. Desactívelas en las propiedades del dispositivo, en los ajustes de
sonido de Windows.

*Linux: dispositivo ocupado.* Si JACK o PipeWire-JACK está en ejecución, los dispositivos
ALSA pueden estar ocupados. Elija JACK como sistema de audio, o detenga JACK.

*macOS: no hay entrada.* Permita el acceso al micrófono en *Ajustes del Sistema >
Privacidad y seguridad > Micrófono* a tg-expert o al terminal desde el que se inició.

== Frecuencia de batido incorrecta

*El icono de reloj muestra "!", BEAT muestra un valor marcado con \~, o la marcha es
absurda (cientos de s/día).*

- Con #ui[auto], el programa puede fijarse en una frecuencia de batido equivocada cuando
  la señal es débil. Póngala a mano si la conoce.
- Si la puso a mano, compárela con los datos del movimiento. Los valores más habituales
  son 21600 y 28800 bph. Un movimiento de 18000 bph medido a 21600 queda fuera del rango
  en el que busca el programa, así que normalmente aparece *!* y no hay marcha.
- Un valor marcado con \~ es la frecuencia de batido que el programa encuentra por sí
  solo. Compárela con los datos del movimiento.

== Lecturas inestables

*La marcha salta, o los puntos del diagrama de marcha están dispersos.*

- Mejore primero la señal: ponga el micrófono en contacto con la caja, reduzca el ruido
  de la sala y ajuste la ganancia. Consulte @microphone.
- Compruebe los paneles de formas de onda. Unos chasquidos nítidos y separados indican
  una buena señal.
- Desactive el modo ligero si está activado (consulte @modes).
- No toque el reloj ni la mesa durante la medición.
- Parte de la inestabilidad es del propio reloj. Un movimiento gastado o sucio varía de
  un batido a otro. La σ de la página #ui[Tendencia] indica cuánto.

*La amplitud falta o no es verosímil.*

- Compruebe el ángulo de alzamiento.
- Mejore el contacto del micrófono. Para la amplitud deben oírse con claridad el primer
  sonido de cada batido, débil (el desbloqueo), y el último, fuerte (el bloqueo). Una
  señal débil o ruidosa puede dar una marcha estable y ninguna amplitud fiable.

*La marcha es estable, pero no coincide con lo que el reloj adelanta o atrasa en
realidad.*

- Calibre la tarjeta de sonido (consulte @calibration), y vuelva a hacerlo después de
  cambiar la entrada de audio o la frecuencia de muestreo.
