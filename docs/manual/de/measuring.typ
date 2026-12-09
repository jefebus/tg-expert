#import "../lib.typ": *
#import "../diagrams.typ": position

= Eine Uhr messen <measuring>

== Abschnitte, Aufnahmen, Sitzungen und Verlauf <concepts>

Vier Wörter kommen im ganzen Handbuch vor:

/ Abschnitt: eine Zeit der Aufzeichnung. Er beginnt mit #ui[Aufzeichnen] und endet mit
  #ui[Beenden]; #ui[Pause] unterbricht ihn, ohne ihn zu beenden.
/ Verlauf: die Messwerte eines Abschnitts über die Zeit: Gangabweichung, Amplitude und
  Abfallfehler. Er gehört zum Abschnitt.
/ Aufnahme: ein Moment eines Abschnitts: seine Ergebnistabelle, sein Gangdiagramm und seine
  Signalformen. Sie hat keinen Verlauf.
/ Sitzung: alles, was an einer Uhr gemessen wurde, mit allen Abschnitten und Aufnahmen. Sie wird
  als eine `.tgj`-Datei gespeichert.

Die Einzelheiten stehen in @runs.

== Schlagzahl und Hebungswinkel einstellen

+ Schlagen Sie die Schlagzahl und den Hebungswinkel des Werks nach. Werkdatenblätter und
  uhrmacherische Nachschlagewerke nennen beide.
+ Stellen Sie #ui[BEAT] auf die Schlagzahl. Wenn Sie sie nicht kennen, wählen Sie
  #ui[auto]. Das funktioniert bei den meisten Uhren, kann bei schwachem Signal aber falsch
  sein.
+ Stellen Sie #ui[L.A.] auf den Hebungswinkel. Viele gängige Werke haben 50° bis 53°. Wenn Sie
  ihn nicht kennen, ist der Standardwert von 52° vernünftig, die Amplitude ist dann aber nur
  eine Näherung.

#note[Eine Änderung der Schlagzahl, des Hebungswinkels oder des Werts cal lässt den Verlauf des
laufenden Abschnitts von vorn beginnen.]

== Gespeicherte Uhren

Stellen Sie für eine Uhr, die Sie oft messen, Schlagzahl und Hebungswinkel ein, drücken Sie die
Speichern-Schaltfläche neben der Uhrenliste und geben Sie ihr einen Namen. Wird die Uhr später
gewählt, stellt das beide Werte ein. Die Löschen-Schaltfläche entfernt die gewählte Uhr aus der
Liste.

== Lagen

Eine Uhr geht in verschiedenen Lagen unterschiedlich, weil die Schwerkraft unterschiedlich auf
die Unruh wirkt. Zeitwaagen verwenden diese Standardlagen:

#table(
  columns: (1fr,) * 6,
  align: center + horizon,
  table.header([DU], [DD], [CU], [CD], [CL], [CR]),
  position("DU"),
  position("DD"),
  position("CU"),
  position("CD"),
  position("CL"),
  position("CR"),
  [Zifferblatt oben],
  [Zifferblatt unten],
  [Krone oben],
  [Krone unten],
  [Krone links],
  [Krone rechts],
)

Bei DU und DD liegt die Uhr flach. In den übrigen Lagen steht sie senkrecht, von vorn
gesehen, und die Krone (orange) zeigt nach oben, unten, links oder rechts.

Wählen Sie die neue Lage in der oberen Leiste, *bevor* Sie die Uhr drehen. Die Lage wird mit den
Messwerten und den Aufnahmen aufgezeichnet. Prüfen Sie dann das Signal und warten Sie etwa eine
Minute, damit sich die Messwerte stabilisieren.

== Aufnahmen machen

#ui[Messung festhalten] (Strg+Leertaste) behält die aktuelle Messung in einem neuen Reiter. Sein
Titel enthält die Nummer des Abschnitts, die Nummer der Aufnahme und die Lage: #ui[2.3 (DU)] ist
die dritte Aufnahme von Abschnitt 2, Zifferblatt oben.

In einem Aufnahme-Reiter können Sie:

- im Feld #ui[Aktuelle Aufnahme] einen Namen hinzufügen, der nach der Nummer steht;
- die Lage in der oberen Leiste ändern, bis die Sitzung gespeichert und wieder geöffnet wird;
- die Aufnahme mit dem × im Titel des Reiters löschen.

#note[Das × schließt den Reiter nicht nur: Es löscht die Aufnahme aus der Sitzung. Das Programm
fragt vorher (siehe @delete).]

== Eine typische Sitzung

+ Wählen Sie Zifferblatt oben, legen Sie die Uhr hin und warten Sie, bis sich die Messwerte
  stabilisiert haben.
+ Machen Sie eine Aufnahme.
+ Wählen Sie die nächste Lage, drehen Sie die Uhr, warten Sie und machen Sie eine weitere
  Aufnahme.
+ Wiederholen Sie das für die anderen Lagen.
+ Speichern Sie die Sitzung. Eine Datei enthält alle Aufnahmen (siehe @files).

#ui[Geführte Messung…] im Menü #ui[Werkzeuge] führt Sie durch die Lagen und misst für jede die
Zeit (siehe @guided).
