#import "../lib.typ": *

= Fehlersuche <troubleshooting>

== Kein Eingang

*Beim Start erscheint die Meldung "Es konnte kein Audioeingang geöffnet werden."*

- Öffnen Sie die Audioeinstellungen und wählen Sie ein anderes Audiosystem oder Eingabegerät.
- Prüfen Sie, ob das Betriebssystem das Mikrofon erkennt und ob es nicht stummgeschaltet oder deaktiviert ist.
- Prüfen Sie, dass kein anderes Programm den Eingang exklusiv belegt.

*Die Anzeige in den Audioeinstellungen bewegt sich nicht.*

- Das falsche Gerät ist gewählt, oder seine Verstärkung steht auf null. Klopfen Sie auf das Mikrofon und
  prüfen Sie, ob die Anzeige reagiert.

*Windows: Mikrofonzugriff.* Windows 10 und 11 können Desktop-Programmen den Zugriff auf das Mikrofon sperren.
Öffnen Sie *Einstellungen > Datenschutz und Sicherheit > Mikrofon* und schalten Sie sowohl *Mikrofonzugriff*
als auch *Zulassen, dass Desktop-Apps auf Ihr Mikrofon zugreifen* ein. Starten Sie tg-expert danach neu.

*Windows: WDM-KS-Eingänge.* Das Audiosystem WDM-KS listet viele Eingänge auf, von denen sich einige nicht
öffnen lassen oder nur Stille liefern. Schlägt ein Eingang unter WDM-KS fehl, wählen Sie dasselbe Gerät unter
WASAPI oder MME. MME ist die kompatibelste Wahl.

*Windows: "Verbesserungen".* Einige Treiber wenden auf das Mikrofon Rauschunterdrückung oder automatische
Verstärkung an. Schalten Sie sie in den Geräteeigenschaften in den Windows-Soundeinstellungen aus.

*Linux: Gerät belegt.* Läuft JACK oder PipeWire-JACK, können ALSA-Geräte belegt sein. Wählen Sie JACK als
Audiosystem, oder beenden Sie JACK.

*macOS: kein Eingang.* Erlauben Sie den Mikrofonzugriff unter *Systemeinstellungen > Datenschutz & Sicherheit
\> Mikrofon* für tg-expert oder für das Terminal, aus dem es gestartet wurde.

== Falsche Schlagzahl

*Das Uhrsymbol zeigt "!", BEAT zeigt einen mit \~ markierten Wert, oder die Gangabweichung ist absurd
(Hunderte von s/t).*

- Mit #ui[Schätzung] kann das Programm bei schwachem Signal auf eine falsche Schlagzahl einrasten. Stellen Sie
  sie von Hand ein, wenn Sie sie kennen.
- Haben Sie die Schlagzahl von Hand eingestellt, vergleichen Sie sie mit den Werkdaten. 21600 und 28800 bph
  sind die häufigsten Werte. Ein Werk mit 18000 bph, das auf 21600 eingestellt ist, liegt außerhalb des
  Bereichs, in dem das Programm sucht; es zeigt dann normalerweise *!* und keine Gangabweichung.
- Ein mit \~ markierter Wert ist die Schlagzahl, die das Programm selbst findet. Vergleichen Sie sie mit den
  Werkdaten.

== Instabile Messwerte

*Die Gangabweichung springt, oder die Punkte im Gangdiagramm sind verstreut.*

- Verbessern Sie zuerst das Signal: Bringen Sie das Mikrofon in Kontakt mit dem Gehäuse, verringern Sie die
  Raumgeräusche und passen Sie die Verstärkung an. Siehe @microphone.
- Prüfen Sie die Signalform-Anzeigen. Scharfe, getrennte Klicks bedeuten ein gutes Signal.
- Schalten Sie den leichten Modus aus, falls er eingeschaltet ist (siehe @modes).
- Berühren Sie während der Messung weder die Uhr noch den Tisch.
- Etwas Instabilität liegt an der Uhr selbst. Ein verschlissenes oder verschmutztes Werk schwankt von Schlag zu
  Schlag. Das σ auf der Seite #ui[Verlauf] zeigt, wie stark.

*Die Amplitude fehlt oder ist unplausibel.*

- Prüfen Sie den Hebungswinkel.
- Verbessern Sie den Mikrofonkontakt. Für die Amplitude müssen das erste, schwache Geräusch jedes Schlags (die
  Auslösung) und das letzte, starke (die Sperrung) deutlich sein. Ein schwaches oder verrauschtes Signal kann
  eine stabile Gangabweichung, aber keine zuverlässige Amplitude liefern.

*Die Gangabweichung ist stabil, entspricht aber nicht dem, was die Uhr wirklich vor- oder nachgeht.*

- Kalibrieren Sie die Soundkarte (siehe @calibration), und kalibrieren Sie nach einem Wechsel des Audioeingangs
  oder der Abtastrate erneut.
