#import "../lib.typ": *

= Das Hauptfenster <main-window>

#shot("main-window.png", [Das Hauptfenster bei der Messung einer Uhr mit 28800 bph.])

Das Fenster besteht aus einer Menüleiste, einer oberen Leiste, einer Reiterzeile, der
Ergebnistabelle, links dem Gangdiagramm und rechts der Seite #ui[Signalformen], #ui[Verlauf]
oder #ui[Korrelationen]. Der erste Reiter ist der *Echtzeit-Reiter* mit der laufenden Messung.
Die anderen enthalten Abschnitte und Aufnahmen (siehe @concepts).

== Die obere Leiste

Von links nach rechts:

/ Uhr: die Liste der gespeicherten Uhren. Die Auswahl einer Uhr stellt ihre Schlagzahl und
  ihren Hebungswinkel ein. Die Speichern-Schaltfläche legt die aktuellen Werte unter einem
  Namen ab, die Löschen-Schaltfläche entfernt die gewählte Uhr.
/ BEAT: die Schlagzahl in bph. Wählen Sie eine Voreinstellung, geben Sie einen Wert ein, oder
  wählen Sie #ui[auto], damit das Programm sie findet.
/ L.A.: der Hebungswinkel in Grad, von 10 bis 90.
/ Audio-Schaltfläche: zeigt den verwendeten Audioeingang. Ein Klick öffnet die
  Audioeinstellungen.
/ LIVE abhören: gibt den Audioeingang über Kopfhörer wieder (siehe @live-listening).
/ cal: der Wert cal, von −100 bis +100 s/d. Die Kalibrierung trägt ihn ein; Sie können ihn
  auch eingeben.
/ Lage: die Lage der Uhr: Zifferblatt oben, Zifferblatt unten, Krone oben, Krone unten, Krone
  links, Krone rechts oder nicht gesetzt.
/ Markieren: markiert ein Ereignis im Verlauf des Abschnitts: eine Regulierung, das Aufziehen
  oder eine Notiz (siehe @marks).
/ Aufzeichnen / Pause: beginnt einen Abschnitt, pausiert ihn und setzt ihn fort (siehe @runs).
/ Beenden: beendet den Abschnitt, der in einen eigenen Reiter kommt.
/ Messung festhalten: behält die aktuelle Messung in einem neuen Reiter, ohne die Aufzeichnung
  zu beenden. Nur während der Aufzeichnung verfügbar.
/ Aktuelle Aufnahme / Aktueller Abschnitt: der Name der Aufnahme oder des Abschnitts im
  gewählten Reiter, den Sie bearbeiten können, mit einer Löschen-Schaltfläche.

== Die Menüs

#block(breakable: false, table(columns: (18%, 82%),
  table.header([Menü], [Einträge]),
  [Datei], [#ui[Neue Sitzung], #ui[Sitzung öffnen…], #ui[Zuletzt verwendet],
    #ui[Audiodatei importieren…] (siehe @recordings), #ui[Speichern],
    #ui[Speichern unter…], #ui[Daten exportieren…] (siehe @export),
    #ui[Bericht exportieren…] (siehe @report) und #ui[Beenden].],
  [Bearbeiten], [#ui[Ereignis markieren…] (siehe @marks),
    #ui[Ausgewählten Zeitraum löschen] (siehe @delete-range),
    #ui[Abschnitt oder Aufnahme löschen…] (siehe @delete), #ui[Abschnitte zusammenführen…]
    (siehe @combine) und
    #ui[Uhr oder Hebungswinkel korrigieren…] (siehe @lift-angle-correction).],
  [Ansicht], [#ui[Projekt- und Notizbereich] (siehe @notes-panel).],
  [Einstellungen], [#ui[Audioeinstellungen…] (siehe @audio-setup),
    #ui[Algorithmuskonfiguration…] (siehe @algorithm-configuration) und
    #ui[Briefkopf des Berichts…] (siehe @letterhead).],
  [Werkzeuge], [#ui[Kalibrierung starten] oder #ui[Kalibrierung beenden] (siehe
    @calibration), #ui[Geführte Messung…] (siehe @guided), #ui[Gangreservetest…] (siehe
    @power-reserve), #ui[Lagenbewertung…] (siehe @positional) und
    #ui[Abschnitte vergleichen…] (siehe @compare).],
  [Hilfe], [#ui[Benutzerhandbuch] und #ui[Über tg-expert], mit der Version, der Lizenz und
    einem Link zum Quellcode.],
))

== Tastenkürzel

#table(columns: (24%, 26%, 18%, 32%),
  table.header([Kürzel], [Aktion], [Kürzel], [Aktion]),
  [Strg+Leertaste], [Aufnahme machen], [Strg+E], [Daten exportieren],
  [Strg+N], [Neue Sitzung], [Strg+P], [Bericht exportieren],
  [Strg+O], [Sitzung öffnen], [F1], [Benutzerhandbuch],
  [Strg+S], [Speichern], [Strg+Q], [Beenden],
  [Strg+Umschalt+S], [Speichern unter], [Strg+M], [Ereignis markieren],
)

Ein Kürzel wirkt nur, solange sein Menüeintrag oder seine Schaltfläche verfügbar ist.

== Die Ergebnistabelle

Die Tabelle oben in jedem Reiter zeigt:

/ RATE: die Gangabweichung in s/d (Sekunden pro Tag), korrigiert mit dem Wert cal.
/ AMP.: die Amplitude in Grad, sofern sie sich messen lässt. Werden Tick und Tack getrennt
  gemessen, stehen beide in Klammern hinter dem Mittelwert: `244° (246°/242°)` bedeutet 246°
  für den Tick und 242° für den Tack.
/ B.E.: der Abfallfehler in ms.
/ L.A.: der verwendete Hebungswinkel.
/ BEAT: die verwendete Schlagzahl in bph. Ein mit \~ markierter Wert ist eine freie Schätzung,
  die erscheint, wenn das Signal nicht zur gewählten Schlagzahl passt.

Links neben der Tabelle zeigt ein Uhrsymbol den Zustand des Signals:

#block(breakable: false, table(columns: (26%, 74%),
  table.header([Uhrsymbol], [Zustand]),
  [#clock-icon("no-input") *0*], [Kein Audioeingang.],
  [#clock-icon("no-beat") *?*], [Audio ist vorhanden, aber es wurde noch keine Schlagzahl erkannt.],
  [#clock-icon("other-beat") *!*], [Kein gültiger Rhythmus bei der gewählten Schlagzahl.],
  [#clock-icon("ok")], [Audio und eine gültige Schlagperiode werden erkannt.],
))

Die vier Quadrate daneben sind die vier Analysefenster; ein Quadrat leuchtet, wenn sein Fenster
eine gültige Periode hat. Halten Sie den Mauszeiger über das Symbol, um diese Erklärung im
Programm zu sehen.

== Das Gangdiagramm

Das Gangdiagramm zeichnet jeden Schlag als Punkt. Der neueste Schlag ist unten,
die älteren wandern nach oben. Die Angaben links sind die Zeit seit Beginn der Messung, in
Minuten und Sekunden.

#shot("paper-strip.png", [Das Gangdiagramm mit seinen Bedienelementen. Tick und Tack bilden
zwei nahe beieinander liegende Linien, daneben der Amplitudenverlauf.],
width: 45%)

So lesen Sie es:

- *Senkrechte Linien:* Die Uhr geht richtig.
- *Linien, die sich nach oben hin nach rechts neigen:* Die Uhr geht vor.
- *Linien, die sich nach oben hin nach links neigen:* Die Uhr geht nach.
- *Zwei getrennte Linien*, eine für den Tick und eine in anderer Farbe für den Tack: Es gibt
  einen Abfallfehler.
- *Verstreute Punkte:* Das Signal ist schlecht, oder das Werk läuft unregelmäßig.

#strips([Dieselbe Uhr: genau, 20 s/d Vorgang, 20 s/d Nachgang, mit Abfallfehler und mit
schlechtem Signal.],
  on-time: [Geht richtig],
  gains: [Geht vor],
  loses: [Geht nach],
  beat-error: [Abfallfehler],
  poor-signal: [Schlechtes Signal],
)

Die Legende unten nennt die übrigen Linien:

- *Amplitude*: die rosa Linie, abzulesen auf der Gradskala oben;
- *Gang-Hilfslinie*: die gestrichelten blauen Linien neigen sich mit der gemessenen
  Gangabweichung, geglättet über etwa 10 Sekunden. Verlaufen die Punkte parallel dazu, ist die
  Gangabweichung stabil.

Zwei Skalen am oberen Rand teilen sich die senkrechten Rasterlinien: die Amplitude in Grad und
die Zeit in ms. Ein Punkt, der einen seitlichen Rand überschreitet, erscheint am anderen wieder.
Nahe einem Rand kann ein Punkt auf beiden Seiten erscheinen.

Die Schaltflächen unter dem Diagramm:

/ < und >: verschieben das Diagramm um eine Rasterteilung.
/ Löschen: löscht das Diagramm und beginnt von vorn (nur im Echtzeit-Reiter).
/ Zentrieren: setzt den neuesten Schlag in die Mitte des Diagramms.
/ −, 1x, +: Zoom, von 0.25× bis 8×. Bei 1× ist das Diagramm etwa 30 ms breit. #ui[1x] kehrt zu
  dieser Stufe zurück.

Die Einstellungen unter den Schaltflächen:

/ Y-Marke (s): der Abstand zwischen den Marken auf der senkrechten Achse, in Sekunden. + und −
  ändern ihn um 1 s. Kleinere Werte, etwa 0.5, können Sie eingeben.
/ Y-Fenster (s): der senkrecht angezeigte Zeitraum, in Sekunden.

== Die Signalform-Anzeigen <waveforms>

Die Seite #ui[Signalformen] zeigt den gemittelten Klang der Schläge:

/ Tick: der gemittelte Klang des ersten Schlags.
/ Tack: der gemittelte Klang des zweiten Schlags.
/ Volle Periode: Tick und Tack zusammen, beide hervorgehoben.

#shot("waveform-panels.png", [Die Signalform-Anzeigen. Jeder Schlag zeigt die getrennten Klicks
der Hemmung.])

Scharfe, getrennte Klicks bedeuten ein gutes Signal. Eine flache oder unscharfe Signalform
bedeutet, dass das Mikrofon die Uhr nicht gut aufnimmt.

Die Anzeigen für Tick und Tack haben unten eine ms-Skala und oben eine Amplitudenskala in Grad.
Wird die Amplitude akzeptiert, zeigen sie auch, wie sie gemessen wurde:

- die *blaue Linie* markiert den Beginn der Hebungszeit, nahe der Auslösung;
- die *Linie in der Amplitudenfarbe* markiert ihr Ende, in der letzten Impulsgruppe;
- die *grüne Kurve* ist die geglättete Signalform, mit der beide gefunden werden. Aufnahmen
  älterer Versionen enthalten sie möglicherweise nicht.

Beide Skalen beginnen bei 0 ms, dem Mittelwert der bisher erkannten Enden der Hebungszeit. Sie
bleiben stehen: Findet eine Analyse ein anderes Ende, bewegt sich nur dessen Linie. Die Amplitude
in AMP. ergibt sich aus dem Abstand der beiden Linien. Der Mittelwert beginnt neu mit
#ui[Löschen], mit einer neuen Sitzung oder mit einer anderen Uhr, einem anderen Eingang, einer
anderen Schlagzahl oder einem anderen Hebungswinkel. Ebenso nach etwa fünf Sekunden ohne Schlag
oder wenn sich der Klang etwa zwei Sekunden lang ändert.

Die Ansicht erweitert sich bei Bedarf nach links, um die eingestellte Mindestamplitude
einzubeziehen. Das ändert nur die Darstellung.

Die Zeile unter den Anzeigen meldet, was fehlt. Halten Sie den Mauszeiger darüber, wenn der Text
abgeschnitten ist.

/ Amplitude nicht verfügbar: Der Schlag wird erkannt, aber die Amplitude lässt sich nicht
  messen. RATE und B.E. bleiben verfügbar, B.E. ist aber weniger genau.
/ Nur Gang: Die Periode ist stabil, aber Tick und Tack lassen sich nicht trennen. Nur RATE wird
  aktualisiert: Es gibt keinen Abfallfehler, keine Amplitude und keine Signalform, und
  Gangdiagramm und Verlauf erhalten nichts Neues, bis Tick und Tack wieder erkannt werden.

Die Seiten #ui[Verlauf] und #ui[Korrelationen] werden in @trend beschrieben.

== Der Projekt- und Notizbereich <notes-panel>

Dieser Bereich enthält die Angaben zur Sitzung und Ihre Notizen. Blenden Sie ihn mit
#ui[Projekt- und Notizbereich] im Menü #ui[Ansicht] ein oder aus. Er schwebt über dem rechten
Teil der Reiter; ziehen Sie seinen linken Rand, um die Breite zu ändern.

/ Projekt: #ui[Projektname], #ui[Auftragsreferenz], #ui[Eigentümer] und #ui[Letzte Revision]
  in der einklappbaren Gruppe #ui[Angaben]; die Uhr der Sitzung, die in der oberen Leiste
  gewählt wird; und #ui[Allgemeine Notizen].
/ Messung: die Notizen des Abschnitts oder der Aufnahme im gewählten Reiter. Im Echtzeit-Reiter
  sind es die Notizen des laufenden Abschnitts; sie gehen bei #ui[Beenden] mit ihm in seinen
  Reiter. Nach dem Beenden gibt es keinen Abschnitt für Notizen, und die Seite zeigt das an.

#shot("notes_project.png", [Die Seite Projekt mit den Angaben zur Identifikation und den
allgemeinen Notizen.], width: 50%)

#shot("notes_measurement.png", [Die Seite Messung mit den Notizen zu einer
Aufnahme.], width: 55%)

Geben Sie #ui[Letzte Revision] als `JJJJ`, `JJJJ-MM` oder `JJJJ-MM-TT` ein. Ein ungültiges Datum
wird rot angezeigt und nicht gespeichert.

Eingaben ändern die Sitzung sofort; es gibt keine Schaltfläche zum Anwenden. Notizen sind reiner
Text, bis zu 64 KiB je Notiz, und können für den PDF-Bericht einfach formatiert werden (siehe
@report-notes).
