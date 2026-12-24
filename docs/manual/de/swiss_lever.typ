#import "../lib.typ": *
#import "../diagrams.typ": pulses-diagram, sound-diagram

= Das Schlaggeräusch der Schweizer Ankerhemmung <swiss-lever>

Dieses Kapitel erklärt, was die Signalformen darstellen, wie sie mit der Schweizer Ankerhemmung zusammenhängen und wie Sie erkennen, ob eine Messung zuverlässig ist. Es ist Hintergrundwissen: Für alltägliche Messungen brauchen Sie es nicht.

Der Grundgedanke ist, dass ein Tick oder Tack kein einzelner Stoß ist. Jeder Schlag enthält mehrere mechanische Vorgänge, die sehr dicht aufeinanderfolgen. Im Geräusch lassen sich meist drei akustische Hauptimpulse erkennen. tg-expert verarbeitet das ganze Geräusch des Schlags und gewinnt daraus wiederholbare Zeitmarken.

== Wie die Hemmung Tick und Tack erzeugt

Die Schweizer Ankerhemmung verbindet das Räderwerk, das die Energie der Zugfeder liefert, mit dem Regulierorgan aus Unruh und Spiralfeder. Bei jedem Schlag bewegt der Hebelstein der Unruh den Anker, das Ankerrad wird ausgelöst, ein Impuls wird übertragen, und das Ankerrad wird wieder gesperrt. Beim folgenden Schlag läuft derselbe Vorgang an der gegenüberliegenden Palette ab.

=== Die fünf mechanischen Phasen

#table(
  columns: (25mm, 50mm, 50mm, 50mm),
  inset: 5pt,
  stroke: rgb("B7C1CA"),
  align: (left, left, left, left),
  table.header(
    [Phase], [Was geschieht], [Wahrscheinliches Geräusch], [Diagramm]
  ),

  [*1. Auslösung*],
  [Der Hebelstein berührt die Ankergabel. Der Anker beginnt sich zu drehen, und der Ankerradzahn verlässt die Sperrfläche der Palette.],
  [Erstes Geräusch, zeitlich meist gut definiert, aber schwächer als das letzte.],
  [#align(center, image("../images/fase_1.png", width: 50%))],

  [*2. Impuls*],
  [Der Zahn läuft über die Hebefläche. Energie geht vom Ankerrad auf die Palette, den Anker, den Hebelstein und schließlich auf die Unruh über.],
  [Ein verteilter, unregelmäßiger Impuls, der mit dem Auslösegeräusch verschmelzen kann.],
  [#align(center, image("../images/fase_2.png", width: 50%))],

  [*3. Fall*],
  [Am Ende des Impulses dreht sich das Ankerrad um einen kleinen Winkel frei, bis der nächste Zahn die gegenüberliegende Palette erreicht.],
  [Die freie Bewegung selbst erzeugt wenig Geräusch. Das Geräusch, das man dem Fall meist zuordnet, entsteht hauptsächlich am Ende dieser Phase.],
  [#align(center, image("../images/fase_3.png", width: 50%))],

  [*4. Sperrung*],
  [Der nächste Zahn trifft auf die Sperrfläche der gegenüberliegenden Palette und hält das Ankerrad an.],
  [Ein starker, abrupter Stoß.],
  [#align(center, image("../images/fase_4.png", width: 50%))],

  [*5. Lauf bis zum Anschlag*],
  [Nach dem ersten Sperrkontakt setzt sich der Zahn in der Sperrung, und der Anker läuft noch um einen kleinen Winkel bis zum Anschlag weiter.],
  [Das geschieht sehr nahe an der Sperrung. Sperrung und Anschlag bilden meist einen starken Impuls.],
  [#align(center, image("../images/fase_5.png", width: 50%))],
)

Die genaue Reihenfolge ist:

#align(center)[
  #box(fill: rgb("F3F5F7"), inset: 9pt, radius: 3pt)[
    *Auslösung → Impuls → Fall → Sperrung → Lauf bis zum Anschlag*
  ]
]

Die Sperrung beginnt, bevor der Anker den Anschlag erreicht. Es sind aufeinanderfolgende Vorgänge, aber der Abstand zwischen ihnen ist sehr kurz, und ihre Schwingungen überlagern sich in einer gewöhnlichen Tonaufzeichnung.

=== Die drei akustischen Impulse

Die Fachliteratur zur Uhrenmessung beschreibt in jedem Tick oder Tack meist drei akustische Hauptimpulse:

+ *Auslösung.* Der Hebelstein tritt in die Ankergabel ein und setzt den Anker in Bewegung. Dieses erste Geräusch liefert eine präzise Zeitmarke, kann aber relativ schwach sein.
+ *Impuls.* Der Ankerradzahn läuft über die Hebefläche, und der Anker überträgt Energie auf die Unruh. Das Geräusch ist weniger regelmäßig und erscheint nicht immer als einzelnes Maximum.
+ *Sperrung und Anschlag.* Der Fall endet, wenn der nächste Ankerradzahn die Sperrfläche erreicht. Unmittelbar danach beendet der Anker seinen Weg am Anschlag. Dieser dritte Impuls ist meist der stärkste.

#pulses-diagram([Die drei akustischen Impulse eines Ticks oder Tacks, vereinfacht.])

Die reale Signalform enthält bipolare Schwingungen, Rückpraller und Resonanzausläufer. Ein kurzer mechanischer Stoß regt viele Frequenzen in Werk, Brücken, Platine, Gehäuse, Glas und im Sensor selbst an. Die Höhe jedes Maximums hängt daher nicht nur vom mechanischen Kontakt ab, sondern auch von der Kontaktstelle, der Lage der Uhr, dem Anpressdruck des Mikrofons und dem Frequenzgang des Aufzeichnungssystems.

#note[Deuten Sie nicht jedes Maximum als ein bestimmtes Bauteil. Die Signalform ist die gemeinsame Antwort von Hemmung, Werk, Gehäuse, Halter und Mikrofon. Auslösung, Impuls und Sperrung werden an ihren Zeitpunkten erkannt. Eine einzelne Schwingung der Signalform lässt sich keinem bestimmten mechanischen Kontakt eindeutig zuordnen.]

=== Unterschiede zwischen Tick und Tack

Tick und Tack entsprechen den abwechselnden Vorgängen an Eingangs- und Ausgangspalette. Ihre Zeiten sollten im Idealfall symmetrisch zur Ruhelage der Unruh sein, ihre akustische Form und ihr elektrischer Pegel können sich aber unterscheiden. Mögliche Ursachen sind geometrische Unterschiede zwischen den Paletten, die Tiefe der Sperrung, die Lage der Uhr und eine ungleiche Übertragung der Schwingungen zum Mikrofon.

Ein Höhenunterschied zwischen den Maxima von Tick und Tack weist allein noch nicht auf einen Fehler hin. Wichtiger sind die zeitliche Stabilität, die Wiederholbarkeit in jeder Richtung und der richtige Abstand zwischen den beiden Vorgängen.

=== Was am Geräusch gemessen wird

#sound-diagram([Wie Gangabweichung, Abfallfehler und Amplitude aus dem Geräusch gewonnen werden.])

== Wie tg-expert den Ton verarbeitet

Der Algorithmus von tg-expert stammt aus dem quelloffenen Programm tg. Er klassifiziert weder mechanische Bauteile noch Phasen der Hemmung. Er wandelt das Audio in eine Hüllkurve um, sucht die periodische Wiederholung des Musters und misst Zeitmarken. @algorithm beschreibt die Einstellungen der einzelnen Schritte.

=== Verarbeitungsschritte

#table(
  columns: (12mm, 45mm, 99mm),
  inset: 5pt,
  stroke: rgb("B7C1CA"),
  table.header([Nr.], [Operation], [Zweck]),
  [1], [Hochpassfilter], [Verringert Drift, langsame Schwingungen und Handhabungsgeräusche.],
  [2], [Rauschunterdrückung], [Schaltet Passagen mit ungewöhnlich hoher Energie stumm. Nur im Vollmodus.],
  [3], [Gleichrichtung], [Macht das ganze Signal positiv.],
  [4], [Tiefpassfilter], [Gewinnt die zeitliche Hüllkurve des Geräuschs.],
  [5], [FFT-Autokorrelation], [Findet die Periodizität ohne fest vorgegebene Tick-Signalform.],
  [6], [Zyklusfaltung], [Richtet viele Zyklen aus und erzeugt eine repräsentative Signalform.],
  [7], [Getrimmter Mittelwert], [Verwirft die höchsten Werte (standardmäßig 20 %), um zufällige Stöße abzuschwächen.],
  [8], [Tick/Tack-Trennung], [Sucht den Gegenschlag nahe der halben Periode.],
  [9], [Hebungszeit], [Findet Beginn und Ende der Hebung in jedem Schlag.],
  [10], [Vorlagenkorrelation], [Findet die einzelnen Schläge, die im Gangdiagramm gezeichnet werden.],
)

=== Filterung und Hüllkurve

Der Hochpassfilter erhält schnelle Stöße und verringert langsame Bewegungen und Drift. Die Gleichrichtung entfernt das Vorzeichen der Schwingung. Der Tiefpassfilter glättet das gleichgerichtete Signal und erzeugt eine Energiehüllkurve. Die weitere Erkennung arbeitet hauptsächlich mit dieser Hüllkurve statt mit den einzelnen hochfrequenten Schwingungen des ursprünglichen Audiosignals.

Diese Umwandlung macht die Erkennung robuster, bedeutet aber auch, dass tg-expert nicht versucht, Auslösung, Impuls, Fall, Sperrung und Anschlag ausdrücklich zu trennen.

=== Gangabweichung und Periode

Das Programm berechnet die Autokorrelation der Hüllkurve. Ein periodisches Signal ähnelt sich selbst, wenn es um eine Zahl von Samples verschoben wird, die seiner Periode entspricht; die Autokorrelation enthält daher wiederkehrende Maxima. Die untersuchten Verschiebungen reichen bis zu zwei Dritteln des analysierten Tons, sodass jede mindestens ein Drittel davon vergleicht.

In jedem Zyklus werden Periode und Schlag gleichzeitig in vier Tonlängen gesucht. Gewählt wird die längste mit stabiler Periode, und die Amplitude und die einzelnen Schläge werden nur aus ihr gewonnen.

Ist die Schlagzahl gewählt, sucht der Algorithmus um die erwartete Periode. Eine Uhr mit 28800 bph macht acht Schläge pro Sekunde:

$ 28800 / 3600 = 8 " Schläge/s" $

Der Abstand zwischen einem Tick und dem folgenden Tack beträgt ungefähr:

$ 1 / 8 = 0.125 " s" $

Die Periode, von einem Tick zum nächsten Tick, beträgt ungefähr 0.25 s. Das Programm misst diese Periode und sucht den Tack nahe ihrer Mitte.

Die Messung der Gangabweichung hängt vor allem davon ab, dass sich das Muster gleichmäßig wiederholt. Ein Ton kann daher eine überzeugende Gangabweichung liefern, auch wenn das erste Geräusch, die Auslösung, nicht ganz deutlich zu erkennen ist.

#note(
  [Eine gute Messung der Gangabweichung bestätigt nicht automatisch die der Amplitude. Der Algorithmus kann der Periodizität mit einem starken und stabilen Teil des Geräuschs folgen. Die Amplitude hängt dagegen davon ab, dass die zeitlichen Grenzen der Hebung richtig gefunden werden.]
)

=== Abfallfehler

Der Abfallfehler beschreibt, wie ungleich die beiden abwechselnden Intervalle sind: vom Tick zum Tack und vom Tack zum nächsten Tick. tg-expert vergleicht sie und zeigt B.E. als positiven Wert in Millisekunden.

=== Amplitude

Die Amplitude wird nicht aus der Höhe der Signalform berechnet. tg-expert schätzt die Zeit, in der die Unruh den Hebungswinkel durchläuft, und verknüpft sie mit dem für das Werk eingestellten Hebungswinkel.

Die Berechnung nimmt eine annähernd sinusförmige Bewegung der Unruh an. Beim gleichen Hebungswinkel durchquert eine Unruh mit hoher Amplitude den mittleren Bereich *mit höherer Geschwindigkeit*. Daher gilt:

- eine kurze Hebungszeit entspricht einer größeren Amplitude;
- eine lange Hebungszeit entspricht einer kleineren Amplitude.

Die Hebungszeit jedes Schlags wird an einer geglätteten Signalform gemessen:

+ *Beginn:* ein frühes lokales Maximum, nachdem das Geräusch eine Schwelle überschritten hat. Es
  liegt normalerweise nahe der Auslösung.
+ *Ende:* das erste lokale Maximum der letzten Impulsgruppe. Die lauteste Gruppe ist nicht immer die
  letzte; deshalb werden je Schlag bis zu vier Gruppen verglichen und die Tick- und Tack-Gruppen
  verwendet, deren Amplituden am besten übereinstimmen.

Wird kein annehmbares Paar gefunden, ist die Amplitude nicht verfügbar. Beide Punkte sind akustische
Schätzungen, kein Nachweis des genauen Zeitpunkts von Auslösung, Sperrung oder Anschlag.

#note(
  [*Wird das Auslösegeräusch nicht erkannt, ist die Amplitude zu hoch.* Bleibt das erste Geräusch unter der Erkennungsschwelle, beginnt tg-expert zu spät zu messen. Die geschätzte Hebungszeit wird kürzer, und die Formel ergibt eine künstlich hohe Amplitude. Der Wert kann trotzdem vernünftig aussehen.]
)

Auch der Hebungswinkel ist entscheidend. Da er direkt als Faktor in die Gleichung eingeht, ergibt ein Fehler von 4 % im eingegebenen Hebungswinkel bei gleicher gemessener Hebungszeit einen Fehler von etwa 4 % in der berechneten Amplitude.

=== Was der Algorithmus unterscheidet

#table(
  columns: (70mm, 86mm),
  inset: 5pt,
  stroke: rgb("B7C1CA"),
  table.header([Element], [Behandlung in tg-expert]),
  [Tick und Tack], [Sie werden gefunden und getrennt gehalten.],
  [Drei akustische Impulse], [Sie werden nicht einzeln klassifiziert. Sie sind Teil einer gemeinsamen Hüllkurve.],
  [Höhe des Maximums], [Sie beeinflusst Erkennung und Schwellen, bestimmt aber nicht die Amplitude.],
  [Hebungszeit], [Sie wird aus dem Beginn des Geräuschs und seiner letzten Impulsgruppe geschätzt.],
  [Amplitude der Unruh], [Sie wird aus Hebungszeit, Periode und eingestelltem Hebungswinkel abgeleitet.],
)

== Ist die Messung zuverlässig?

Prüfen Sie das, bevor Sie die Zahlen deuten.

#table(
  columns: (35mm, 61mm, 60mm),
  inset: 5pt,
  stroke: rgb("B7C1CA"),
  table.header([Merkmal], [Gute Messung], [Fragliche Messung]),
  [Hintergrund], [Niedrig und zwischen den Schlägen stabil.], [Dauerrauschen, Stöße oder wechselnder Rauschpegel.],
  [Auslösung], [Beginn sichtbar, sauber und wiederholbar.], [Beginn verdeckt, zeitweise fehlend oder wechselnd.],
  [Letzter Impuls], [Stark, aber nicht übersteuert.], [Flache Spitze, Übersteuerung oder zu langer Resonanzausläufer.],
  [Tick und Tack], [Beide werden gleichmäßig erkannt.], [Einer verschwindet oder ändert sich ständig.],
  [Gangdiagramm], [Klar definierte Linien.], [Punktwolken, Sprünge oder doppelte Linien.],
  [Gangabweichung], [Über mehrere Messfenster stabil.], [Plötzliche Änderungen ohne physische Änderung an der Uhr.],
  [Amplitude], [Plausibel und über gleichwertige Messfenster einheitlich.], [Große Sprünge bei stabiler Gangabweichung.],
)

== Was das Geräusch nicht verrät

Die Signalform von tg-expert eignet sich, um Periodizität, Stabilität und Erkennungsqualität zu beurteilen. Allgemein lässt sich auch der Beginn des Geräuschs der Auslösung, der mittlere Bereich dem Impuls und der letzte Impuls der Sperrung und dem Anschlag zuordnen. Für sich allein kann sie jedoch kein bestimmtes Bauteil anhand einer akustischen Resonanz diagnostizieren und ersetzt bei dauerhaften Auffälligkeiten nicht die direkte Prüfung der Hemmung.

== Quellen

1. Witschi Electronic AG. _Prüfmethoden mechanischer Uhren_. Büren an der Aare, 2025. Abschnitte „Akustische Messung“, „Das Schlaggeräusch der Schweizer Ankerhemmung“, „Gangabweichung“, „Abfallfehler“ und „Amplitude“. Englische Ausgabe:\
   #link("https://www.witschi.com/wp-content/uploads/firmwares/8Z1UtLGf/20251118_witschi_testing-methods-for-mechanical-watches_en.pdf")

2. Israel, Robin. „The Swiss lever escapement - Part 1: For everyone“. _R.I.O. Uhrenwerkstätte_, 28. Oktober 2026.\
   #link("https://www.rio-uhren.de/en/blog/2026/10/28/schweizer-ankerhemmung/")

3. Velásquez Enriquez, Guido Alfonso. „The Beat Noise Of The Swiss Lever Escapement“. Video, 21. Oktober 2013. Sekundärquelle, laut Beschreibung auf Grundlage von Unterlagen von Witschi, Audemars Piguet und Zeitwaagen-Handbüchern.\
   #link("https://www.youtube.com/watch?v=_h6s_-78IwY")
