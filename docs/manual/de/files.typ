#import "../lib.typ": *

= Dateien <files>
Messungen werden in Dateien mit der Endung `.tgj` gespeichert.

== Sitzungen
Eine Sitzung ist eine `.tgj`-Datei mit allem, was an einer Uhr gemessen wurde: die Projektangaben, die Uhr, ihre Abschnitte und ihre Aufnahmen (siehe @runs). Die Titelleiste zeigt den Projektnamen und die Datei; `*` bedeutet, dass es ungespeicherte Änderungen gibt.

- #ui[Neue Sitzung] beginnt eine leere Sitzung für die in der oberen Leiste gewählte Uhr.
- #ui[Sitzung öffnen…] ersetzt die aktuelle Sitzung durch die einer Datei.
- #ui[Speichern] schreibt die ganze Sitzung in ihre Datei, gleich welcher Reiter angezeigt wird. Beim ersten Mal wirkt es wie #ui[Speichern unter…].
- #ui[Speichern unter…] schreibt die Sitzung in eine andere Datei, die dann zur Sitzungsdatei wird.

Bevor eine Sitzung mit ungespeicherten Änderungen ersetzt oder das Programm beendet wird, fragt das Programm, ob sie gespeichert werden sollen. Änderungen sind neue Abschnitte und Aufnahmen, umbenannte oder mit einer anderen Lage versehene Aufnahmen, gelöschte Abschnitte und Aufnahmen und die Projektangaben; wird in einer Sitzung mit Abschnitten, Aufnahmen oder Datei aufgezeichnet, auch neue Echtzeit-Messwerte. Das Beobachten des pausierten Echtzeit-Reiters ist keine Änderung.

== Abschnitte und Aufnahmen <runs>
Das Programm zeichnet in *Abschnitten* auf. Ein Abschnitt ist eine Zeit ununterbrochener Aufzeichnung: Er beginnt mit #ui[Aufzeichnen] und endet mit #ui[Pause], beides über die Schaltfläche neben #ui[Messung festhalten]. Der Titel des Echtzeit-Reiters zeigt den Zustand: #ui[Echtzeit ● Abschnitt 2] während der Aufzeichnung, #ui[Echtzeit ❚❚ pausiert] sonst.

- Beim Programmstart und mit #ui[Neue Sitzung] beginnt die Aufzeichnung von Abschnitt 1. Eine geöffnete Sitzung ist pausiert.
- #ui[Pause] beendet den Abschnitt. Er kommt in einen eigenen Reiter, #ui[Abschnitt 1], #ui[Abschnitt 2]…, mit seinen Seiten Verlauf und Korrelationen und dem Echtzeit-Reiter, wie er am Ende war. Seine Messung bleibt, wie sie ist: Er lässt sich keiner anderen Lage zuordnen. Sein Titel enthält keine Lage, da ein Abschnitt in mehreren gemessen werden kann; sein Verlauf zeigt sie. Er kann mit seinen Aufnahmen gelöscht werden (siehe @delete). Im Feld #ui[Aktueller Abschnitt] kann er einen Namen erhalten, der nach seiner Nummer steht: #ui[Abschnitt 2 nach dem Regulieren].
- #ui[Aufzeichnen] beginnt einen neuen Abschnitt. Sein Verlauf beginnt bei null: Abschnitte sind getrennte Messungen und werden nie zusammengeführt, auch wenn sie aufeinander folgen. Nach einer Pause von mehr als 10 Minuten zeigt ein Hinweis ihre Dauer.
- In der Pause analysiert der Echtzeit-Reiter weiter den Klang, um Uhr und Mikrofon auszurichten, aber es wird nichts aufgezeichnet und keine Aufnahme gemacht.

Eine *Aufnahme* hält den Moment fest: Messwerte, Gangdiagramm und Signalformen. Sie unterbricht die Aufzeichnung nicht und hat daher keinen eigenen Verlauf; der Verlauf gehört zu ihrem Abschnitt, den der Tooltip ihres Reiters nennt. Von älteren Versionen mit Verlauf gespeicherte Aufnahmen behalten ihn.

Aufnahmen werden innerhalb ihres Abschnitts nummeriert: #ui[2.1], #ui[2.2]… sind die erste und zweite Aufnahme von Abschnitt 2, gefolgt von der Lage, falls gesetzt, wie in #ui[2.3 (DU)]. Ein im Feld #ui[Aktuelle Aufnahme] eingegebener Name steht nach der Nummer: #ui[2.3 nach dem Regulieren (DU)]. Die Nummer bleibt: Das Löschen einer Aufnahme nummeriert die anderen nicht neu. Aufnahmen aus Dateien älterer Versionen, die keinen Abschnitt haben, behalten ihren Namen.

Die Reiter folgen nach #ui[Echtzeit] in fester Reihenfolge: zuerst die Aufnahmen des laufenden Abschnitts, dann der neueste Abschnitt mit seinen Aufnahmen, dann der vorherige Abschnitt und so weiter. In jeder Gruppe kommt die neueste Aufnahme zuerst. Aufnahme-Reiter zeigen eine Kamera. Aufnahmen aus Dateien älterer Versionen, die keinen Abschnitt haben, stehen am Ende.

Jeder Abschnitt und jede Aufnahme hat eigene Notizen, die auf der Seite #ui[Messung] des Notizbereichs geschrieben werden (siehe @notes-panel). Im Echtzeit-Reiter enthält diese Seite die Notizen des laufenden Abschnitts: Sie gehen bei #ui[Pause] mit dem Abschnitt in seinen Reiter und beim #ui[Speichern] in die Datei.

== Abschnitte und Aufnahmen löschen <delete>
Ein Abschnitt oder eine Aufnahme, die nicht gebraucht wird, lässt sich auf drei Arten aus der Sitzung löschen, die alle dasselbe tun:

- das #ui[✕] auf ihrem Reiter;
- die Löschen-Schaltfläche neben dem Feld #ui[Aktueller Abschnitt] oder #ui[Aktuelle Aufnahme], für den angezeigten Reiter;
- #ui[Abschnitt oder Aufnahme löschen…] im Menü #ui[Datei], für den angezeigten Reiter.

Ein Reiter wird nie nur geschlossen: Das Schließen löscht seinen Abschnitt oder seine Aufnahme. Das gilt für alle Abschnitte und Aufnahmen, auch für die aus einer Datei geöffneten.

- Das Programm fragt vorher, mit dem Titel des Abschnitts oder der Aufnahme. #ui[Abbrechen] lässt alles, wie es war.
- Eine Aufnahme wird allein gelöscht: Die anderen Aufnahmen ihres Abschnitts und der Abschnitt bleiben.
- Ein Abschnitt wird mit den in ihm gemachten Aufnahmen gelöscht; die Frage nennt ihre Anzahl.
- Der laufende Abschnitt lässt sich nicht löschen: Er ist der Echtzeit-Reiter. Klicken Sie zuerst auf #ui[Pause]; dann hat er einen eigenen Reiter. Seine Aufnahmen lassen sich während der Aufzeichnung löschen.
- Nichts wird neu nummeriert: Die anderen Abschnitte und Aufnahmen behalten ihre Nummern, und die Nummer eines gelöschten Abschnitts wird in der Sitzung nicht erneut vergeben.
- Löschen ist eine Änderung der Sitzung (`*` im Titel). Die Datei auf dem Datenträger ändert sich erst beim nächsten #ui[Speichern]; bis dahin bringt erneutes Öffnen der Datei oder Schließen ohne Speichern die gelöschten Abschnitte und Aufnahmen zurück.

== Speichern
#ui[Speichern] schreibt die Abschnitte, die Aufnahmen und den laufenden Abschnitt bis zu diesem Moment, mit dem Echtzeit-Reiter, wie er gerade ist. Erneutes Speichern schreibt den laufenden Abschnitt erneut: Er wird nicht verdoppelt. Während der Kalibrierung wird der Echtzeit-Reiter nicht gespeichert.

Der Speicherdialog schlägt `JJJJ-MM-TT Projektname.tgj` (mit dem heutigen Datum) vor, oder den Uhrennamen, wenn es keinen Projektnamen gibt. Zeichen, die in Dateinamen nicht erlaubt sind, werden durch `_` ersetzt; der in der Sitzung gespeicherte Projektname bleibt unverändert. Die Endung `.tgj` wird bei Bedarf ergänzt.

Die Datei wird zuerst in eine temporäre Datei im selben Ordner geschrieben und ersetzt die vorherige erst, wenn sie vollständig geschrieben ist. Schlägt das Speichern fehl, bleibt die vorherige Datei unverändert und die Sitzung behält ihre ungespeicherten Änderungen.

#note[Verwenden Sie kurze, dateisystemtaugliche Namen, wenn Dateien zwischen Windows, Linux und macOS ausgetauscht werden.]

== Öffnen
- #ui[Sitzung öffnen…] im Menü #ui[Datei];
- #ui[Zuletzt verwendet] im Menü #ui[Datei]: die letzten 4 geöffneten oder gespeicherten Sitzungen, die neueste zuerst (siehe unten);
- Doppelklick auf eine `.tgj`-Datei auf Systemen, in denen der Dateityp registriert ist (das Windows-Installationsprogramm und `make install` tun dies);
- eine Datei auf der Kommandozeile angeben: `tg-expert file.tgj`. Eine Sitzung ist eine einzige Datei: Werden mehrere angegeben, wird nur die erste geöffnet.

Jeder Abschnitt und jede Aufnahme öffnet sich in einem eigenen Reiter, und die Sitzung ist pausiert. Die Messungen der Datei bleiben, wie sie sind: Sie lassen sich keiner anderen Lage zuordnen, aber löschen (siehe @delete). Abschnitte und Aufnahmen lassen sich aber umbenennen; der Name gehört nicht zur Messung. Ein Abschnitt lässt sich nicht fortsetzen, da die internen Puffer nicht gespeichert werden.

#ui[Zuletzt verwendet] zeigt die Sitzungen mit ihrem Dateinamen; der Tooltip zeigt den ganzen Pfad. Eine geöffnete oder gespeicherte Sitzung, auch mit #ui[Speichern unter…], steht zuerst; war sie schon in der Liste, rückt sie nach vorn, statt doppelt zu erscheinen. Die Liste steht in der Einstellungsdatei und bleibt daher nach einem Neustart des Programms erhalten. Ein Eintrag öffnet die Sitzung wie #ui[Sitzung öffnen…] und fragt vorher nach ungespeicherten Änderungen. Ist die Datei nicht mehr vorhanden oder nicht lesbar, sagt eine Meldung das, und die aktuelle Sitzung bleibt, wie sie ist; der Eintrag bleibt in der Liste, da die Datei auf einem nicht angeschlossenen Laufwerk liegen kann.

Um weiterzumessen, etwa nach einem unerwarteten Programmende, klicken Sie auf #ui[Aufzeichnen]: Ein neuer Abschnitt mit der nächsten Nummer beginnt, und neue Aufnahmen gehören zu ihm. Das nächste #ui[Speichern] behält alles aus der Datei und fügt den neuen Abschnitt und die neuen Aufnahmen hinzu.

Das Öffnen einer Sitzung ändert weder die in der oberen Leiste gewählte Uhr noch ihre bph oder ihren Hebungswinkel noch die Kalibrierung. Ein Hinweis zeigt, wie die Uhr der Sitzung zu den gespeicherten Uhren steht: #ui[Diese Uhr verwenden] wählt sie, um mit ihren Einstellungen weiterzumessen. Hat die gespeicherte Uhr inzwischen andere Einstellungen als die Sitzung oder gibt es sie nicht, sagt der Hinweis das und es wird nichts geändert.

== Die Uhr einer Sitzung
Die Uhr einer Sitzung ist die in der oberen Leiste gewählte. Wird eine andere Uhr gewählt, wenn die Sitzung bereits Aufnahmen oder eine Datei hat, fragt das Programm, ob eine #ui[Neue Sitzung] für sie begonnen oder diese Sitzung mit ihr #ui[verknüpft] werden soll. In beiden Fällen behalten die Aufnahmen ihre Namen und ihre eigenen bph und Hebungswinkel.

== Uhr oder Hebungswinkel korrigieren <lift-angle-correction>
Wurde ein Abschnitt oder eine Aufnahme mit der falschen Uhr oder einem falschen Hebungswinkel gemessen, wählen Sie seinen Reiter und im Menü #ui[Bearbeiten] #ui[Uhr oder Hebungswinkel korrigieren…]. Wählen Sie die richtige gespeicherte Uhr, deren Hebungswinkel dann verwendet wird, oder #ui[(nur Hebungswinkel)] und geben Sie den Hebungswinkel ein, und drücken Sie #ui[Anwenden]. Wurden andere Abschnitte und Aufnahmen der Sitzung mit demselben Hebungswinkel gemessen, können Sie nur diesen oder alle korrigieren. Mit einer gewählten Uhr macht #ui[Auch zur Uhr der Sitzung machen] (standardmäßig gewählt) sie zur Uhr der Projektangaben und des Berichts.

Die Uhr muss die bph der Messung haben (oder #ui[Schätzung]): eine Uhr mit anderen bph kann nicht gewählt werden, und bei mehreren Messungen bleiben die mit anderen bph unverändert.

Die Amplitude ist proportional zum Hebungswinkel; die Amplituden des Abschnitts oder der Aufnahme und ihres Verlaufs werden daher exakt neu berechnet, auch die jeder Lage und die von Tick und Tack. Gangabweichung und Abfallfehler hängen nicht vom Hebungswinkel ab und ändern sich nicht. Eine Amplitude außerhalb des zulässigen Bereichs (von der Mindestamplitude des Algorithmus bis 360°) ist danach nicht verfügbar; beim Messen verworfene Amplituden lassen sich nicht zurückgewinnen. Eine Zeile in den Notizen hält die Korrektur fest. Die Datei ändert sich erst beim Speichern.

Die bph lassen sich nicht korrigieren: ein mit falschen bph gemessener Abschnitt muss neu gemessen werden. Der laufende Abschnitt wird mit dem Hebungswinkel in der oberen Leiste korrigiert, wodurch sein Verlauf neu beginnt.

== Inhalt einer Datei
Für jeden Abschnitt und jede Aufnahme:
- den Aufnahmenamen und die Lage der Uhr;
- Datum und Uhrzeit der Aufnahme oder Beginn und Ende des Abschnitts (Dateien älterer Versionen enthalten sie nicht);
- die Ergebnisse: Gangabweichung, Amplitude, Abfallfehler, bph, Hebungswinkel und cal;
- die im Gangdiagramm angezeigten Schläge einschließlich Tick/Tack-Zuordnung und Amplitudenverlauf;
- die gemittelten Signalformen;
- Zoom und Verschiebung des Gangdiagramms;
- für einen Abschnitt seine Nummer, seine Langzeitstatistik und die Diagramme der Seite Verlauf; für eine Aufnahme den Abschnitt, in dem sie gemacht wurde, und ihre Nummer in diesem Abschnitt;
- seine Notizen.

Die Datei enthält nicht die Audioaufnahme.

== Bericht (PDF)
#ui[Bericht exportieren…] im Menü #ui[Datei] (Strg+P) schreibt einen PDF-Bericht der Sitzung auf A4-Seiten. Der Dialog zeigt die Abschnitte wie die Reiter, den neuesten zuerst, einschließlich des laufenden (#ui[Abschnitt 3 (läuft)]). Unter jedem Abschnitt:

- #ui[Verlauf]: was die Seiten Verlauf und Korrelationen für den Abschnitt zeigen: die Statistik, die Diagramme von Gangabweichung, Amplitude und Abfallfehler und die drei Korrelationsdiagramme, über den ganzen Abschnitt.
- #ui[Endstand]: der Echtzeit-Reiter, wie er am Ende des Abschnitts oder beim Speichern der Sitzung war. Für den laufenden Abschnitt ist es der #ui[Stand beim Export]. Standardmäßig nur bei Abschnitten ohne Aufnahmen gewählt.
- seine Aufnahmen, jede mit einem eigenen Kästchen.

Wird ein Abschnitt abgewählt, entfällt alles darunter. Unter den Abschnitten:

- #ui[Aktueller Stand]: der Echtzeit-Reiter, wie er beim Export ist: Messwerte, Gangdiagramm und Signalformen. Standardmäßig nicht gewählt; ohne gültige Messung oder während der Kalibrierung nicht verfügbar.
- #ui[Weitere Aufnahmen (ältere Dateien)]: die Aufnahmen aus Dateien, die vor Einführung der Abschnitte gespeichert wurden, sofern vorhanden.
- #ui[Tabelle der Abschnitte auf der ersten Seite].

Die Diagramme sind farbig oder schwarz und grau (#ui[Schwarzweiß]), zum Drucken. Der Eigentümer wird nur aufgenommen, wenn #ui[Eigentümer aufnehmen] gewählt ist.

Der Bericht ist so aufgebaut:

- Jede Seite hat einen Kopf mit dem Programmlogo, dem Berichtstitel (dem Projektnamen oder der Uhr), der Auftragsreferenz und dem Datum.
- Die erste Seite hat ein Feld mit Projektname, Auftragsreferenz, Uhr, Datum der letzten Revision und Berichtsdatum, sofern vorhanden, die allgemeinen Notizen und die Tabelle der Abschnitte: für jeden Abschnitt Name, Zeitraum, Dauer, gemessene Lagen, mittlere Gangabweichung, mittlere Amplitude, mittlerer Abfallfehler und Zahl der Aufnahmen, und darunter eine Zeile für jede seiner Aufnahmen im Bericht, mit Lage, Datum und Uhrzeit und Messwerten.
- Ebenfalls auf der ersten Seite, für jeden gewählten Abschnitt, dessen Verlauf zwei oder mehr ausreichend lange gemessene Lagen hat, seine Lagenbewertung (siehe @positional): die Tabelle der Lagen, die Tabelle der COSC-Kriterien und die weiteren Kennwerte. Abschnitte, die in nur einer Lage oder ohne eingestellte Lage gemessen wurden, entfallen.
- Danach jeder gewählte Abschnitt in der Reihenfolge der Aufzeichnung (Abschnitt 1 zuerst), ab einer neuen Seite: Nummer und Name, Zeitraum und Dauer, seine Notizen, sein Verlauf, sein Endstand und seine Aufnahmen. Der Endstand und jede Aufnahme stehen auf einer eigenen Seite: zuerst ihre Notizen, dann Messwerte, Gangdiagramm, Signalformen und Zeitpunkt.
- Am Ende der aktuelle Stand und die weiteren Aufnahmen.

#shot("pdf-export.png", [Beispiel der ersten Seite eines exportierten PDF-Berichts.],
width: 85%)

Die Daten werden beim Klick auf #ui[Exportieren] übernommen; der Bericht zeigt also einen einzigen Zeitpunkt, auch wenn die Messung weiterläuft. Er wird zuerst in eine temporäre Datei geschrieben und ersetzt eine vorhandene Datei erst, wenn er vollständig ist. Der Export ändert nie die Sitzung oder ihre Notizen.

Die angezeigten bph, Hebungswinkel und cal sind die, mit denen jede Messung gemacht wurde. Die Signalformen einer Aufnahme sind der gemittelte Klang ihres eigenen Analysefensters, nicht eines ganzen Tests. Der Bericht ist kein Konformitätszertifikat nach irgendeiner Norm.

=== Notizen im Bericht
Notizen werden als reiner Text geschrieben und im Bericht mit diesem Teil von Markdown dargestellt:

- eine Leerzeile beginnt einen neuen Absatz; ein einfacher Zeilenumbruch bleibt erhalten;
- `#`, `##` und `###` am Zeilenanfang ergeben Überschriften;
- `**fett**`, `*kursiv*` und `_kursiv_`;
- Zeilen, die mit `-`, `*` oder `+` und einem Leerzeichen oder mit einer Zahl und einem Punkt (`1.`) beginnen, ergeben Listen.

Alles andere (Links, Tabellen, Code…) wird so gezeigt, wie es geschrieben ist: Kein Text wird ausgelassen.

== Kompatibilität
Mit Tg und tg-timer gespeicherte Dateien lassen sich in tg-expert öffnen. Aufnahmen ohne Langzeitstatistik zeigen auf der Seite Verlauf eine Meldung statt der Statistik. Wird eine tg-expert-Datei in einem älteren Programm geöffnet und erneut gespeichert, können Verlaufsdaten verloren gehen.

Eine Datei kann außerdem Projektangaben (Projektname, Auftragsreferenz, Uhrenbezeichnung, Eigentümer, Datum der letzten Revision und allgemeine Notizen) sowie Notizen zu jeder Aufnahme enthalten. Diese Felder sind optional. Dateien ohne sie öffnen sich wie bisher; ältere Programme überspringen sie beim Lesen, verwerfen sie aber, wenn sie die Datei erneut speichern. Ältere Programme zeigen einen Abschnitt als weitere Aufnahme, benannt #ui[Abschnitt 1], #ui[Abschnitt 2]… in der Sprache, in der gespeichert wurde. In Dateien, die tg-expert vor Einführung der Abschnitte gespeichert hat, öffnet sich jeder #ui[Stand beim Speichern] als Abschnitt. Aufnahmen eines Abschnitts, die vor Einführung ihrer Nummer gespeichert wurden, werden beim Öffnen in der Reihenfolge nummeriert, in der sie gemacht wurden. Mit älteren Versionen gespeicherte Dateien öffnen sich als Sitzung ohne Projektangaben; der Name ihrer Aufnahmen wird nie als Name einer Uhr übernommen. Die Uhrenbezeichnung wird als Text in der Datei gespeichert: Das Öffnen einer Datei legt keine gespeicherte Uhr an, ändert oder übernimmt keine und verändert die Kalibrierung nicht.
