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
/ Eingangspegel: eine Anzeige für den Pegel des eingehenden Signals in dBFS, die bei
  geöffnetem Dialog aktualisiert wird.

Änderungen wirken sofort und gelten auch beim nächsten Start.

#note[Ein Wechsel des Eingangs oder der Abtastrate startet die Messung neu, und der Verlauf
beginnt von vorn.]

Die Eingangseinstellungen lassen sich nur im Echtzeit-Reiter ändern, und während der
Kalibrierung lässt sich nichts ändern. Der Dialog weist in diesen Fällen darauf hin.

== Den Eingangspegel prüfen

Halten Sie die Uhr an das Mikrofon und beobachten Sie die Anzeige.

- Bewegt sie sich kaum, ist das falsche Gerät gewählt oder die Verstärkung zu niedrig.
  Erhöhen Sie die Mikrofonverstärkung in den Soundeinstellungen des Betriebssystems.
- Bleibt sie nahe 0 dBFS, ist der Eingang übersteuert. Verringern Sie die Verstärkung.
- Beim Klopfen auf das Mikrofon sollte die Anzeige ausschlagen. Tut sie das nicht, hört das
  Programm ein anderes Gerät ab.

Das Uhrsymbol in der Ergebnistabelle zeigt, ob das Programm einen Schlag erkennt (siehe
@main-window).

#note(color: orange)[Kalibrieren Sie die Soundkarte, bevor Sie der Gangabweichung vertrauen,
und erneut nach einem Wechsel des Audioeingangs oder der Abtastrate (siehe @calibration).]
