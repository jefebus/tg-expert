#import "../lib.typ": *

= Kalibrierung <calibration>

== Warum

tg-expert misst die Zeitpunkte der Schläge mit dem Takt der Soundkarte. Wie jeder preiswerte
Quarz hat er einen Fehler, der einige zehn Millionstel (parts per million, ppm) betragen kann und
sich leicht mit der Temperatur ändert.

Dieser Fehler geht direkt in RATE ein: 10 ppm sind 0.864 s/d, 50 ppm sind 4.32 s/d. Die
Kalibrierung misst ihn mit einer Quarzuhr. Das Ergebnis ist der *Wert cal* in s/d, mit dem das
Programm alle späteren Messungen korrigiert. Amplitude und Abfallfehler brauchen in der Praxis
keine Kalibrierung.

== Wie

Sie brauchen eine Quarzuhr, die einmal pro Sekunde tickt, zum Beispiel eine analoge
Quarzarmbanduhr mit Sekundenzeiger. Ihre Genauigkeit wird zur Genauigkeit der Kalibrierung,
typischerweise besser als 0.5 s/d.

1. Legen Sie die Quarzuhr ganz nah an das Mikrofon, am besten so, dass sie es berührt.
2. Arbeiten Sie in einem ruhigen Raum. Schalten Sie Lüfter und Lautsprecher in der Nähe aus und
  berühren Sie den Tisch nicht.
3. Wählen Sie #ui[Kalibrierung starten] im Menü #ui[Werkzeuge]. Die rechte Fensterseite zeigt die
  Anleitung.
4. Beobachten Sie den Status in der Ergebnistabelle:
  - *cal (wait)*: Noch wurde kein gleichmäßiger Tick pro Sekunde gefunden. Prüfen Sie den Aufbau.
  - *cal (acq.) NN %*: Ticks werden gesammelt. Berühren Sie nichts.
  - *Vorläufige Schätzung*: erscheint getrennt, sobald genügend gültige Beobachtungen vorliegen.
    Sie ist mit `≈` markiert, kann sich ändern und wird noch nicht angewendet. Die
    gestrichelten Linien des Gangdiagramms folgen ihrer Neigung.
  - *cal (done) ±X.X s/d*: abgeschlossen. Der Wert wird in das Feld #ui[cal] übernommen und
    gespeichert.
  - *cal (fail)*: Das Signal war zu unregelmäßig. Verbessern Sie den Aufbau und beginnen Sie
    erneut.
5. Wenn *done* erscheint, klicken Sie auf die Schaltfläche #ui[Kalibrierung beenden] unter der
  vorläufigen Schätzung oder wählen Sie sie im Menü #ui[Werkzeuge], um zur normalen Messung
  zurückzukehren.

Wenn Sie vor dem Abschluss beenden und eine brauchbare Schätzung vorliegt, fragt tg-expert, ob
sie angewendet werden soll. Stimmen Sie zu, wird sie zum Wert cal. Stimmen Sie nicht zu oder gibt
es keine brauchbare Schätzung, bleibt der bisherige Wert cal erhalten.

Mit den Standardeinstellungen des Algorithmus dauert die Kalibrierung etwa 15 Minuten (900
Ticks). Andere Einstellungen können die Dauer ändern. Wiederholen Sie sie einmal, um das Ergebnis
zu bestätigen. Die beiden Ergebnisse sollten auf wenige Zehntelsekunden pro Tag übereinstimmen.

#shot("calibration.png", [Die laufende Kalibrierung bei 40 %. Das Gangdiagramm
zeigt die Referenzticks, die rechte Seite die Anleitung.])

Das Vorzeichen des cal-Werts ist das der Soundkarte, daher neigen sich die
Referenzticks andersherum. Eine Soundkarte, die nachgeht, hat einen negativen
cal-Wert, und im Gangdiagramm neigen sich die Quarzticks wie bei einer Uhr, die
vorgeht; eine, die vorgeht, hat einen positiven Wert, und die Ticks neigen sich wie
bei einer Uhr, die nachgeht. Das Programm zeigt es unter der Schätzung an.

== Wie lange sie gilt

Der Wert cal gehört zur Soundkarte und ihrem Takt, nicht zur Uhr. Er wird gespeichert und bei
jedem Start verwendet. Kalibrieren Sie erneut:

- wenn Sie den Audioeingang oder die Abtastrate wechseln;
- wenn Sie einen anderen Computer oder eine andere Soundkarte verwenden;
- wenn die Raumtemperatur stark abweicht, da der Quarz mit ihr etwas driftet;
- von Zeit zu Zeit zur Kontrolle. Einmal im Jahr ist eine sinnvolle Gewohnheit.

Wenn Sie den Wert cal von einer früheren Kalibrierung kennen, können Sie ihn im Feld #ui[cal]
eingeben.

Die Einzelheiten des Verfahrens lassen sich anpassen, das ist aber selten nötig (siehe
@calibration-parameters).
