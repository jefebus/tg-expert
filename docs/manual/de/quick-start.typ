#import "../lib.typ": *

= Schnellstart <quick-start>

Dieses Kapitel führt Sie vom geschlossenen Programm zur ersten gespeicherten Messung. Sie
brauchen eine laufende mechanische Uhr, ein Mikrofon und einen ruhigen Raum.

#shot("main-window.png", [Eine gute Messung: grünes Statussymbol, scharfe Signalformen und
saubere Linien im Gangdiagramm.], width: 65%)

+ *Installieren und öffnen Sie tg-expert* (siehe @installation). Es beginnt sofort mit der
  Aufzeichnung; Sie müssen nichts drücken.
+ *Bringen Sie das Mikrofon in Kontakt mit dem Uhrengehäuse.* Abstand ist die häufigste
  Ursache schlechter Messwerte.
+ *Wählen Sie das Mikrofon.* Klicken Sie auf die Audio-Schaltfläche in der oberen Leiste
  und wählen Sie Ihr #ui[Eingabegerät]. Klopfen Sie auf das Mikrofon: Die Anzeige
  #ui[Eingangspegel] muss ausschlagen.
+ *Stellen Sie den Pegel ein.* Drücken Sie mit der Uhr in Ruhe auf dem Mikrofon
  #ui[Einstellen] im selben Dialog und warten Sie etwa fünfzehn Sekunden. Es setzt den
  #ui[Eingangspegel des Systems] so, dass die Spitzen der Ticks −12 dBFS erreichen, was
  Spielraum für lautere Lagen lässt; tun Sie es in der Lage, in der die Ticks am lautesten
  klingen. Kann es den Pegel Ihres Eingangs nicht ändern, sagt es das: Stellen Sie dann die
  Eingangslautstärke in den Soundeinstellungen des Systems ein, bis die Spitzen zwischen
  −18 und −12 dBFS bleiben und #ui[CLIP] nie aufleuchtet (siehe @audio-setup).
+ *Geben Sie die Daten der Uhr ein.* Stellen Sie #ui[BEAT] auf die Schlagzahl des Werks
  oder lassen Sie #ui[auto] gewählt. Stellen Sie #ui[L.A.] auf den Hebungswinkel oder
  lassen Sie 52° stehen, wenn Sie ihn nicht kennen.
+ *Wählen Sie die Lage* in der oberen Leiste, zum Beispiel Zifferblatt oben, und legen Sie
  die Uhr so hin.
+ *Warten Sie etwa eine Minute.* Das Uhrsymbol sollte ein einfaches Zifferblatt zeigen,
  ohne #ui[0], #ui[?] oder #ui[!], und die Punkte im Gangdiagramm sollten saubere Linien
  bilden.
+ *Lesen Sie die Ergebnistabelle ab:* #ui[RATE], #ui[AMP.] und #ui[B.E.] Die Tabelle unten
  erklärt die Werte.
+ *Behalten Sie das Ergebnis.* Drücken Sie #ui[Messung festhalten] (Strg+Leertaste) und
  wählen Sie dann #ui[Speichern] im Menü #ui[Datei] (Strg+S).

#note(color: orange)[RATE ist erst zuverlässig, wenn Sie die Soundkarte kalibriert haben.
Das dauert mit einer Quarzuhr etwa 15 Minuten (siehe @calibration). AMP. ist nur so gut wie
der eingegebene Hebungswinkel.]

== Was die Zahlen bedeuten

#table(columns: (18%, 82%),
  table.header([Messwert], [Bedeutung]),
  [RATE (s/d)], [Gangabweichung: Sekunden, die die Uhr pro Tag vorgeht (+) oder nachgeht (−).],
  [AMP. (°)], [Amplitude: Ausschlag der Unruh. Ein gesundes, voll aufgezogenes Werk zeigt mit Zifferblatt oben typischerweise 270° bis 310°.],
  [B.E. (ms)], [Abfallfehler: wie ungleich Tick und Tack sind. Null ist ideal.],
)

== Wenn etwas nicht stimmt

#block(breakable: false, table(columns: (36%, 64%),
  table.header([Was Sie sehen], [Was zu tun ist]),
  [#clock-icon("no-input") *0* auf dem Uhrsymbol], [Es gibt keinen Audioeingang. Wählen Sie ein anderes Eingabegerät.],
  [#clock-icon("no-beat") *?* auf dem Uhrsymbol], [Es wird kein Schlag erkannt. Bringen Sie das Mikrofon näher an die Uhr und verringern Sie die Störgeräusche.],
  [#clock-icon("other-beat") *!* auf dem Uhrsymbol], [Kein Schlag bei der gewählten Schlagzahl. Prüfen Sie #ui[BEAT] oder wählen Sie #ui[auto].],
  [Verstreute Punkte], [Das Signal ist schwach oder verrauscht. Versuchen Sie eine andere Stelle am Gehäuse.],
  [RATE, aber keine AMP.], [Das Signal reicht nur für die Gangabweichung. Verbessern Sie den Mikrofonkontakt.],
))

Weitere Fälle finden Sie unter @troubleshooting.

== Wie es weitergeht

- Ein besseres Signal bekommen: @microphone.
- RATE zuverlässig machen: @calibration.
- Lagen Schritt für Schritt vergleichen: @guided.
- Stundenlang aufzeichnen: @trend.
