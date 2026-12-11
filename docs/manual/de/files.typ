#import "../lib.typ": *

= Sitzungen und Dateien <files>

== Sitzungen

Eine Sitzung ist eine `.tgj`-Datei mit allem, was an einer Uhr gemessen wurde: den Projektangaben,
der Uhr, ihren Abschnitten und ihren Aufnahmen. Die Titelleiste zeigt den Projektnamen und die
Datei; `*` bedeutet, dass es ungespeicherte Änderungen gibt.

/ Neue Sitzung: beginnt eine leere Sitzung für die in der oberen Leiste gewählte Uhr.
/ Sitzung öffnen…: ersetzt die aktuelle Sitzung durch die einer Datei.
/ Speichern: schreibt die ganze Sitzung in ihre Datei, gleich welcher Reiter angezeigt wird. Beim
  ersten Mal wirkt es wie #ui[Speichern unter…].
/ Speichern unter…: schreibt die Sitzung in eine andere Datei, die dann zur Sitzungsdatei wird.

Das Programm fragt nach ungespeicherten Änderungen, bevor es eine Sitzung schließt oder ersetzt.
Jede Änderung an den Abschnitten, den Aufnahmen oder den Projektangaben zählt. Auch neue Messwerte
zählen, während in einer Sitzung mit Abschnitten, Aufnahmen oder Datei aufgezeichnet wird. Das
Beobachten des pausierten oder beendeten Echtzeit-Reiters zählt nicht.

== Abschnitte und Aufnahmen <runs>

=== Abschnitte

Ein Abschnitt ist eine Zeit der Aufzeichnung. #ui[Aufzeichnen] beginnt ihn und #ui[Beenden] beendet
ihn. #ui[Pause], auf derselben Schaltfläche wie #ui[Aufzeichnen], unterbricht ihn, ohne ihn zu
beenden. Der Titel des Echtzeit-Reiters zeigt den Zustand: #ui[Echtzeit ● Abschnitt 2] während der
Aufzeichnung, #ui[Echtzeit ❚❚ Abschnitt 2] in der Pause und #ui[Echtzeit ■ beendet], wenn kein
Abschnitt offen ist.

- *Beginn.* Das Programm und #ui[Neue Sitzung] beginnen von selbst mit der Aufzeichnung von
  Abschnitt 1. Eine geöffnete Sitzung ist beendet.
- *#ui[Pause]* lässt den Abschnitt offen, erfasst aber keine Messwerte: für einen Anruf, zum Öffnen
  des Gehäuses oder zum Verschieben des Halters. #ui[Aufzeichnen] setzt danach denselben Abschnitt
  mit demselben Verlauf fort, nach der Stabilisierungszeit (siehe @settling), da die Uhr bewegt
  worden sein kann. Der Verlauf zeigt die Pause als Lücke.
- *#ui[Beenden]* beendet den Abschnitt und legt ihn in einen eigenen Reiter, #ui[Abschnitt 1],
  #ui[Abschnitt 2]…, mit seinem Verlauf, seinen Korrelationen und dem Echtzeit-Reiter, wie er am
  Ende war.
- *#ui[Aufzeichnen]* nach #ui[Beenden] beginnt einen neuen Abschnitt mit leerem Verlauf. Abschnitte
  sind getrennte Messungen und werden nie zusammengeführt. Nach einer Unterbrechung von mehr als 10
  Minuten nennt ein Hinweis ihre Dauer.
- *In der Pause und nach dem Beenden* analysiert der Echtzeit-Reiter weiter den Klang, damit Sie
  Uhr und Mikrofon ausrichten können, aber es wird nichts aufgezeichnet, und Sie können keine
  Aufnahmen machen.

Ein beendeter Abschnitt lässt sich löschen und im Feld #ui[Aktueller Abschnitt] benennen, wie in
#ui[Abschnitt 2 nach dem Regulieren]. Seine Lage lässt sich nicht ändern, da ein Abschnitt in
mehreren gemessen werden kann; sein Verlauf zeigt sie.

=== Aufnahmen

Eine Aufnahme behält einen Moment: Messwerte, Gangdiagramm und Signalformen. Sie beendet die
Aufzeichnung nicht.

#note[Eine Aufnahme hat keinen Verlauf. Der Verlauf gehört zum Abschnitt. Um ihn zu behalten,
speichern Sie die Sitzung.]

Aufnahmen werden innerhalb ihres Abschnitts nummeriert: #ui[2.1] und #ui[2.2] sind die erste und
die zweite Aufnahme von Abschnitt 2. Ist eine Lage gesetzt, folgt sie, wie in #ui[2.3 (DU)], und ein
Name steht nach der Nummer: #ui[2.3 nach dem Regulieren (DU)].

=== Reihenfolge der Reiter

Nach #ui[Echtzeit] kommen die Aufnahmen des laufenden Abschnitts, dann der neueste Abschnitt mit
seinen Aufnahmen, dann der vorherige und so weiter. Die neueste Aufnahme jedes Abschnitts kommt
zuerst. Aufnahme-Reiter zeigen eine Kamera, und ihr Tooltip nennt den Abschnitt.

#shot("tabs.png", [Eine beendete Sitzung mit zwei Abschnitten. Gewählt ist der Reiter der
ersten Aufnahme von Abschnitt 2.], width: 100%)

== Abschnitte und Aufnahmen löschen <delete>

Es gibt drei Wege, die alle dasselbe tun:

- das × auf dem Reiter;
- die Löschen-Schaltfläche neben dem Feld #ui[Aktueller Abschnitt] oder #ui[Aktuelle Aufnahme];
- #ui[Abschnitt oder Aufnahme löschen…] im Menü #ui[Bearbeiten].

#note[Ein Reiter wird nie nur geschlossen: Das Schließen löscht seinen Abschnitt oder seine Aufnahme
aus der Sitzung. Das Programm fragt vorher.]

- Beim Löschen einer Aufnahme bleiben ihr Abschnitt und die anderen Aufnahmen erhalten.
- Beim Löschen eines Abschnitts werden auch seine Aufnahmen gelöscht. Die Frage nennt ihre Anzahl.
- Der laufende Abschnitt lässt sich nicht löschen. Drücken Sie zuerst #ui[Beenden].
- Nichts wird neu nummeriert, und die Nummer eines gelöschten Abschnitts wird in der Sitzung nicht
  erneut vergeben.
- Die Datei ändert sich erst mit dem nächsten #ui[Speichern]. Bis dahin bringt erneutes Öffnen der
  Datei zurück, was aus ihr gelöscht wurde.

== Abschnitte zusammenführen <combine>

Wenn eine Lage einer Messung missglückt ist, messen Sie nur diese Lage in einem eigenen
Abschnitt neu und fügen ihn dem ersten hinzu, statt alle zu wiederholen. Wählen Sie
#ui[Bearbeiten] → #ui[Abschnitte zusammenführen…], bei zwei oder mehr geschlossenen
Abschnitten, und wählen Sie, welcher #ui[Zuerst] und welcher #ui[Danach] kommt. Der
angezeigte Abschnitt wird nach dem vor ihm aufgezeichneten vorgeschlagen.

- Die Messwerte des zweiten Abschnitts kommen mit ihren Lagen direkt nach denen des
  ersten, in einen einzigen Abschnitt mit der Nummer und dem Namen des ersten. Die
  Lagenbewertung (siehe @positional) hat dann die Lagen beider.
- Eine Marke mit dem Titel des zweiten Abschnitts zeigt, wo er im Verlauf beginnt
  (siehe @marks). Seine eigenen Marken gehen mit seinen Messwerten.
- Der Echtzeit-Reiter des zusammengeführten Abschnitts ist der des zweiten, wo er
  endete. Die Notizen beider bleiben erhalten, und die Aufnahmen des zweiten gehen an
  den zusammengeführten Abschnitt, nach denen des ersten nummeriert.
- Wurde der zweite mit einem anderen Hebungswinkel gemessen, werden seine Amplituden mit
  dem des ersten neu berechnet. Abschnitte mit verschiedenen Schlagzahlen lassen sich
  nicht zusammenführen.
- Die beiden Abschnitte werden durch den zusammengeführten ersetzt. Die Sitzungsdatei
  ändert sich erst beim Speichern.

#note[Alle Messwerte einer Lage in beiden Abschnitten zählen für sie. Um die missglückte
Lage wegzulassen, löschen Sie vor dem Zusammenführen ihren Zeitraum im Verlauf des ersten
Abschnitts (siehe @delete-range).]

== Speichern

#ui[Speichern] schreibt die Abschnitte, die Aufnahmen und den laufenden Abschnitt mit seinem Verlauf
bis zu diesem Moment. Sie können beliebig oft speichern: Der laufende Abschnitt wird nicht
verdoppelt. Während der Kalibrierung wird der Echtzeit-Reiter nicht gespeichert.

Der vorgeschlagene Dateiname ist `JJJJ-MM-TT Projektname.tgj` mit dem heutigen Datum, oder der Name
der Uhr, wenn es keinen Projektnamen gibt. Zeichen, die in Dateinamen nicht erlaubt sind, werden zu
`_`.

Schlägt das Speichern fehl, bleibt die vorherige Datei, wie sie war, und die Sitzung behält ihre
ungespeicherten Änderungen.

== Automatisches Sichern <autosave>

Solange die Sitzung ungespeicherte Änderungen hat oder einen Abschnitt aufzeichnet,
bevor sie eine Datei hat, sichert das Programm sie alle 2 Minuten in einer Wiederherstellungsdatei, `tg-expert-recovery.tgj`, im
Einstellungsordner. Die eigene Datei der Sitzung bleibt unverändert, und die
Änderungen bleiben ungespeichert.

#ui[Speichern], #ui[Neue Sitzung], #ui[Sitzung öffnen…] und das Beenden des
Programms löschen die Wiederherstellungsdatei. Ist sie beim nächsten Start noch
da, wurde das Programm nicht normal beendet: Es ist abgestürzt, der Strom ist
ausgefallen oder das System wurde heruntergefahren. Das Programm bietet dann die
Sitzung an:

/ Wiederherstellen: die Sitzung wie bei der letzten automatischen Sicherung, mit
  ihrer Datei, falls sie eine hatte, und mit ungespeicherten Änderungen. Speichern
  Sie sie, um sie zu behalten.
/ Löschen: Die Wiederherstellungsdatei wird gelöscht, und diese Änderungen gehen
  verloren.

Wird die Frage ohne Antwort geschlossen, bleibt die Wiederherstellungsdatei
erhalten, und die Frage kommt beim nächsten Start wieder. Es gehen höchstens die
letzten 2 Minuten der Messung verloren.

== Öffnen

- #ui[Sitzung öffnen…] im Menü #ui[Datei].
- #ui[Zuletzt verwendet] im Menü #ui[Datei]: die letzten 4 geöffneten oder gespeicherten Sitzungen,
  die neueste zuerst. Der Tooltip zeigt den ganzen Pfad. Eine Datei, die nicht gefunden wird, bleibt
  in der Liste, da sie auf einem nicht angeschlossenen Laufwerk liegen kann.
- Doppelklick auf eine `.tgj`-Datei, auf Systemen, in denen der Dateityp registriert ist. Das
  Windows-Installationsprogramm und `make install` tun dies.
- Eine Datei auf der Kommandozeile angeben: `tg-expert datei.tgj`. Geben Sie mehrere an, wird nur die
  erste geöffnet.

Jeder Abschnitt und jede Aufnahme öffnet sich in einem eigenen Reiter, und die Sitzung ist beendet.
Sie können sie umbenennen und löschen, aber ihre Lage nicht ändern.

=== Eine Sitzung fortsetzen

Drücken Sie #ui[Aufzeichnen]. Ein neuer Abschnitt mit der nächsten Nummer beginnt; ein gespeicherter
Abschnitt lässt sich nicht fortsetzen. Das nächste #ui[Speichern] behält alles aus der Datei und fügt
den neuen Abschnitt und seine Aufnahmen hinzu.

Das Öffnen einer Sitzung ändert weder die Uhr noch die Schlagzahl, den Hebungswinkel oder den Wert cal
in der oberen Leiste. Ein Hinweis sagt Ihnen, ob die Uhr der Sitzung unter Ihren gespeicherten Uhren
ist und dieselben Einstellungen hat. #ui[Diese Uhr verwenden] wählt sie, um weiterzumessen.

== Die Uhr einer Sitzung

Die Uhr einer Sitzung ist die in der oberen Leiste gewählte. Wählen Sie eine andere, wenn die Sitzung
bereits Aufnahmen oder eine Datei hat, fragt das Programm, ob für sie eine #ui[Neue Sitzung] begonnen
oder diese Sitzung mit ihr verknüpft werden soll (#ui[Verknüpfen]). In beiden Fällen behalten die
Aufnahmen ihren Namen, ihre Schlagzahl und ihren Hebungswinkel.

== Uhr oder Hebungswinkel korrigieren <lift-angle-correction>

Wenn Sie mit der falschen Uhr oder einem falschen Hebungswinkel gemessen haben, müssen Sie nicht neu
messen:

+ Wählen Sie den Reiter des Abschnitts oder der Aufnahme.
+ Wählen Sie #ui[Uhr oder Hebungswinkel korrigieren…] im Menü #ui[Bearbeiten].
+ Wählen Sie die richtige gespeicherte Uhr, oder #ui[(nur Hebungswinkel)] und geben Sie den
  Hebungswinkel ein.
+ Wurden andere Abschnitte und Aufnahmen mit demselben Hebungswinkel gemessen, wählen Sie, ob nur diese
  Messung oder alle korrigiert werden.
+ Haben Sie eine Uhr gewählt, lassen Sie #ui[Auch zur Uhr der Sitzung machen] markiert, um sie in den
  Projektangaben und im Bericht zu verwenden.
+ Drücken Sie #ui[Anwenden] und speichern Sie dann die Sitzung.

Was sich ändert:

- Die Amplituden werden exakt neu berechnet, auch im Verlauf, für jede Lage und für Tick und Tack.
  Gangabweichung und Abfallfehler hängen nicht vom Hebungswinkel ab.
- Eine Amplitude außerhalb des zulässigen Bereichs, vom eingestellten Minimum bis 360°, ist danach nicht
  mehr verfügbar. Beim Messen verworfene Amplituden lassen sich nicht zurückgewinnen.
- Eine Zeile in den Notizen hält die Korrektur fest.

#note[Die Schlagzahl lässt sich nicht korrigieren: Messen Sie neu. Deshalb können Sie nur eine Uhr mit
der Schlagzahl der Messung oder mit #ui[auto] wählen, und Messungen mit einer anderen Schlagzahl
bleiben, wie sie sind.]

Um den laufenden Abschnitt zu korrigieren, ändern Sie den Hebungswinkel in der oberen Leiste. Sein
Verlauf beginnt dann von vorn.

== Bericht (PDF) <report>

#ui[Bericht exportieren…] im Menü #ui[Datei] (Strg+P) schreibt einen PDF-Bericht der Sitzung auf
A4-Seiten. Der Bericht ist kein Konformitätszertifikat nach irgendeiner Norm.

#shot("pdf-export.png", [Beispiel der ersten Seite eines exportierten PDF-Berichts.],
width: 70%)

=== Den Inhalt wählen

Oben wird die Art des Berichts gewählt:

- #ui[Kompakt]: nur die erste Seite, mit dem Projekt, den Notizen, der Tabelle der
  Abschnitte, der Lagenbewertung und dem Vergleich.
- #ui[Vollständig]: die erste Seite, dann jeder Abschnitt mit seinem Verlauf, seinem
  Endstand und seinen Aufnahmen. So öffnet sich der Dialog.
- #ui[Benutzerdefiniert]: wird von selbst gewählt, sobald ein Kästchen darunter geändert wird.

#ui[Briefkopf der Werkstatt] bringt Ihre Werkstatt in den Bericht (siehe @letterhead). Es ist
gewählt, wenn der Briefkopf verwendet wird, und keine Art von Bericht ändert es.

Der Bereich #ui[Erste Seite] wählt, was die erste Seite zeigt:

#table(columns: (34%, 66%),
  table.header([Option], [Was sie enthält]),
  [#ui[Eigentümer aufnehmen]], [Der Name des Eigentümers in den Projektangaben, der sonst weggelassen wird. Keine Art von Bericht ändert ihn.],
  [#ui[Notizen des Projekts]], [Die allgemeinen Notizen des Projekts.],
  [#ui[Tabelle der Abschnitte]], [Eine Übersicht über jeden Abschnitt und seine Aufnahmen.],
  [#ui[Lagenbewertung]], [Für jeden Abschnitt, der lange genug in zwei oder mehr Lagen gemessen wurde (siehe @positional).],
  [#ui[Vergleich zweier Abschnitte]], [Die Abschnitte #ui[Vorher] und #ui[Nachher] nebeneinander (siehe @compare). Sie werden unter den unter #ui[Abschnitte] gewählten Abschnitten gewählt, und derselbe Abschnitt kann nicht auf beiden Seiten stehen. Ist #ui[Abschnitte vergleichen] offen, werden dessen Abschnitte gewählt, sonst die letzten zwei. Der Vergleich wird nicht geteilt: passt er nicht auf die erste Seite, beginnt er auf der nächsten.],
)

Der Bereich #ui[Abschnitte] listet die Abschnitte in der Reihenfolge der Aufzeichnung
mit ihrer Dauer auf, einschließlich des laufenden. Wird ein Abschnitt abgewählt,
fehlt er im Bericht, auch auf der ersten Seite. Unter jedem Abschnitt die Teile mit
eigenen Seiten:

#table(columns: (34%, 66%),
  table.header([Option], [Was sie enthält]),
  [#ui[Verlauf]], [Die Statistik, die Diagramme von Gangabweichung, Amplitude und Abfallfehler und die Korrelationen, über den ganzen Abschnitt.],
  [#ui[Endstand]], [Der Echtzeit-Reiter, wie er am Ende des Abschnitts oder beim Speichern der Sitzung war. Für den laufenden Abschnitt heißt er #ui[Stand beim Export].],
  [#ui[Aufnahmen]], [Ein Menü mit #ui[Alle wählen], #ui[Alle abwählen] und einem Kästchen für jede Aufnahme des Abschnitts, das bei vielen Aufnahmen rollt; die Schaltfläche zeigt, wie viele gewählt sind.],
  [#ui[Aktueller Stand]], [Der Echtzeit-Reiter im Moment des Exports. Standardmäßig nicht gewählt; ohne gültige Messung oder während der Kalibrierung nicht verfügbar.],
  [#ui[Weitere Aufnahmen (ältere Dateien)]], [Aufnahmen aus Dateien, die vor Einführung der Abschnitte gespeichert wurden, sofern vorhanden.],
)

Unten #ui[Farbe] oder #ui[Schwarzweiß] (Diagramme in Schwarz und Grau, zum Drucken)
und die Zahl der Seiten, die der Bericht haben wird.

#shot("report-dialog.png", [Der Dialog zur Wahl des Berichtsinhalts.], width: 55%)

=== Aufbau

+ *Erste Seite:* die Karte der Werkstatt (mit Briefkopf), die Projektangaben, die allgemeinen
  Notizen und die Tabelle der Abschnitte. Für jeden
  Abschnitt, der lange genug in zwei oder mehr Lagen gemessen wurde, auch seine Lagenbewertung (siehe
  @positional).
+ *Jeder Abschnitt*, in der Reihenfolge der Aufzeichnung und ab einer neuen Seite: seine Angaben, seine
  Notizen und sein Verlauf, dann sein Endstand und seine Aufnahmen, jeweils auf einer eigenen Seite.
+ *Am Ende:* der aktuelle Stand und die weiteren Aufnahmen.

Jede Messung wird mit ihrer eigenen Schlagzahl, ihrem Hebungswinkel und ihrem Wert cal gezeigt. Die
Daten werden beim Drücken von #ui[Exportieren] übernommen; der Bericht zeigt also einen einzigen
Moment, auch wenn die Messung weiterläuft. Der Export ändert nie die Sitzung.

=== Briefkopf der Werkstatt <letterhead>

#ui[Briefkopf des Berichts…] im Menü #ui[Einstellungen] legt die Angaben Ihrer Werkstatt für
den Bericht fest:

- *Auf jeder Seite* zeigt die Kopfzeile Ihr Logo und Ihre Firma statt des Symbols und des Namens
  des Programms. Die Fußzeile nennt weiterhin tg-expert als Programm, mit dem der Bericht erstellt
  wurde.
- *Auf der ersten Seite* zeigt eine Karte wie eine Visitenkarte das Logo, die Firma, den Namen des
  Uhrmachers, die Adresse, das Telefon, die E-Mail und die Steuernummer.

Wählen Sie #ui[Briefkopf meiner Werkstatt verwenden], um die Angaben zu bearbeiten und zu
verwenden. Abgewählt hat der Bericht wieder die Kopfzeile des Programms; die Angaben bleiben
ausgegraut für das nächste Mal erhalten.

#shot("report-letterhead.png", [Die Angaben der Werkstatt für den Bericht.], width: 55%)

Füllen Sie nur aus, was erscheinen soll: Leere Felder werden weggelassen. Das Logo kann ein PNG-,
JPEG- oder SVG-Bild sein, auch im Querformat. #ui[Auswählen…] speichert eine Kopie bei den
Einstellungen, das Original kann danach also verschoben oder gelöscht werden; #ui[Entfernen]
nimmt es heraus. Erst #ui[Anwenden] ändert etwas.

Der Briefkopf gehört Ihnen, nicht einer Sitzung: Er ist in jedem Bericht derselbe und wird nicht in
den Sitzungsdateien gespeichert. Ein Schwarzweiß-Bericht zeigt das Logo in Grautönen. Um einen
Bericht ohne ihn zu exportieren, wählen Sie #ui[Briefkopf der Werkstatt] im Exportdialog ab.

=== Notizen formatieren <report-notes>

Der Bericht versteht in den Notizen diesen Teil von Markdown:

#table(columns: (46%, 54%),
  table.header([Was Sie eingeben], [Was Sie erhalten]),
  [Eine Leerzeile], [Einen neuen Absatz. Ein einfacher Zeilenumbruch bleibt erhalten.],
  [`#`, `##` oder `###` am Zeilenanfang], [Eine Überschrift.],
  [`**fett**`], [Fetten Text.],
  [`*kursiv*` oder `_kursiv_`], [Kursiven Text.],
  [`-`, `*`, `+` oder `1.` und ein Leerzeichen am Zeilenanfang], [Eine Liste.],
)

Alles andere wird so gezeigt, wie Sie es eingegeben haben.

== Was eine Datei enthält

Für jeden Abschnitt und jede Aufnahme:

- Nummer, Name und Notizen, bei einer Aufnahme auch die Lage;
- den Zeitpunkt der Aufnahme oder Beginn und Ende des Abschnitts;
- Gangabweichung, Amplitude, Abfallfehler, Schlagzahl, Hebungswinkel und Wert cal;
- das Gangdiagramm mit Zoom und Verschiebung und die gemittelten Signalformen;
- bei einem Abschnitt seine Statistik und seinen Verlauf.

Die Datei enthält auch die Projektangaben und die allgemeinen Notizen. Den Ton enthält sie nicht.

== Kompatibilität mit anderen Versionen

*Ältere Dateien öffnen.* Mit Tg, tg-timer und älteren Versionen von tg-expert gespeicherte Dateien
lassen sich in tg-expert öffnen. Einiges kann fehlen oder anders sein:

- sie haben keine Projektangaben und möglicherweise kein Datum;
- Aufnahmen ohne Abschnitt behalten ihren Namen und stehen am Ende der Reiter;
- mit Verlauf gespeicherte Aufnahmen behalten ihn; ohne ihn zeigt die Seite #ui[Verlauf] eine
  Meldung;
- jeder #ui[Stand beim Speichern] öffnet sich als Abschnitt;
- ohne Nummer gespeicherte Aufnahmen eines Abschnitts werden in der Reihenfolge nummeriert, in der sie
  gemacht wurden.

*Neue Dateien in älteren Programmen öffnen.* Ältere Programme zeigen einen Abschnitt als weitere
Aufnahme und übergehen, was sie nicht kennen.

#note[Speichert ein älteres Programm die Datei erneut, können die Projektangaben, die Notizen und der
Verlauf verloren gehen. Arbeiten Sie mit einer Kopie.]

Die Uhr wird als Text in der Datei gespeichert. Das Öffnen einer Datei fügt nie eine gespeicherte Uhr
hinzu und ändert keine.
