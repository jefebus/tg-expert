#import "../lib.typ": *

= Langzeitmessung <trend>

Die Gangabweichung einer Uhr ändert sich, wenn sich die Zugfeder entspannt und wenn die Uhr die Lage
wechselt. Der *Verlauf* zeichnet die Messwerte eines Abschnitts über Stunden auf, sodass diese
Änderungen sichtbar werden.

#shot("trend.png", [Die Seite Verlauf mit Statistiken und Diagrammen der aufgezeichneten
Messwerte.])

== Aufzeichnung

Alle 2 Sekunden, solange das Signal gut ist, zeichnet das Programm Gangabweichung, Amplitude und
Abfallfehler mit der gewählten Lage auf. Zeiten ohne gutes Signal werden ausgelassen.

#note(color: orange)[Der Verlauf des laufenden Abschnitts *wird gelöscht und beginnt von vorn*, wenn Sie
die Schlagzahl, den Hebungswinkel, den Wert cal, den Audioeingang, die Abtastrate oder eine beliebige
Algorithmuseinstellung ändern und wenn Sie #ui[Zurücksetzen] drücken. Um ihn zu behalten, drücken Sie
zuerst #ui[Beenden]: Der Abschnitt kommt mit seinem Verlauf in einen eigenen Reiter. Speichern Sie dann die
Sitzung.]

Ist der Verlauf des laufenden Abschnitts 10 Minuten oder länger, fragt das Programm vor einer
solchen Änderung: #ui[Abschnitt zuerst schließen] behält den Abschnitt mit seinem Verlauf in einem
eigenen Reiter, und die neuen Messwerte kommen in einen neuen Abschnitt; #ui[Verlauf löschen] beginnt
ihn neu; #ui[Abbrechen] lässt die Einstellung, wie sie war. Während einer geführten Messung kann der
Abschnitt nicht geschlossen werden: Das Löschen des Verlaufs beendet die geführte Messung.

Solange ein Abschnitt offen ist, auch in der Pause, geht der Computer nicht in den Ruhezustand, damit eine
stundenlange Messung nicht abbricht. Der Bildschirm kann sich trotzdem ausschalten.

Der Verlauf endet nach 100 Stunden. Während der Kalibrierung wird nichts aufgezeichnet.

Steht #ui[BEAT] auf #ui[auto], kann das Programm kurzzeitig eine andere Schlagzahl erkennen,
während die Uhr gedreht wird oder das Signal schwach ist. Diese Messwerte werden ausgelassen, und der
Verlauf geht weiter. Nur eine geschätzte Schlagzahl, die eine Minute lang abweicht, lässt ihn von vorn
beginnen. Stellen Sie die Schlagzahl bei langen Messungen von Hand ein.

== Stabilisierungszeit <settling>

Die ersten Messwerte nach einem Start oder einem Lagenwechsel sind oft nicht repräsentativ.
#ui[Stabilisierungszeit (s)] auf der Seite #ui[Verlauf] des Echtzeit-Reiters lässt sie aus der Statistik
weg. Der Standardwert 0 schaltet sie ab. Eine Änderung gilt für den nächsten Countdown.

Der Countdown beginnt:

- beim Programmstart;
- mit jedem neuen Abschnitt und jeder neuen Sitzung;
- wenn #ui[Aufzeichnen] einen pausierten Abschnitt fortsetzt;
- wenn Sie eine Regulierung oder das Aufziehen markieren (siehe @marks);
- beim Wechsel von einer Lage zu einer anderen oder zu #ui[(nicht gesetzt)].

Er läuft auch ohne gutes Signal. #ui[Zurücksetzen] startet ihn nicht neu.

#note[Wählen Sie die neue Lage im Programm, *bevor* Sie die Uhr drehen, damit der Countdown die Bewegung
abdeckt.]

Die Messwerte während des Countdowns bleiben erhalten, sind in den Diagrammen hinterlegt und in den
exportierten Daten als #ui[Stabilisierung] markiert, gehen aber in keine Statistik und keinen Mittelwert
ein. Nur die Spalte *aktuell* zeigt sie. Sie werden mit dem Abschnitt gespeichert.

== Marken von Ereignissen <marks>

Wenn Sie die Uhr regulieren, aufziehen oder sonst etwas tun, das die Messwerte ändert,
markieren Sie es im Verlauf, während ein Abschnitt aufgezeichnet wird oder pausiert ist. Drücken
Sie #ui[Markieren] neben der Lage in der oberen Leiste, oder wählen Sie #ui[Ereignis
markieren…] im Menü #ui[Bearbeiten] (Strg+M), das auch mit einem anderen Reiter funktioniert. Wählen Sie, was es war:

/ Regulierung (Rücker, Spiralklötzchen): Gang oder Abfallfehler wurden reguliert.
/ Aufziehen: Die Uhr wurde aufgezogen.
/ Notiz: alles andere, etwa das geöffnete Gehäuse oder ein anderes Mikrofon.

#shot("mark-dialog.png", [Der Dialog einer Marke: eine Notiz mit ihrem Text.], width: 55%)

Ein kurzer Text ist optional, etwa #ui[Rücker +2]. Die Marke wird gesetzt, wenn Sie die
Schaltfläche drücken, und der Abschnitt ist pausiert, solange der Dialog offen ist: Bis Sie ihn
schließen, wird nichts aufgezeichnet, sodass Marke und folgende Messwerte aneinanderschließen. War
der Abschnitt schon pausiert, bleibt er pausiert. Die gewählte Art wird beim nächsten Mal
vorgeschlagen.

- Die Diagramme zeigen jede Marke als gepunktete Linie mit ihrem Text, oder ohne Text mit
  ihrer Art. Die Lagenkürzel ergeben sich aus den Messwerten selbst.
- Mit Marken sind die gestrichelten Linien der Diagramme die Mittelwerte zwischen einer Marke
  und der nächsten, jeder mit seiner Zahl, statt des Mittelwerts des ganzen Abschnitts: So
  sehen Sie auf einen Blick, was jede Regulierung bewirkt hat. Auch ein Lagenwechsel trennt
  sie, damit Lagen nicht vermischt werden. Wo die Zahl keinen Platz hat, bleibt nur die Linie.
- Unter der Statistik vergleicht eine Zeile Gangabweichung, Amplitude und Abfallfehler vor
  und nach der letzten Marke, mit der Änderung in Klammern:
  #ui[„Rücker +2“: Gangabw. +1.2 → +2.0 s/d (+0.8)]. Davor reicht bis zur vorherigen Marke
  oder bis zum Start zurück. Bei mehreren Lagen gelten beide Seiten für die aktuelle, deren
  Kürzel angezeigt wird. Ohne Messwerte vor der Marke in dieser Lage gibt die Zeile die
  Mittelwerte seit der Marke an.
- Nach einer Regulierung oder dem Aufziehen beginnt die Stabilisierungszeit erneut (siehe
  @settling), wenn der Dialog geschlossen wird, damit die Messwerte einer gerade berührten Uhr
  wegbleiben. Eine Notiz oder #ui[Abbrechen] geht ohne sie weiter.
- Die Marken werden mit dem Abschnitt gespeichert, erscheinen im PDF-Bericht und in den
  exportierten Daten und werden mit einem Zeitraum des Verlaufs gelöscht, der sie enthält.
  Beginnt der Verlauf neu, verschwinden seine Marken mit ihm.

#note[Messen Sie einige Minuten in einer Lage, regulieren Sie die Uhr, markieren Sie die
Regulierung gleich danach und messen Sie erneut in derselben Lage. Um eine ganze Revision in
mehreren Lagen zu vergleichen, verwenden Sie zwei Abschnitte (siehe @compare).]

== Statistik seit dem Start

Die Tabelle oben zeigt für Gangabweichung (s/d), Amplitude (°) und Abfallfehler (ms):

- *aktuell*: den letzten Messwert;
- *Mittelw.*: den Mittelwert;
- *Min.* und *Max.*;
- *Spanne*: Max. minus Min.;
- *σ*: die Standardabweichung.

Werden Tick- und Tack-Amplitude getrennt gemessen, erscheinen unter der Amplitudenzeile zwei eingerückte
Zeilen mit denselben Statistiken für jeden Schlag einzeln.

Darunter zeigt die Seite, wie lange der Verlauf läuft, welchen Anteil dieser Zeit ein gutes Signal
vorlag, und die verwendete Schlagzahl, den Hebungswinkel und den Wert cal.

== Statistik pro Lage

War die Lage während der Aufzeichnung gesetzt, zeigt eine zweite Tabelle für jede Lage die darin
verbrachte Zeit und die mittlere Gangabweichung, die mittlere Amplitude und den mittleren Abfallfehler.
Messwerte ohne gesetzte Lage stehen unter #ui[ohne].

Bei zwei oder mehr Lagen zeigt die Seite den *Lagenfehler*: die größte Differenz zwischen den mittleren
Gangabweichungen der Lagen. Ein kleiner Lagenfehler bedeutet, dass die Uhr gut reguliert ist.

== Lagenbewertung <positional>

Wählen Sie #ui[Lagenbewertung…] im Menü #ui[Werkzeuge], um die Statistik pro Lage des Verlaufs mit den
Chronometerkriterien der COSC zu vergleichen (ISO 3159, Werke über 20 mm). Das Fenster bleibt neben dem
Hauptfenster offen. Es zeigt den Verlauf des gewählten Reiters, des Echtzeit-Reiters oder eines
Abschnitts, und wird mit jedem neuen Messwert und beim Wechsel des Reiters aktualisiert. Eine Aufnahme
hat keinen Verlauf und kann daher nicht bewertet werden.

Die erste Tabelle listet die gemessenen Lagen auf: die Zeit in jeder Lage, die mittlere Gangabweichung
und ihr σ, die Amplitude (mit Tick und Tack, wenn sie getrennt gemessen werden) und den Abfallfehler. Eine
Lage zählt nur, wenn sie mindestens 2 Minuten gemessen wurde; kürzere werden mit #ui[zu kurz] markiert,
und nicht gezählte Lagen erscheinen grau. Ein σ über 5 s/d wird als #ui[unruhiger Gang] markiert: Der
Mittelwert dieser Lage ist weniger zuverlässig.

#shot("positional.png", [Die Lagenbewertung eines in fünf Lagen gemessenen Abschnitts.], width: 75%)

Die zweite Tabelle vergleicht die Ergebnisse mit den Grenzen:

#table(
  columns: (2.4fr, 1fr, 2.6fr),
  table.header([Kriterium], [Grenze], [Berechnung hier]),
  [Mittlerer täglicher Gang], [−4 / +6 s/d], [Der Mittelwert der Gangabweichungen der Lagen; jede Lage
    zählt gleich.],
  [Differenz horizontal − vertikal], [−6 / +8 s/d], [Der Mittelwert der horizontalen Lagen (DU, DD) minus
    der der vertikalen (CU, CD, CL, CR).],
  [Größte Differenz zwischen den Lagen], [≤ 10 s/d], [Die größte mittlere Gangabweichung minus die
    kleinste.],
)

Die Werte werden so verglichen, wie sie angezeigt werden, auf 0.1 s/d gerundet, und jeweils als
#ui[innerhalb] oder #ui[außerhalb] markiert.

Was bewertet werden kann, hängt von den gemessenen Lagen ab:

- Mit nur einer Lage oder ohne gesetzte Lage wird nur der mittlere tägliche Gang bewertet: der dieser Lage
  oder der aller Messwerte. Die anderen Kriterien zeigen #ui[erfordert zwei oder mehr Lagen].
- Mit zwei oder mehr Lagen wird auch die größte Differenz bewertet, und die Differenz horizontal −
  vertikal, wenn mindestens eine horizontale und eine vertikale Lage vorliegen. Messwerte ohne Lage werden
  dann #ui[nicht gezählt].

ISO 3159 misst beide horizontalen Lagen und drei vertikale; bei weniger zeigt das Fenster, wie viele
gezählt wurden. Bei mehreren Lagen zeigt es außerdem zwei Kennwerte, die die Norm nicht begrenzt: den
Amplitudenabfall von den horizontalen zu den vertikalen Lagen und den größten Abfallfehler der Lagen.

#note[Die Bewertung dient nur zur Orientierung und ist keine Zertifizierung. ISO 3159 prüft ein
ungehäustes Werk 15 Tage lang in fünf Lagen und bei drei Temperaturen mit täglichen Gangwerten. Hier sind
die Gangwerte die der Zeitwaage, und die mittlere und die größte Gangschwankung (wie die Norm sie
definiert), die thermische Variation und die Gangwiederaufnahme können nicht bewertet werden.]

Ein PDF-Bericht enthält die Bewertung auf seiner ersten Seite für jeden gewählten Abschnitt, der in zwei
oder mehr Lagen gemessen wurde (siehe @report).

Für eine aussagekräftige Bewertung wählen Sie die Lage in der oberen Leiste, bevor Sie die Uhr drehen,
verwenden Sie eine Stabilisierungszeit und messen Sie jede Lage mehrere Minuten lang.
#ui[Geführte Messung…] macht das Schritt für Schritt (siehe @guided).

== Zwei Abschnitte vergleichen <compare>

Um zu zeigen, was ein Service oder eine Regulierung geändert hat, messen Sie die Uhr in
einem Abschnitt vorher und in einem anderen nachher, und wählen Sie #ui[Werkzeuge] →
#ui[Abschnitte vergleichen…]. Wählen Sie den Abschnitt #ui[Vorher] und den Abschnitt
#ui[Nachher]; vorgeschlagen wird der angezeigte Abschnitt nach dem vor ihm
aufgezeichneten. Auch der laufende Abschnitt lässt sich vergleichen, und das Fenster
folgt seinen Messwerten.

- *Pro Lage*: für jede in einem der Abschnitte gemessene Lage Zeit, Gang, Amplitude
  und Abfallfehler, aus der Lagenbewertung jedes Abschnitts (siehe @positional). Eine
  nur in einem Abschnitt gemessene Lage hat im anderen einen Strich.
- *Ganzer Abschnitt*: alle stabilisierten Messwerte jedes Abschnitts, wie die
  Statistik der Verlaufsseite, und bei zwei oder mehr Lagen das Mittel der Lagen und
  der größte Unterschied zwischen ihnen.

#shot("compare.png", [Zwei Abschnitte verglichen: vor und nach der Regulierung.])

Unter jeder Größe stehen die Spalten #ui[Vorher], #ui[Nachher] und #ui[Änderung], also
nachher minus vorher. Der Gang hat eine mehr, #ui[Richtung 0]: wie viel näher an 0 er kam.
Von +10 auf −3 s/d ist die Änderung −13, die Uhr geht jetzt 13 s/d langsamer, und sie
ist 7 näher an 0. Die Farbe steht beim Gang auf #ui[Richtung 0], bei Amplitude und
Abfallfehler auf der Änderung: grün, wenn es besser wurde, rot, wenn schlechter: Besser ist ein Gang näher an 0, eine höhere
Amplitude, ein kleinerer Abfallfehler oder Lagenunterschied. Kleine Änderungen,
innerhalb dessen, worin sich zwei Messungen derselben Uhr unterscheiden, werden nicht
gefärbt:

#table(columns: (40%, 34%, 26%),
  table.header([Größe], [Besser, wenn], [Gefärbt ab]),
  [Gangabweichung], [#ui[Richtung 0] positiv ist], [0,5 s/d],
  [Amplitude], [die Änderung positiv ist], [5°],
  [Abfallfehler], [die Änderung negativ ist], [0,05 ms],
  [Größter Lagenunterschied], [#ui[Richtung 0] positiv ist], [0,5 s/d],
)

Von +3,0 auf +2,7 s/d oder von +2 auf −2 wird der Gang nicht gefärbt. Der Bericht kann
den Vergleich auf seiner ersten Seite enthalten (siehe @report). Dort markiert ▲, was
besser, und ▼, was schlechter wurde, mit denselben Grenzen, da der Bericht in Grau
gedruckt werden kann; die Zeit lässt er weg, die seine Lagenbewertung schon angibt.

== Geführte Messung <guided>

Wählen Sie #ui[Geführte Messung…] im Menü #ui[Werkzeuge], um die Uhr in einer Folge von Lagen zu messen,
eine nach der anderen, in einem Abschnitt. Ein schwebendes Fenster führt Sie hindurch. Dasselbe geht von
Hand mit #ui[Aufzeichnen], #ui[Beenden] und der Lagenauswahl; das Fenster macht es nur einfacher.

Wählen Sie zuerst:

/ Lagen: eine der Folgen aus der Tabelle.
/ Zeit pro Lage (min): wie lange jede Lage gemessen wird, ohne Stabilisierung; 2 bis 60 Minuten,
  Standard 5. Mindestens 2 Minuten, damit jede Lage in der Lagenbewertung zählt.
/ Stabilisierungszeit (s): die Sekunden, die nach dem Start jeder Lage ausgelassen werden. Es ist die
  Stabilisierungszeit der Seite #ui[Verlauf] (siehe @settling) und ändert sich auch dort. Ist sie
  abgeschaltet, werden 30 s vorgeschlagen.

#table(
  columns: (1.6fr, 2fr),
  table.header([Folge], [Lagen, in dieser Reihenfolge]),
  [2 Lagen], [DU, CD],
  [3 Lagen (Werkstatt)], [DU, CD, CL],
  [5 Lagen (COSC, ISO 3159)], [DU, DD, CU, CD, CL],
  [6 Lagen], [DU, DD, CU, CD, CL, CR],
)

#ui[Starten] wählt den Echtzeit-Reiter, in dem die Messung verfolgt werden kann. Das Fenster zeigt die
Gesamtzeit und welcher Abschnitt verwendet wird. Die Messung wird im laufenden Abschnitt aufgezeichnet,
wenn er leer ist: keine Messwerte, keine Aufnahmen und keine Notizen. Sonst wird dieser Abschnitt in seinen
Reiter geschlossen, und ein neuer beginnt. Die erste Zeile der Notizen des Abschnitts beschreibt die
Messung, und der Abschnitt heißt #ui[Messung 5 Lagen], mit der Zahl der Lagen. Das Programm merkt
sich Ihre Auswahl.

Dann, für jede Lage:

1. Das Fenster zeigt die Lage, und das Programm stellt sie in der oberen Leiste ein. Der Abschnitt wartet:
  Nichts wird aufgezeichnet.
2. Legen oder drehen Sie die Uhr und drücken Sie #ui[Messung jetzt starten]. Es geht nicht automatisch
  weiter: Das Programm wartet immer auf Sie.
3. Die Stabilisierungszeit läuft, dann die Messzeit. Der Countdown folgt den Messwerten der Lage, derselben
  Zeit, die die Lagenbewertung zählt: Ohne Signal läuft die Zeit nicht weiter, und das Fenster zeigt es an.
  Lassen Sie die Uhr ungestört.
4. Ist die Zeit erreicht, wartet der Abschnitt wieder, und das Fenster kommt mit der nächsten Lage nach
  vorn; #ui[Messung jetzt starten] hat den Fokus, sodass die Eingabetaste sie startet.

#shot("guided.png", [Die geführte Messung in der dritten von fünf Lagen.], width: 55%)

Nach der letzten Lage zeigt das Fenster die Lagenbewertung des Abschnitts (siehe @positional).
Als letzter Schritt tun #ui[Sitzung speichern] und #ui[Bericht exportieren…] dasselbe wie
#ui[Speichern] und #ui[Bericht exportieren…] im Menü #ui[Datei] (siehe @report); der Bericht zeigt die
Bewertung auf seiner ersten Seite. #ui[Schließen] schließt das Fenster. Der Abschnitt wird mit der ersten
dieser Schaltflächen, die gedrückt wird, in seinen Reiter geschlossen, und das Fenster bleibt offen, bis
Sie es schließen.

Während die Messung läuft, sind #ui[Beenden], die Lagenauswahl des Echtzeit-Reiters, die Kalibrierung und
#ui[Audiodatei importieren…] gesperrt. #ui[Aufzeichnen]/#ui[Pause] ist nur verfügbar, während sich eine Lage
stabilisiert oder gemessen wird. Aufnahmen können Sie weiterhin machen.

- #ui[Pause], im Fenster oder in der oberen Leiste, pausiert die Lage: für einen Anruf oder um die Uhr zu
  berühren. Ihre Zeit läuft nicht weiter, und es wird nichts aufgezeichnet, aber das Gemessene bleibt
  erhalten. #ui[Weiter] im Fenster oder #ui[Aufzeichnen] in der oberen Leiste setzt dieselbe Lage fort: Sie
  stabilisiert sich erneut, dann geht ihre Messung weiter.
- #ui[Beenden…] fragt zuerst, behält dann die bereits gemessenen Lagen und schließt den Abschnitt in seinen
  Reiter. Das Schließen des Fensters tut dasselbe.
- Eine Lage lässt sich in derselben Messung nicht erneut messen: Beginnen Sie eine neue.
- Mit einer importierten Audiodatei ist die geführte Messung nicht verfügbar.

#note(color: orange)[Beginnt der Verlauf von vorn, weil Sie eine Einstellung ändern oder #ui[Zurücksetzen]
drücken, endet die geführte Messung, und die gemessenen Lagen sind verloren.]

== Diagramme

Unten teilen sich drei Diagramme eine Zeitachse: Gangabweichung, Amplitude und Abfallfehler. Jedes zeigt
eine gestrichelte Linie für seinen Mittelwert, wenn dieser im sichtbaren Bereich liegt; mit
Marken von Ereignissen eine für jeden Zeitraum dazwischen. Eine senkrechte
Linie mit dem Lagenkürzel (DU, DD, ...) markiert jeden Lagenwechsel und eine gepunktete Linie jede
Marke eines Ereignisses (siehe @marks). Die Bedienelemente unter der Seite
legen fest:

/ Gangabweichung: den senkrechten Bereich des Gangabweichungs-Diagramms: #ui[Auto], ±10 s/d oder ±50 s/d.
/ B.E.: #ui[Alle] skaliert den Abfallfehler automatisch; < 1 ms und < 2 ms legen einen festen
  senkrechten Bereich fest. Größere Werte erscheinen am Rand; die aufgezeichneten Daten und die Statistik
  bleiben unverändert. Die Einstellung gilt auch für die Korrelationen.
/ Zeige: den angezeigten Zeitraum: #ui[Alle] oder die letzten 1, 6 oder 24 Stunden.

== Einen Zeitraum löschen <delete-range>

Ein Zeitraum mit schlechten Messwerten, etwa durch Störgeräusche, schlechten Kontakt oder die Minuten, in
denen die Uhr hingelegt wird, lässt sich aus dem Verlauf herausschneiden, ohne den Rest der Messung zu
verlieren:

+ Ziehen Sie über die Diagramme. Der Zeitraum wird in allen dreien schattiert, und die Zeile unter der Seite
  zeigt seine Zeiten und wie viele Messwerte er enthält. Es kann auch eine Stille ohne Messwerte sein. Ein
  Klick oder #ui[Esc] hebt die Auswahl auf.
+ Wählen Sie #ui[Ausgewählten Zeitraum löschen] im Menü #ui[Bearbeiten] und bestätigen Sie.

Die Messwerte nach dem Zeitraum rücken um seine Länge nach vorn, sodass beide Teile ohne Lücke
aneinanderschließen und der Verlauf um diese Zeit kürzer wird. Die Statistik, die Statistik pro Lage, die
Lagenbewertung, die Korrelationen, die exportierten Daten und der PDF-Bericht werden aus den übrigen
Messwerten neu berechnet, mit denselben Regeln (Messwerte in Stabilisierung und ohne Amplitude bleiben
weiterhin weg). Die Ergebnistabelle ändert sich nicht. Im Echtzeit-Reiter geht die Aufzeichnung weiter.
Die Marken von Ereignissen im Zeitraum werden ebenfalls gelöscht, und die Frage sagt es; die
späteren rücken mit den Messwerten nach vorn.

#note[Das lässt sich nicht rückgängig machen. Die Datei ändert sich erst, wenn Sie die Sitzung speichern.]

Während der Kalibrierung und einer geführten Messung ist das Löschen nicht möglich.

== Korrelationen

Die Seite #ui[Korrelationen] verwendet dieselben aufgezeichneten Messwerte. Ihre drei Streudiagramme zeigen
Amplitude → Gangabweichung, B.E. → Gangabweichung und B.E. → Amplitude. Die Punkte werden
nicht verbunden, und ein Zusammenhang beweist keine Ursache. Die Lagenauswahl zeigt alle Lagen als getrennte
Reihen oder eine einzelne Lage. Farben und Symbole sind in allen Diagrammen gleich. #ui[(nicht gesetzt)] ist
eine unbekannte Lage, keine weitere physische.

Die Diagramme werden mit jedem neuen Messwert aktualisiert, alle 2 s. Wo sich Messwerte überdecken, liegt
der neueste oben.

#shot("correlations.png", [Die Seite Korrelationen mit ihren drei Streudiagrammen und dem Lagenfilter.])

Die Zeitauswahl #ui[Zeige] und die Achsenbereiche werden mit der Seite #ui[Verlauf] geteilt, unabhängig vom
Lagenfilter. Werte außerhalb dieser Bereiche erscheinen am Rand.

Halten Sie den Mauszeiger über einen Punkt, um die vergangene Zeit, die aufgezeichnete Lage und die
verfügbaren Werte zu sehen. Ein Messwert ohne Amplitude kann im Diagramm B.E. → Gangabweichung
trotzdem erscheinen; null ist für beide ein gültiger Wert. Messwerte in Stabilisierung werden ausgelassen,
zählen aber weiterhin für die Achsenbereiche des Verlaufs. Ältere Dateien markieren sie nicht.

Jeder Messwert hat die Lage, die bei seiner Aufzeichnung gewählt war. Ein Messwert kurz nach einem Wechsel
kann noch Ton aus der vorherigen Lage enthalten; eine Stabilisierungszeit lässt diese Messwerte weg.
Messwerte aus älteren Dateien ohne Lagen werden als #ui[(nicht gesetzt)] gezeigt.

== Daten exportieren <export>

Wählen Sie #ui[Daten exportieren…] im Menü #ui[Datei] (Strg+E), um den Verlauf des gewählten Reiters als
CSV-Datei zu speichern.

- Die Zeiten sind Sekunden seit Beginn des Verlaufs, keine Uhrzeiten.
- Jede Zeile enthält das Lagenkürzel und die Messeinstellungen und ist als #ui[Gültig] oder
  #ui[Stabilisierung] markiert.
- Zeiten ohne gutes Signal haben keine Zeilen.
- Die Amplitude ist leer, wenn sie nicht verfügbar war.
- Die letzte Spalte nennt die Marken von Ereignissen seit der vorigen Zeile, etwa
  #ui[Regulierung: Rücker +2].

Der Algorithmus wird als #ui[Leicht (angepasst)] oder #ui[Vollständig (angepasst)] gekennzeichnet, wenn ein
in diesem Modus verwendeter Messparameter vom Standard abweicht. Kalibrierungsparameter zählen nicht, ebenso
wenig die der Rauschunterdrückung im leichten Modus. Ältere Dateien enthalten diese Information nicht und
werden als #ui[Leicht] oder #ui[Vollständig] exportiert.

Wählen Sie portables CSV (Komma als Trennzeichen, Dezimalpunkt) oder, wenn die Oberfläche deutsch oder
spanisch ist, lokalisiertes CSV (Semikolon als Trennzeichen, Dezimalkomma). Das gewählte Format wird
gespeichert und bei späteren Exporten wiederverwendet, auch nach einem Neustart des Programms. Spaltennamen
und beschreibende Werte folgen der Sprache der Oberfläche; die Lagenkürzel bleiben gleich. Beide Formate
verwenden UTF-8 mit Byte-Reihenfolge-Markierung, damit Excel Umlaute erkennt.

== Gangreservetest <power-reserve>

Der Gangreservetest zeichnet die voll aufgezogene Uhr in einer Lage auf, bis sie stehen
bleibt, und misst, wie lange sie lief und wie sich Gang und Amplitude änderten, während
sich die Zugfeder entspannte. Wählen Sie #ui[Werkzeuge] → #ui[Gangreservetest…]. Er ist
mit einer importierten Audiodatei und während einer geführten Messung nicht verfügbar.

+ Ziehen Sie die Uhr voll auf und legen Sie sie hin.
+ Wählen Sie die #ui[Lage] für den ganzen Test und, falls bekannt, die
  #ui[Nenngangreserve] des Herstellers in Stunden (0, wenn unbekannt). Drücken Sie dann
  #ui[Starten].
+ Lassen Sie Uhr und Mikrofon in Ruhe. Der Test kann Tage dauern: Der Computer bleibt
  wach, und die Sitzung wird alle paar Minuten zur Wiederherstellung gesichert (siehe
  @autosave).

Während des Tests zeigt das Fenster die Laufzeit in großen Ziffern und, mit einer
Nenngangreserve, wie viel davon ungefähr bleibt. Darunter stehen Gang, Amplitude und
Abfallfehler der letzten 5 Minuten und die des Starts. #ui[Aufzeichnen], #ui[Pause],
#ui[Beenden], die Lage und die Kalibrierung sind gesperrt; eine Marke eines Ereignisses
(siehe @marks) pausiert den Abschnitt während des Tests nicht.

Die Uhr ist stehen geblieben, wenn 5 Minuten lang kein Schlag kommt, und der Stillstand
ist der letzte Messwert. Ein kürzerer Signalverlust, ein Geräusch oder ein Stoß ans
Mikrofon, beendet den Test nicht: Das Fenster zeigt, wie lange schon kein Schlag kam.
Kommen nach dem erkannten Stillstand wieder Schläge, geht der Test von selbst weiter, und
#ui[Weiter warten] setzt ihn von Hand fort. #ui[Test beenden…] beendet ihn, bevor die
Uhr stehen bleibt, mit den Ergebnissen der bisherigen Messwerte. Der Verlauf fasst
höchstens 100 Stunden: Läuft die Uhr dann noch, endet der Test mit seinen Ergebnissen.

Die Ergebnisse sind die der Isochronismusprüfungen der Uhrmacher, die die voll
aufgezogene Uhr (0 h) mit der Uhr 24 Stunden später vergleichen:

/ Laufzeit: vom ersten Messwert bis zum Stillstand, verglichen mit der Nenngangreserve,
  wenn angegeben.
/ Start, Nach 24 h, Ende: Gang, Amplitude und Abfallfehler über 10 Minuten gemittelt,
  am Start (nach der Stabilisierungszeit), um 24 Stunden (wenn sie so lange lief) und
  vor dem Stillstand.
/ Isochronismus 0–24 h: wie stark sich Gang und Amplitude in den ersten 24 Stunden
  änderten.
/ Mittlerer Gang: über den ganzen Test, mit der gewonnenen oder verlorenen Zeit.
/ Änderung der Amplitude: Grad pro Stunde in den ersten 24 Stunden.
/ Amplitude unter 200° und 180°: wann die über 10 Minuten gemittelte Amplitude darunter
  fiel. Unter etwa 180° ist der Gang nicht mehr stabil, und das Ende der Gangreserve ist
  nahe.

#ui[Abschließen] schreibt die Ergebnisse in die Notizen des Abschnitts, damit sie in den
Bericht kommen, markiert den Stillstand im Verlauf und schließt den Abschnitt in seinen
Reiter. Der Abschnitt heißt #ui[Gangreserve].

#note[Ein Amplitudenverlust von bis zu etwa 40° in den ersten 24 Stunden ist üblich.
Derselbe Test geht auch von Hand: einen laufenden Abschnitt #ui[Beenden],
#ui[Aufzeichnen] und die Uhr laufen lassen, bis sie stehen bleibt.]

