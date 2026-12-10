#import "../lib.typ": *

= Audio einrichten <audio-setup>

Beim Start öffnet tg-expert das Standardeingabegerät des Standard-Audiosystems. Lässt sich
kein Eingang öffnen, erscheint die Meldung #ui[Es konnte kein Audioeingang geöffnet
werden.] mit einer Schaltfläche zu den Audioeinstellungen.

== Der Dialog Audioeinstellungen

Öffnen Sie ihn mit #ui[Audioeinstellungen…] im Menü #ui[Einstellungen], oder klicken Sie
auf die Audio-Schaltfläche in der oberen Leiste, die den verwendeten Eingang zeigt.

#shot("audio-settings.png", [Der Dialog Audioeinstellungen. Die Zeile nahe dem unteren Rand
zeigt den verwendeten Eingang.], width: 55%)

/ Audiosystem: das Soundsystem für die Aufzeichnung und das Live-Abhören. Unter Windows sind
  das MME, DirectSound, WASAPI und WDM-KS. Unter Linux ALSA und, falls es läuft, JACK. Beim
  Wechsel des Audiosystems werden dessen Standardeingang und Standardrate gewählt. Auch die
  Liste der Ausgabegeräte folgt diesem System.
/ Eingabegerät: das Mikrofon oder der Line-Eingang, von dem aufgezeichnet wird.
/ Ausgabegerät: das Gerät für das Live-Abhören. Es werden nur Geräte des gewählten
  Audiosystems aufgelistet.
/ Abtastrate: die Rate, mit der der Eingang aufgezeichnet wird. Aufgelistet werden nur die
  Raten, die das Gerät akzeptiert, aus 22.05, 32, 44.1 und 48 kHz. 44.1 kHz ist ein guter
  Standardwert. Eine höhere Rate ist nicht immer besser, besonders bei einem rauschenden
  Mikrofon: Verwenden Sie die niedrigste, die einen stabilen Messwert liefert.
/ Eingangspegel: die Spitzen des eingehenden Signals in dBFS, bei geöffnetem Dialog
  aktualisiert. Der Balken springt mit jedem Tick hoch und fällt schnell zurück. Eine
  Marke bleibt einen Moment an der höchsten Spitze und sinkt dann langsam, wie der
  Spitzenzeiger eines Pegelmessers; die Zahl neben dem Balken ist diese Marke. #ui[CLIP] leuchtet einige
  Sekunden, wenn ein Sample den Vollausschlag erreicht. Darunter die höchste Spitze und
  die übersteuerten Samples der letzten 5 Sekunden.
/ Eingangspegel des Systems: die Eingangslautstärke des Mikrofons in den
  Soundeinstellungen des Systems, die diese Einstellung ebenfalls ändert, auch für andere
  Programme. #ui[Einstellen] verstellt sie selbst (siehe unten). Unter Linux braucht es eine
  Version mit PulseAudio, das auch PipeWire bereitstellt. Wird der Eingang im System nicht
  gefunden, sagt der Dialog es, und der Pegel wird in den Einstellungen des Systems gesetzt.

Änderungen wirken sofort und gelten auch beim nächsten Start.

#note[Ein Wechsel des Eingangs oder der Abtastrate startet die Messung neu, und der Verlauf
beginnt von vorn.]

Die Eingangseinstellungen lassen sich nur im Echtzeit-Reiter ändern, und während der
Kalibrierung lässt sich nichts ändern. Der Dialog weist in diesen Fällen darauf hin.

== Den Eingangspegel prüfen

Halten Sie die Uhr an das Mikrofon und beobachten Sie die Anzeige. Am besten liegen die
Spitzen der Ticks zwischen −18 und −12 dBFS. Das lässt Spielraum: Die Spitzen einer Uhr
ändern sich von Lage zu Lage um mehrere dB, sind bei vollem Aufzug stärker, und ein Stoß an
den Halter kommt hinzu, während Übersteuerung die Form der Ticks verdirbt. Ein etwas
niedrigerer Pegel kostet wenig. Der Balken wird über −12 dBFS gelb, wo wenig Spielraum
bleibt, und über −6 dBFS rot, wo eine lautere Lage übersteuern kann.

- Bewegt sie sich kaum, ist das falsche Gerät gewählt oder der Pegel zu niedrig. Erhöhen
  Sie den #ui[Eingangspegel des Systems].
- Leuchtet #ui[CLIP], werden die Spitzen der Ticks abgeschnitten, und die Messung kann
  fehlschlagen. Senken Sie den Pegel.
- Beim Klopfen auf das Mikrofon sollte die Anzeige ausschlagen. Tut sie das nicht, hört das
  Programm ein anderes Gerät ab.

#ui[Einstellen] übernimmt das: Mit der Uhr in Ruhe auf dem Mikrofon bringt es die Spitzen
auf −12 dBFS und nicht höher. Es beginnt immer bei 50 %, gleich wo der Pegel stand, und misst
die Spitzen jeweils anderthalb Sekunden lang. Der Pegel des Systems ist nicht in Dezibel,
und jedes System hat seine eigene Kurve, daher setzt es nichts über sie voraus: Jeder
Schritt halbiert den Bereich zwischen dem höchsten Pegel unter −12 dBFS und dem niedrigsten
darüber, und es endet, wenn beide 2 % auseinanderliegen, mit dem unteren. So landen dieselbe
Uhr und dasselbe Mikrofon beim selben Pegel. Jeder Schritt zeigt, was er gemessen hat und
was er als Nächstes versucht; es sind sechs oder sieben, etwa fünfzehn Sekunden. Am Ende
meldet es das Ergebnis: eingestellt, oder dass der Pegel am Anschlag ist und das Mikrofon
näher oder weiter weg muss. Stellen Sie in der Lage ein, in der die Ticks am lautesten
klingen, damit die anderen darunter bleiben. #ui[Beenden] hält es
an, wo es ist. Der Pegel ist der des Eingangs im System, also gilt er auch für andere
Programme.

Das Uhrsymbol in der Ergebnistabelle zeigt, ob das Programm einen Schlag erkennt (siehe
@main-window).

#note(color: orange)[Kalibrieren Sie die Soundkarte, bevor Sie der Gangabweichung vertrauen,
und erneut nach einem Wechsel des Audioeingangs oder der Abtastrate (siehe @calibration).]
