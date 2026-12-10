#import "../lib.typ": *

= Das Mikrofon <microphone>

Die meisten schlechten Messwerte liegen am Audioaufbau, nicht am Programm: ein schwaches oder
rauschendes Mikrofon, ein Mikrofon zu weit von der Uhr entfernt oder Raumgeräusche.

== Welches Mikrofon

Besser geeignet:

- ein Kontaktmikrofon oder Piezo-Tonabnehmer;
- ein Ohrhörer- oder Headset-Mikrofon, das gegen das Gehäuse gedrückt wird;
- ein ordentliches USB-Mikrofon, das an der Uhr anliegt.

Meist schlechter geeignet:

- das eingebaute Mikrofon eines Laptops;
- ein Tischmikrofon in einigem Abstand;
- Mikrofone mit aktivierter Rauschunterdrückung oder automatischer Verstärkung.

Ein einfaches Ohrhörer-Mikrofon am Gehäuse funktioniert oft besser als ein teures Mikrofon in
einigen Zentimetern Abstand.

== Platzierung

- Bringen Sie das Mikrofon in Kontakt mit dem Gehäuse, dem Gehäuseboden oder dem Werkhalter.
- Halten Sie Uhr und Mikrofon ruhig. Ein kleiner Halter oder eine Klemme hilft.
- Ist das Signal schwach, versuchen Sie andere Stellen am Gehäuse. Kleine Änderungen können
  viel ausmachen.
- Prüfen Sie beim Messen der Lagen (siehe @measuring) das Signal nach dem Drehen der Uhr
  erneut.

#shot("microphone-setup.jpg", [Ein Piezo-Mikrofon in einem Gehäuse zur Uhrmessung mit
USB-Schnittstelle.], width: 60%, shared: true)

== Verstärkung

Erhöhen Sie die Verstärkung, bis die Schläge in den Signalform-Anzeigen deutlich sichtbar sind
und die Spitzen der Ticks in der Pegelanzeige zwischen −18 und −12 dBFS liegen, weit über dem
Rauschen. Zu viel Verstärkung verstärkt auch die Raumgeräusche und kann die Schläge
übersteuern. #ui[Einstellen] in den Audioeinstellungen setzt den Pegel des Systems für Sie
(siehe @audio-setup); die Verstärkung eines Vorverstärkers stellen Sie weiterhin selbst ein.

Schalten Sie Audio-"Verbesserungen" des Betriebssystems ab: Rauschunterdrückung, automatische
Verstärkungsregelung und Echounterdrückung verändern das Signal und stören die Messung.

== Live-Abhören <live-listening>

Drücken Sie #ui[LIVE abhören], um das aktuelle Mikrofonsignal über den gewählten Ausgang zu
hören. Verwenden Sie Kopfhörer: Lautsprecher können ins Mikrofon rückkoppeln, und tg-expert
kann nicht erkennen, was davon angeschlossen ist. Sie hören immer den aktuellen Eingang, auch
wenn der Reiter eines Abschnitts oder einer Aufnahme gewählt ist.

Wählen Sie das Ausgabegerät und die Abhörlautstärke in den Audioeinstellungen. Die Lautstärke
ist absichtlich begrenzt und ändert weder die Verstärkung noch das gemessene Signal.
Verschwindet das Ausgabegerät, endet das Abhören: Wählen Sie ein anderes und drücken Sie
erneut #ui[LIVE abhören].

Das Abhören hilft Ihnen:

- zu hören, wie laut die Schläge im Vergleich zum Raumgeräusch sind;
- verschiedene Stellen am Gehäuse und verschiedene Anpressdrücke zu vergleichen;
- Stöße oder ein reibendes Kabel zu bemerken.

== Störgeräusche

- Arbeiten Sie in einem ruhigen Raum. Schalten Sie Lüfter, Lautsprecher und laute Geräte in
  der Nähe aus.
- Berühren Sie während der Messung weder den Tisch noch die Kabel.
- Eine weiche Unterlage unter dem Halter schützt die Uhr vor Tischerschütterungen.
- Lassen Sie den leichten Modus ausgeschaltet, außer der Computer ist zu langsam: Er lässt die
  Rauschunterdrückung aus (siehe @modes).
