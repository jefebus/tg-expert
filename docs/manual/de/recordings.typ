#import "../lib.typ": *

= Audiodateien (WAV und FLAC) <recordings>
Eine Tonaufzeichnung einer Uhr als WAV- oder FLAC-Datei kann statt des Mikrofons als Audioeingang dienen. Sie wird genau wie Live-Ton analysiert: Gangdiagramm, Messwerte, Wellenformen und Verlauf funktionieren wie gewohnt, und Abschnitte und Aufnahmen werden ebenso erstellt (siehe @runs). Das ist nützlich, um eine mit einem anderen Gerät gemachte Aufzeichnung zu messen, um Einstellungen des Algorithmus am selben Ton zu vergleichen oder um eine lange Aufzeichnung schnell zu analysieren.

== Eine Audiodatei importieren
Eine Audiodatei wird importiert, nicht geöffnet: Sie wird zum Audioeingang der aktuellen Sitzung, die ihre Abschnitte und Aufnahmen behält. Sitzungen werden mit #ui[Sitzung öffnen…] geöffnet (siehe @files).

- #ui[Audiodatei importieren…] im Menü #ui[Datei];
- #ui[Audiodatei…] am Ende der Liste #ui[Eingabegerät] in den Audioeinstellungen;
- eine `.wav`- oder `.flac`-Datei auf der Kommandozeile angeben: `tg-expert uhr.flac`. Alle Kanäle werden gemischt, und die aktuelle Kalibrierung wird verwendet.

Nach der Wahl der Datei zeigt ein Dialog ihren Namen, ihre Abtastrate und ihre Dauer und fragt nach:

- #ui[Kanal], bei Dateien mit mehr als einem Kanal: #ui[Alle Kanäle gemischt] oder ein einzelner Kanal. Verwenden Sie einen Kanal, wenn nur er das Mikrofon hat oder wenn der andere stärker rauscht.
- #ui[Uhr]: eine der gespeicherten Uhren, die ihre Schlagzahl und ihren Hebungswinkel einträgt. Wird einer der beiden Werte von Hand geändert, ist keine Uhr mehr gewählt.
- #ui[Schläge pro Stunde (bph)] und #ui[Hebungswinkel (Grad)] der Uhr in der Aufzeichnung, wie in der oberen Leiste. Eine falsche Schlagzahl ergibt gar keine Ergebnisse; #ui[Schätzung] erkennt sie.
- #ui[Kalibrierung (s/Tag)]: die Kalibrierung der Soundkarte, mit der die Aufzeichnung gemacht wurde, gemessen wie in @calibration. Sie ist mit der aktuellen Kalibrierung vorbelegt. Sie gilt nur, solange die Audiodatei der Eingang ist: Das Eingabegerät behält seine eigene, die in den Einstellungen gespeichert wird.

Die gewählte Uhr, Schlagzahl und der Hebungswinkel werden dann die der oberen Leiste.

Unterstützte Abtastraten sind 22.05, 32, 44.1 und 48 kHz. Dateien mit anderen Raten werden mit einer Meldung abgelehnt; wandeln Sie sie vorher mit einem Audioeditor um. WAV-Dateien können Ganzzahl- oder Gleitkomma-PCM enthalten; FLAC-Dateien werden in jeder Bittiefe angenommen.

== Abschnitte
Das Importieren einer Audiodatei beginnt einen neuen Abschnitt am Anfang der Aufzeichnung; ein Abschnitt, der mit dem vorherigen Eingang aufgezeichnet wurde, endet und kommt in seinen Reiter. Die Zeiten im Abschnitt, im Verlauf und im Gangdiagramm sind Zeiten der Aufzeichnung, nicht der Uhr des Computers.

Ein aus einer Datei aufgezeichneter Abschnitt wird nach ihr benannt, ohne Endung und auf 40 Zeichen gekürzt: #ui[Abschnitt 3 take_01]. Seine Notizen beginnen mit #ui[Erstellt aus der Audiodatei: take_01.flac]. Beides lässt sich wie bei jedem anderen Abschnitt ändern.

Am Ende der Datei hält die Wiedergabe an, und der Abschnitt wird wie mit #ui[Pause] in seinen eigenen Reiter geschlossen. Die Datei bleibt geöffnet: Sie kann von Anfang an erneut abgespielt werden, in einem neuen Abschnitt.

== Der Audiodatei-Player
Solange eine Audiodatei der Eingang ist, wird über dem Hauptfenster ein kleines Fenster #ui[Audiodatei-Player] mit ihren Bedienelementen gezeigt. Es lässt sich beliebig verschieben und erscheint wieder dort, wo es zuletzt war.

- Der Name der Datei.
- Der Fortschrittsbalken zeigt die Position in der Datei und ihre Länge als `Minuten:Sekunden`.
- #ui[Abspielen / Pause] spielt die Datei ab oder hält sie an. Am Ende spielt es sie erneut von Anfang an ab, in einem neuen Abschnitt.
- #ui[⏮] spielt die Datei erneut von Anfang an ab, in einem neuen Abschnitt, mit demselben Kanal und derselben Kalibrierung.
- #ui[Max. Tempo] analysiert die Datei so schnell, wie der Computer kann, statt in Echtzeit (siehe unten).
- #ui[Schließen] schließt die Audiodatei und kehrt zum Eingabegerät der Audioeinstellungen zurück. Das Schließen des Fensters oder die Wahl eines anderen Geräts in den Audioeinstellungen bewirkt dasselbe.

Die obere Leiste zeigt #ui[Audiodatei: Name · Rate] statt des Eingabegeräts. Das Feld cal zeigt die Kalibrierung der Datei; eine Änderung ändert nur die Kalibrierung der Datei.

== Abhören und maximales Tempo
In Echtzeit gibt #ui[LIVE abhören] die Datei über das Ausgabegerät wieder, wie beim Mikrofon.

Mit #ui[Max. Tempo] wird die Datei so schnell analysiert, wie der Computer kann, meist um ein Vielfaches schneller als in Echtzeit. Die Messwerte des Verlaufs sind dieselben wie in Echtzeit: Jeder analysiert den Ton, der am selben Zeitpunkt der Aufzeichnung endet, alle 2 s, wie schnell die Analyse auch läuft, und sie sind dieselben, die `tg-expert-cli` liefert. Der Bildschirm wird alle 2 s der Aufzeichnung aktualisiert, daher springen Gangdiagramm und Messwerte; der Verlauf erhält trotzdem alle seine Messwerte. Bei maximalem Tempo gibt es kein Abhören. Um eine Datei von der Kommandozeile aus mit maximalem Tempo zu öffnen, fügen Sie `--max-speed` hinzu: `tg-expert --max-speed uhr.flac`. Die Option wirkt nicht, wenn das Programm bereits läuft: Die Datei wird dort importiert, mit dem dort gewählten Tempo.

#note[Die Audiodatei wird nicht in der Sitzung gespeichert: Die `.tgj`-Datei enthält nur die Messungen, wie beim Mikrofon.]

== Von der Kommandozeile <cli>
`tg-expert-cli` analysiert eine Audiodatei, ohne das Fenster zu öffnen, ohne Audiogerät und ohne auf Echtzeit zu warten, und gibt eine Zusammenfassung der ganzen Aufzeichnung aus. Es wird neben `tg-expert` installiert (unter macOS in `tg-expert.app/Contents/MacOS`). Seine Texte sind auf allen Systemen englisch, mit Punkt als Dezimaltrennzeichen, damit Skripte sie lesen können.

```
tg-expert-cli --bph 21600 --lift-angle 52 --cal 0 aufnahme.flac
tg-expert-cli --watch "Reverso" --cal +1.5 --tgj aufnahme.tgj aufnahme.wav
```

- Die Uhr: entweder `--watch NAME`, eine gespeicherte Uhr mit ihren bph und ihrem Hebungswinkel, oder `--bph` (eine Zahl oder `guess`) und `--lift-angle` zusammen.
- `--cal`: die Kalibrierung der Soundkarte, mit der die Aufzeichnung gemacht wurde, in s/Tag, wie im Programm. Ohne sie wird 0 verwendet; die Zusammenfassung zeigt den verwendeten Wert.
- `--channel N` analysiert einen Kanal, ab 1; standardmäßig werden alle gemischt.
- `--settling SEKUNDEN` lässt die Messwerte der ersten Sekunden der Aufzeichnung weg (siehe @trend), statt der im Programm gespeicherten Einschwingzeit. `--settling 0` behält alle.
- `--tgj DATEI` speichert die Aufzeichnung zusätzlich als Sitzung mit einem Abschnitt, nach der Aufzeichnung benannt, wie es das Programm am Ende einer Audiodatei tut. Eine vorhandene Datei wird nur mit `--force` ersetzt.
- Während der Analyse zeigt eine Zeile auf der Fehlerausgabe den Fortschritt: Anteil und Sekunden der analysierten Aufzeichnung, Tempo und welcher Anteil bisher ein gutes Signal hatte. Sie erscheint, wenn die Fehlerausgabe ein Terminal ist; `--progress` zeigt sie immer, `-q` nie.
- `--diagnose` gibt zusätzlich auf der Fehlerausgabe aus, wie die Analysezyklen (einer pro Messwert des Verlaufs, alle 2 s der Aufzeichnung) endeten, mit dem Erkennungsstatus des Programms, und warum Zyklen mit Gang keine Amplitude hatten.

Die Zusammenfassung sieht so aus:

```
Recording:    aufnahme.flac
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

Die Tic- und Toc-Zeilen erscheinen, wenn beide Schläge für den Großteil der
Aufzeichnung getrennt gemessen wurden. Sie zeigen dieselben Statistiken wie
die Amplitudenzeile, für jeden Schlag einzeln.

Was sie enthält, um eine Aufzeichnung mit anderen Zeitwaagen zu vergleichen: die Messwerte des Verlaufs (siehe @trend), einer alle 2 s der Aufzeichnung, solange das Signal gut ist, so wie das Programm sie beim Abspielen der Datei mit maximalem Tempo aufzeichnet. Messwerte ohne stabiles Signal, nur mit Gang oder in der Einschwingzeit werden weggelassen; die Amplitude fehlt, wo sie nicht verfügbar ist. Die Statistiken sind die der Verlaufsseite: Mittelwert, Standardabweichung, Minimum und Maximum. #ui[Summarised] nennt den Teil der Aufzeichnung, den sie abdecken, und wie die Verlaufsseite, welcher Anteil davon ein gutes Signal hatte: Die ersten Messwerte kommen, sobald die Analyse genug Ton hat, und mit `--bph guess` lässt eine Schlagzahl, die sich länger als eine Minute ändert, die Messwerte neu beginnen. Eine Größe ohne Messwerte zeigt `no data`, nicht null.

Die Einstellungen von `tg-expert.ini` werden wie im Programm verwendet: Algorithmuskonfiguration, leichter Algorithmus, Einschwingzeit und gespeicherte Uhren. Die Datei wird nicht geändert.

Der Rückgabewert ist 0, wenn die Aufzeichnung analysiert wurde, auch ohne Messwerte; 2 bei ungültigen Optionen oder einer nicht gespeicherten Uhr; 3, wenn die Audiodatei nicht lesbar ist oder eine nicht unterstützte Abtastrate hat; 4, wenn die Sitzungsdatei nicht geschrieben werden kann, schon existiert oder nichts zu speichern ist; 1 bei einem internen Fehler. Meldungen gehen auf die Fehlerausgabe.
