#import "../lib.typ": *

= Audiodateien (WAV und FLAC) <recordings>
Eine Tonaufzeichnung einer Uhr als WAV- oder FLAC-Datei kann statt des Mikrofons als Audioeingang dienen. Sie wird genau wie Live-Ton analysiert: Gangdiagramm, Messwerte, Wellenformen und Verlauf funktionieren wie gewohnt, und Abschnitte und Aufnahmen werden ebenso erstellt (siehe @runs). Das ist nützlich, um eine mit einem anderen Gerät gemachte Aufzeichnung zu messen, um Einstellungen des Algorithmus am selben Ton zu vergleichen oder um eine lange Aufzeichnung schnell zu analysieren.

== Eine Audiodatei öffnen
- #ui[Audiodatei öffnen…] im Menü #ui[Datei];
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
Das Öffnen einer Audiodatei beginnt einen neuen Abschnitt am Anfang der Aufzeichnung; ein Abschnitt, der mit dem vorherigen Eingang aufgezeichnet wurde, endet und kommt in seinen Reiter. Die Zeiten im Abschnitt, im Verlauf und im Gangdiagramm sind Zeiten der Aufzeichnung, nicht der Uhr des Computers.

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

Mit #ui[Max. Tempo] wird die Datei so schnell analysiert, wie der Computer kann, meist um ein Vielfaches schneller als in Echtzeit. Jeder Teil des Tons wird genau wie in Echtzeit analysiert, daher sind die Ergebnisse dieselben. Der Bildschirm wird einmal pro Sekunde der Aufzeichnung aktualisiert, daher springen Gangdiagramm und Messwerte von einer Sekunde zur nächsten; der Verlauf erhält trotzdem alle seine Messwerte. Bei maximalem Tempo gibt es kein Abhören. Um eine Datei von der Kommandozeile aus mit maximalem Tempo zu öffnen, fügen Sie `--max-speed` hinzu: `tg-expert --max-speed uhr.flac`. Die Option wirkt nicht, wenn das Programm bereits läuft: Die Datei wird dort geöffnet, mit dem dort gewählten Tempo.

#note[Die Audiodatei wird nicht in der Sitzung gespeichert: Die `.tgj`-Datei enthält nur die Messungen, wie beim Mikrofon.]
