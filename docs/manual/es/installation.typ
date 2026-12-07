#import "../lib.typ": *

= Instalación <installation>

== Windows

Descargue el instalador `.msi` para Windows de la última versión en la
#link("https://github.com/jefebus/tg-expert/releases")[página de versiones]
y ejecútelo. El instalador coloca tg-expert en su propia carpeta dentro de
`Program Files`, añade al menú Inicio el programa y este manual, y asocia los
archivos `.tgj` con el programa.

Para desinstalarlo, use *Configuración > Aplicaciones* en Windows.

Windows puede preguntar si permite que el programa use el micrófono. Si se denegó el
acceso, consulte @troubleshooting.

== Linux

En la última versión de la
#link("https://github.com/jefebus/tg-expert/releases")[página de versiones]
hay un paquete `.deb` para sistemas Debian y Ubuntu de x86-64 (amd64). Descárguelo e
instálelo con su gestor de paquetes.

También puede compilar el código fuente como se describe en `BUILDING.md`, dentro del
archivo de código fuente, y ejecutar después `make install`. Así se instalan el
programa, la página de manual, la entrada de escritorio y el tipo de archivo `.tgj`,
y también este manual si Typst estaba disponible al compilar.

== macOS

No hay paquete para macOS. Compilar el código fuente con Homebrew debería funcionar
siguiendo `BUILDING.md`, pero no se ha comprobado en esta versión. La primera vez,
macOS pide permiso para que use el micrófono el programa o el terminal desde el que
se inició. Concédalo en *Ajustes del Sistema > Privacidad y seguridad > Micrófono*.

== Este manual

#ui[Manual de usuario], en el menú #ui[Ayuda] (F1), abre este manual. Si no está
instalado, el programa abre la página de versiones, donde puede descargar el PDF.

== Archivo de ajustes <settings-file>

tg-expert guarda sus ajustes en un *archivo de ajustes*, `tg-expert.ini`, en la
carpeta de configuración del usuario (`%LOCALAPPDATA%` en Windows, `~/.config` en
Linux). Contiene el tamaño de la ventana, los ajustes de audio, el valor cal, los
relojes guardados, los ajustes del diagrama de marcha y los parámetros del algoritmo
que haya cambiado.

#note[Si borra el archivo de ajustes, el programa vuelve a sus valores
predeterminados. Se pierden los relojes guardados y el valor cal.]

== Idioma

El programa muestra sus textos en el idioma del sistema operativo: inglés, español o
alemán. Con cualquier otro idioma usa el inglés. El manual se abre en el mismo
idioma.

Algunas cosas son iguales en todos los idiomas, para poder comparar las lecturas con
las de cualquier cronocomparador:

- los números usan siempre el punto como separador decimal, como en +2.5 s/día;
- los encabezados de la tabla de resultados RATE, AMP., B.E., L.A. y BEAT, y sus
  unidades;
- los códigos de posición DU, DD, CU, CD, CL y CR;
- el estado de la calibración: cal (wait), cal (acq.), cal (done), cal (fail).

En Linux se puede elegir el idioma al iniciar el programa, por ejemplo con
`LANGUAGE=es tg-expert`.
