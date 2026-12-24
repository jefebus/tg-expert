#import "../lib.typ": *

= Audiodateien (WAV und FLAC) <recordings>

Eine WAV- oder FLAC-Datei mit dem Ton einer Uhr kann statt des Mikrofons der Audioeingang sein. Sie wird genau wie
Live-Ton analysiert: Gangdiagramm, Messwerte, Signalformen und Verlauf funktionieren wie gewohnt, und Abschnitte
und Aufnahmen entstehen auf dieselbe Weise. Verwenden Sie sie, um:

- Ton zu messen, der mit einem anderen Gerät aufgezeichnet wurde;
- Algorithmuseinstellungen am selben Ton zu vergleichen;
- eine lange Aufzeichnung schnell zu analysieren.

== Eine Audiodatei importieren

Eine Audiodatei wird importiert, nicht geöffnet: Sie wird zum Audioeingang der aktuellen Sitzung, die ihre
Abschnitte und Aufnahmen behält. Es gibt drei Wege:

- #ui[Audiodatei importieren…] im Menü #ui[Datei];
- #ui[Audiodatei…] am Ende der Liste #ui[Eingabegerät] in den Audioeinstellungen;
- eine `.wav`- oder `.flac`-Datei auf der Kommandozeile: `tg-expert uhr.flac`. Alle Kanäle werden gemischt, und der
  aktuelle Wert cal wird verwendet.

Ein Dialog zeigt dann Namen, Abtastrate und Dauer der Datei und fragt nach:

/ Kanal: bei Dateien mit mehr als einem Kanal #ui[Alle Kanäle gemischt] oder ein einzelner. Verwenden Sie einen
  einzelnen, wenn nur er das Mikrofon enthält oder der andere stärker rauscht.
/ Uhr: eine der gespeicherten Uhren, die ihre Schlagzahl und ihren Hebungswinkel einträgt. Ändern Sie einen der
  beiden Werte von Hand, ist keine Uhr mehr gewählt.
/ Schläge pro Stunde (bph) und Hebungswinkel (Grad): die der Uhr in der Audiodatei. Eine falsche Schlagzahl ergibt
  keine Ergebnisse; #ui[auto] erkennt sie.
/ Kalibrierung (s/d): der Wert cal der Soundkarte, mit der die Datei entstanden ist. Er ist mit dem aktuellen Wert
  cal vorbelegt und gilt nur für diese Audiodatei: Der Wert cal Ihres eigenen Eingabegeräts ändert sich nicht.

#shot("import-recording.png", [Der Dialog beim Importieren einer Audiodatei mit einem Kanal.], width: 55%)

Die gewählte Uhr, Schlagzahl und der Hebungswinkel werden auch in der oberen Leiste eingestellt.

Unterstützte Abtastraten sind 22.05, 32, 44.1 und 48 kHz. Wandeln Sie Dateien mit anderen Raten vorher mit einem
Audioeditor um. WAV-Dateien können Ganzzahl- oder Gleitkomma-PCM enthalten, FLAC-Dateien jede Bittiefe haben.

== Abschnitte aus einer Audiodatei

- Das Importieren einer Audiodatei beginnt einen neuen Abschnitt am Anfang der Datei. Ein Abschnitt, der noch vom
  vorherigen Eingang aufgezeichnet wird, endet und kommt in seinen Reiter.
- Die Zeiten im Abschnitt, im Verlauf und im Gangdiagramm sind Zeiten der Audiodatei, keine Uhrzeiten.
- Der Abschnitt wird nach der Datei benannt, ohne Endung und auf 40 Zeichen gekürzt: #ui[Abschnitt 3 take_01].
  Seine Notizen beginnen mit #ui[Erstellt aus der Audiodatei: take_01.flac]. Sie können beides ändern.
- Am Ende der Audiodatei hält die Wiedergabe an, und der Abschnitt kommt wie mit #ui[Beenden] in einen eigenen Reiter.
  Die Datei bleibt geöffnet und kann in einem neuen Abschnitt erneut abgespielt werden.

#note[Die Audiodatei wird nicht in der Sitzung gespeichert. Die `.tgj`-Datei enthält nur die Messungen, wie beim
Mikrofon.]

== Der Audiodatei-Player

Solange eine Audiodatei der Eingang ist, zeigt ein kleines Fenster #ui[Audiodatei-Player] den Namen der Datei, die
Position darin und ihre Länge. Sie können es beliebig verschieben.

/ Abspielen / Pause: spielt die Audiodatei ab oder hält sie an. Am Ende spielt es sie erneut von Anfang an ab, in einem
  neuen Abschnitt.
/ ⏮: spielt die Audiodatei erneut von Anfang an ab, in einem neuen Abschnitt, mit demselben Kanal und demselben Wert
  cal.
/ Max. Tempo: analysiert die Audiodatei so schnell, wie der Computer kann.
/ Schließen: schließt die Audiodatei und kehrt zum Eingabegerät der Audioeinstellungen zurück. Das Schließen des
  Fensters oder die Wahl eines anderen Eingabegeräts tut dasselbe.

#shot("recording-player.png", [Der Audiodatei-Player.], width: 45%)

Die Audio-Schaltfläche in der oberen Leiste zeigt #ui[Audiodatei: Name · Rate]. Das Feld #ui[cal] zeigt den Wert cal
der Audiodatei; eine Änderung betrifft nur die Audiodatei.

== Abhören und maximales Tempo

In Echtzeit gibt #ui[LIVE abhören] die Audiodatei über das Ausgabegerät wieder.

Mit #ui[Max. Tempo] ist die Analyse meist um ein Vielfaches schneller als in Echtzeit, und es gibt kein Abhören. Die
Messwerte des Verlaufs sind dieselben wie in Echtzeit, einer je 2 s der Audiodatei, und dieselben wie die von
`tg-expert-cli`. Auch der Bildschirm wird alle 2 s der Audiodatei aktualisiert, daher springen Gangdiagramm und
Messwerte. Die Dauer hängt von der Länge der Audiodatei, ihrer Abtastrate und dem Computer ab; andere
aktive Programme verlangsamen die Analyse. Der leichte Modus ist schneller, aber weniger stabil (siehe @modes).

Um von der Kommandozeile mit maximalem Tempo zu importieren, fügen Sie `--max-speed` hinzu:
`tg-expert --max-speed uhr.flac`. Läuft das Programm bereits, wird die Datei dort mit dem dort gewählten Tempo
importiert, und die Option hat keine Wirkung.

== Von der Kommandozeile <cli>

`tg-expert-cli` analysiert eine Audiodatei ohne Fenster und ohne Audiogerät, schneller als in Echtzeit, und gibt eine
Zusammenfassung der ganzen Datei aus. Es wird neben `tg-expert` installiert (unter macOS in
`tg-expert.app/Contents/MacOS`). Sein Text ist immer englisch, mit Dezimalpunkt, damit Skripte ihn lesen können.

```
tg-expert-cli --bph 21600 --lift-angle 52 --cal 0 take.flac
tg-expert-cli --watch "Reverso" --cal +1.5 --tgj take.tgj take.wav
```

Geben Sie entweder `--watch` an, oder `--bph` und `--lift-angle` zusammen.

#table(columns: (30%, 70%),
  table.header([Option], [Bedeutung]),
  [`--watch NAME`], [Eine gespeicherte Uhr mit ihrer Schlagzahl und ihrem Hebungswinkel.],
  [`--bph N`], [Die Schlagzahl in bph, oder `auto`, um sie zu erkennen.],
  [`--lift-angle N`], [Der Hebungswinkel in Grad.],
  [`--cal N`], [Der Wert cal der Soundkarte, mit der die Datei entstanden ist, in s/d. Standard: 0.],
  [`--channel N`], [Analysiert einen Kanal, gezählt ab 1. Standard: alle Kanäle gemischt.],
  [`--settling SECONDS`], [Lässt die ersten Sekunden der Audiodatei weg, statt die im Programm gespeicherte Stabilisierungszeit zu verwenden. `0` behält alles.],
  [`--tgj FILE`], [Speichert zusätzlich eine Sitzung mit einem Abschnitt, benannt nach der Audiodatei.],
  [`--force`], [Erlaubt `--tgj`, eine vorhandene Datei zu ersetzen.],
  [`--progress`, `-q`], [Zeigt den Fortschritt immer oder nie. Standardmäßig wird er gezeigt, wenn die Fehlerausgabe ein Terminal ist.],
  [`--diagnose`], [Gibt auf der Fehlerausgabe zusätzlich aus, wie die Analysezyklen endeten und warum solche mit Gangabweichung keine Amplitude hatten.],
)

Die Algorithmusparameter, der Modus, die Stabilisierungszeit und die gespeicherten Uhren stammen aus der
Einstellungsdatei (siehe @settings-file), die nicht geändert wird.

=== Die Zusammenfassung

#block(breakable: false)[
```
Recording:    take.flac
              48000 Hz, 2 channels, all mixed, 1200.0 s
Beat rate:    21600 bph
Lift angle:   52 deg
Calibration:  +0.0 s/d
Algorithm:    full, default settings
Settling:     none (tg-expert.ini)
Summarised:   4.0 s to 1198.0 s of the recording, 100% with signal

                       mean       sd      min      max
Rate (s/d)             +3.1     0.52     +2.0     +4.2
Amplitude (deg)         243      1.8      239      247
  tic (deg)             246      2.1      241      251
  toc (deg)             240      1.9      236      244
Beat error (ms)        0.05    0.012     0.03     0.08

Analysed in 21.4 s (56.1x real time)
```
]

Die Statistiken sind die der Seite #ui[Verlauf]: Mittelwert (`mean`), Standardabweichung (`sd`), Minimum und Maximum der
Messwerte, einer alle 2 s, solange das Signal gut ist.

- Messwerte ohne stabiles Signal, nur mit Gangabweichung oder innerhalb der Stabilisierungszeit werden weggelassen. Die
  Amplitude wird weggelassen, wo sie nicht verfügbar ist.
- `Summarised` nennt den erfassten Teil der Audiodatei und wie viel davon ein gutes Signal hatte. Die ersten Messwerte
  kommen, sobald die Analyse genug Ton hat.
- Die Zeilen tic und toc erscheinen, wenn beide für den größten Teil der Audiodatei getrennt gemessen wurden.
- Mit `--bph auto` lässt eine Schlagzahl, die sich länger als eine Minute ändert, die Messwerte von vorn beginnen.
- Eine Zeile ohne Messwerte zeigt `no data`, nicht null.

=== Rückgabewert

#table(columns: (14%, 86%),
  table.header([Wert], [Bedeutung]),
  [0], [Die Audiodatei wurde analysiert, auch wenn es keine Messwerte gab.],
  [1], [Interner Fehler.],
  [2], [Ungültige Optionen oder eine nicht gespeicherte Uhr.],
  [3], [Die Audiodatei ist nicht lesbar, oder ihre Abtastrate wird nicht unterstützt.],
  [4], [Die Sitzungsdatei kann nicht geschrieben werden, existiert bereits oder es gibt nichts zu speichern.],
)

Meldungen gehen auf die Fehlerausgabe.
