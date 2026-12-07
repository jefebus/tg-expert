#import "../lib.typ": *

= Einführung

tg-expert hört eine mechanische Uhr über den Audioeingang des Computers ab und misst,
wie das Werk läuft. Es erfüllt die Aufgabe einer Zeitwaage und verwendet dazu ein
Mikrofon statt eines eigenen Sensors.

Um sofort eine Uhr zu messen, gehen Sie zu @quick-start.

== Was eine Zeitwaage misst

Ein mechanisches Werk erzeugt pro Schwingung der Unruh zwei Geräusche, den *Tick* und
den *Tack*. Jedes davon ist ein *Schlag*: eine Gruppe kurzer Klicks der Hemmung. Aus den
Zeitpunkten der Schläge bestimmt das Programm:

/ Gangabweichung: wie viel die Uhr vor- oder nachgeht, in Sekunden pro Tag (s/t). Eine
  Gangabweichung von +5 s/t bedeutet, dass die Uhr jeden Tag 5 Sekunden vorgeht.
/ Amplitude: wie weit die Unruh aus ihrer Ruhelage ausschwingt, in Grad. Ein gesundes,
  voll aufgezogenes Werk zeigt mit Zifferblatt oben typischerweise 270° bis 310°. Eine
  niedrige Amplitude weist oft auf eine schwache Zugfeder, verschmutztes Öl oder
  Verschleiß hin.
/ Abfallfehler: wie ungleich die Intervalle von Tick zu Tack und von Tack zu Tick sind, in
  Millisekunden. Null bedeutet, dass die Unruh zentriert ist (die Uhr ist "im Abfall").

Für die Berechnung werden zwei Eigenschaften des Werks gebraucht:

/ Schlagzahl: die Zahl der Schläge pro Stunde (bph), für die das Werk ausgelegt ist, etwa
  18000, 21600, 28800 oder 36000. Die Gangabweichung wird gegen diesen Wert berechnet, er
  muss also stimmen.
/ Hebungswinkel: der Winkel in Grad, über den die Unruh mit der Hemmung in Kontakt steht.
  Der Hersteller gibt ihn an. Ein falscher Hebungswinkel ergibt eine falsche Amplitude,
  beeinflusst aber weder die Gangabweichung noch den Abfallfehler.

== Was tg-expert kann

- Gangabweichung, Amplitude und Abfallfehler in Echtzeit und in jeder Lage messen.
- Die Schlagzahl eines unbekannten Werks schätzen.
- Die Schläge in einem Gangdiagramm zeigen, sodass Unregelmäßigkeiten sichtbar werden.
- Bis zu 100 Stunden lang aufzeichnen, mit Statistiken pro Lage.
- Sie durch eine Folge von Lagen führen und die Ergebnisse mit den Kriterien der COSC
  vergleichen.
- WAV- und FLAC-Audiodateien analysieren.
- Alles, was an einer Uhr gemessen wurde, in einer Datei speichern und als PDF-Bericht
  oder CSV-Daten exportieren.

== Unterschiede zu einer Hardware-Zeitwaage

- *Das Mikrofon ist entscheidend.* Eine Hardware-Zeitwaage hat einen Piezosensor, der an
  der Uhr festgeklemmt wird. Ein Mikrofon nimmt auch Raumgeräusche auf, der Aufbau
  erfordert daher mehr Sorgfalt (siehe @microphone).
- *Sie müssen kalibrieren.* Eine Hardware-Zeitwaage hat einen eigenen Referenzoszillator.
  tg-expert verlässt sich auf den Takt der Soundkarte, der um mehrere Sekunden pro Tag
  abweichen kann (siehe @calibration).
- *Es gibt keinen Lagenhalter.* Sie bringen die Uhr selbst in jede Lage und teilen dem
  Programm mit, welche es ist.
- *Die Genauigkeit hängt vom Aufbau ab.* Mit einem guten Mikrofon am Gehäuse, einem
  ruhigen Raum und einer kalibrierten Soundkarte sind die Messwerte auf einen Bruchteil
  einer Sekunde pro Tag wiederholbar. Bei einem schlechten Aufbau können die Zahlen
  irreführen.
