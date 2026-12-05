#import "../lib.typ": *

= Langzeitmessung <trend>
Die Gangabweichung einer Uhr ändert sich, wenn sich die Zugfeder entspannt
und wenn die Uhr zwischen Lagen wechselt. Die Seite #ui[Verlauf] zeichnet die
Messung über Stunden auf, sodass diese Änderungen sichtbar werden.
#shot("trend.png", [Die Seite Verlauf mit Statistiken und Diagrammen der
aufgezeichneten Messwerte.])
== Aufzeichnung
Alle 2 Sekunden, solange das Signal gut ist, zeichnet das Programm
Gangabweichung, Amplitude und Abfallfehler mit der gewählten Lage auf.
Zeiträume ohne gutes Signal werden ausgelassen.
Die Aufzeichnung beginnt neu, wenn sich eine Einstellung ändert, die die
Ergebnisse beeinflusst: bph, Hebungswinkel, cal, der Audioeingang, die
Abtastrate oder die Option #ui[Leichter Algorithmus]. #ui[Zurücksetzen] startet sie von
Hand neu. Nach 100 Stunden endet die Aufzeichnung.
Ist #ui[BEAT] auf #ui[Schätzung] eingestellt, kann das Programm kurzzeitig
eine andere Schlagzahl erkennen, während die Uhr gedreht wird oder das Signal
schwach ist. Diese Messwerte werden ausgelassen und die Aufzeichnung läuft
weiter. Nur eine geschätzte Schlagzahl, die eine Minute lang abweicht, startet
die Aufzeichnung neu. Bei langen Aufzeichnungen sollte die Schlagzahl von
Hand eingestellt werden.
Während der Kalibrierung wird nichts aufgezeichnet.

== Stabilisierung nach einem Lagenwechsel

Stellen Sie auf der Live-Verlaufsseite die #ui[Stabilisierungszeit (s)] ein
(standardmäßig 0, was sie deaktiviert). Die Einstellung bleibt
zwischen Sitzungen erhalten; Änderungen gelten für den nächsten Countdown.

Wählen Sie die neue Lage zuerst in der Software und bewegen Sie *danach* die
Uhr. Beim Wechsel von einer eingestellten Lage zu einer anderen, auch zu
#ui[ohne], beginnt der Countdown sofort und läuft auch ohne gutes Signal
weiter. Die Rückkehr zu einer zuvor verwendeten Lage startet ihn erneut. Die
erste Auswahl aus #ui[ohne] und eine bereits beim Aufzeichnungsbeginn
eingestellte Lage starten keinen Countdown. #ui[Zurücksetzen] startet oder
verlängert keinen Countdown; ein bereits laufender Countdown läuft weiter.

Messwerte mit gutem Signal während des Countdowns bleiben erhalten, werden
in den Diagrammen hinterlegt und im CSV als #ui[Stabilisierung] markiert.
Sie werden aus der Gesamt- und Lagenstatistik einschließlich Lagenfehler und
Diagramm-Mittelwerten ausgeschlossen. Die Spalte *aktuell* zeigt weiterhin
den letzten Messwert. Aufnahmen speichern die Markierungen; ältere
Programmversionen können sie ignorieren.

== Statistik seit dem Start
Die Tabelle oben zeigt für Gangabweichung (s/t), Amplitude (°) und
Abfallfehler (ms):
- *aktuell*: den letzten Messwert;
- *Mittelw.*: den Mittelwert;
- *Min.* und *Max.*;
- *Spanne*: Max. minus Min.;
- *σ*: die Standardabweichung.

Werden Tick- und Tack-Amplitude getrennt gemessen, erscheinen unter der
Amplitudenzeile zwei eingerückte Zeilen mit denselben Statistiken für jeden
Schlag einzeln.
Darunter zeigt die Seite, wie lange die Aufzeichnung läuft, welchen Anteil
dieser Zeit ein gutes Signal vorlag, und die verwendeten Werte für bph,
Hebungswinkel und cal.
== Statistik pro Lage
Wurde die Lage während der Aufzeichnung eingestellt, zeigt eine zweite
Tabelle für jede Lage die darin verbrachte Zeit sowie die mittlere
Gangabweichung, Amplitude und den mittleren Abfallfehler. Messwerte ohne
eingestellte Lage werden unter #ui[ohne] aufgeführt.
Bei zwei oder mehr Lagen zeigt die Seite den *Lagenfehler*: die größte
Differenz zwischen den mittleren Gangabweichungen der Lagen. Ein kleiner
Lagenfehler bedeutet, dass die Uhr gut reguliert ist.

== Lagenbewertung <positional>

Wählen Sie im Menü #ui[Werkzeuge] #ui[Lagenbewertung…], um die Statistik pro
Lage des Verlaufs mit den Chronometerkriterien der COSC zu vergleichen
(ISO 3159, Werke über 20 mm). Das Fenster bleibt neben dem Hauptfenster
offen. Es zeigt den Verlauf des gewählten Reiters, des Echtzeit-Reiters oder
eines Abschnitts, und wird mit jedem neuen Messwert und beim Wechsel des
Reiters aktualisiert. Eine Aufnahme hat keinen Verlauf und kann daher nicht
bewertet werden.

Die erste Tabelle listet die gemessenen Lagen: die Zeit in jeder Lage, die
mittlere Gangabweichung und ihr σ, die Amplitude (mit Tick und Tack, wenn sie
getrennt gemessen werden) und den Abfallfehler. Eine Lage zählt nur, wenn sie
mindestens 2 Minuten gemessen wurde; kürzere werden mit #ui[zu kurz]
markiert, und nicht gezählte Lagen erscheinen grau. Ein σ über 5 s/d wird als #ui[unruhiger Gang] markiert: der
Mittelwert dieser Lage ist weniger zuverlässig.

Die zweite Tabelle vergleicht die Ergebnisse mit den Grenzen:

#table(
  columns: (2.4fr, 1fr, 2.6fr),
  [*Kriterium*], [*Grenze*], [*Berechnung hier*],
  [Mittlerer täglicher Gang], [−4 / +6 s/d], [Der Mittelwert der mittleren
    Gangabweichungen der Lagen; jede Lage zählt gleich.],
  [Differenz horizontal − vertikal], [−6 / +8 s/d], [Der Mittelwert der
    horizontalen Lagen (DU, DD) minus der Mittelwert der vertikalen (CU, CD,
    CL, CR).],
  [Größte Differenz zwischen den Lagen], [≤ 10 s/d], [Die größte mittlere
    Gangabweichung minus die kleinste.],
)

Die Werte werden so verglichen, wie sie angezeigt werden, auf 0,1 s/d
gerundet, und jeweils als #ui[innerhalb] oder #ui[außerhalb] markiert.

Was bewertet werden kann, hängt von den gemessenen Lagen ab:

- Mit nur einer Lage oder ohne eingestellte Lage wird nur der mittlere
  tägliche Gang bewertet: der dieser Lage oder der aller Messwerte. Die
  anderen Kriterien zeigen #ui[erfordert zwei oder mehr Lagen].
- Mit zwei oder mehr Lagen wird auch die größte Differenz bewertet, und die
  Differenz horizontal − vertikal, wenn mindestens eine horizontale und eine
  vertikale Lage vorliegen. Messwerte ohne Lage werden dann
  #ui[nicht gezählt].

ISO 3159 misst beide horizontalen Lagen und drei vertikale; bei weniger zeigt
das Fenster, wie viele gezählt wurden. Bei mehreren Lagen zeigt es außerdem
zwei Kennwerte, die die Norm nicht begrenzt: den Amplitudenabfall von den
horizontalen zu den vertikalen Lagen und den größten Abfallfehler der Lagen.

#note[Die Bewertung dient nur zur Orientierung und ist keine Zertifizierung.
ISO 3159 prüft ein ungehäustes Werk 15 Tage lang in fünf Lagen und bei drei
Temperaturen mit täglichen Gangwerten. Hier sind die Gangwerte die der
Zeitwaage, und die mittlere und die größte Gangschwankung, die thermische
Variation und die Gangwiederaufnahme können nicht bewertet werden.]

Ein PDF-Bericht enthält die Bewertung auf seiner ersten Seite für jeden
gewählten Abschnitt, der in zwei oder mehr Lagen gemessen wurde (siehe
@files).

Für eine aussagekräftige Bewertung stellen Sie die Lage in der oberen Leiste
ein, bevor Sie die Uhr drehen, verwenden Sie eine Stabilisierungszeit und
messen Sie jede Lage mehrere Minuten lang. #ui[Geführte Messung…] macht das
Schritt für Schritt (siehe @guided).

== Geführte Messung <guided>

Wählen Sie im Menü #ui[Werkzeuge] #ui[Geführte Messung…], um die Uhr in einer
Folge von Lagen zu messen, eine nach der anderen, in einem Abschnitt. Ein
schwebendes Fenster führt Sie hindurch. Dasselbe geht von Hand mit
#ui[Aufzeichnen]/#ui[Pause] und der Lagenauswahl; das Fenster macht es nur
einfacher.

Wählen Sie zuerst:

/ Lagen: eine der Folgen der Tabelle.
/ Zeit pro Lage (min): wie lange jede Lage gemessen wird, ohne
  Stabilisierung; 2 bis 60 Minuten, Standard 5. Mindestens 2 Minuten, damit
  jede Lage in der Lagenbewertung zählt.
/ Stabilisierungszeit (s): die Sekunden, die nach dem Start jeder Lage
  ausgelassen werden. Es ist die Stabilisierungszeit der Verlaufsseite und
  wird auch dort geändert. Ist die Stabilisierung aus, werden 30 s
  empfohlen.

#table(
  columns: (1.6fr, 2fr),
  [*Folge*], [*Lagen, in dieser Reihenfolge*],
  [2 Lagen], [DU, CD],
  [3 Lagen (Werkstatt)], [DU, CD, CL],
  [5 Lagen (COSC, ISO 3159)], [DU, DD, CU, CD, CL],
  [6 Lagen], [DU, DD, CU, CD, CL, CR],
)

#ui[Starten] wählt den Echtzeit-Reiter, in dem die Messung verfolgt werden
kann. Das Fenster zeigt die Gesamtzeit und welcher Abschnitt verwendet wird. Die
Messung wird im laufenden Abschnitt aufgezeichnet, wenn er leer ist: keine
Messwerte, keine Aufnahmen und keine Notizen. Sonst wird dieser Abschnitt in
seinen Reiter geschlossen, und ein neuer Abschnitt beginnt. Die erste Zeile
der Notizen des Abschnitts beschreibt die Messung. Das Programm merkt sich
Ihre Auswahl.

Dann, für jede Lage:

1. Das Fenster zeigt die Lage, und das Programm stellt sie in der oberen
  Leiste ein. Der Abschnitt wartet: nichts wird aufgezeichnet.
2. Legen oder drehen Sie die Uhr und drücken Sie #ui[Messung jetzt starten].
  Es gibt kein automatisches Weiter: das Programm wartet immer auf Sie.
3. Die Stabilisierungszeit läuft, dann die Messzeit. Der Countdown folgt den
  Messwerten der Lage, derselben Zeit, die die Lagenbewertung zählt: ohne
  Signal läuft die Zeit nicht weiter, und das Fenster zeigt es an. Lassen
  Sie die Uhr ungestört.
4. Ist die Zeit erreicht, wartet der Abschnitt wieder, und das Fenster kommt
  mit der nächsten Lage nach vorn; #ui[Messung jetzt starten] hat den Fokus,
  sodass die Eingabetaste sie startet.

Nach der letzten Lage zeigt das Fenster die Lagenbewertung des Abschnitts
(siehe @positional). #ui[Schließen] schließt den Abschnitt in seinen Reiter;
ein PDF-Bericht zeigt die Bewertung auf seiner ersten Seite.

Während die Messung läuft, sind #ui[Aufzeichnen]/#ui[Pause], die Lagenauswahl
des Echtzeit-Reiters, die Kalibrierung und #ui[Audiodatei importieren…]
gesperrt. Aufnahmen können weiter gemacht werden. #ui[Beenden…] fragt
zuerst, behält dann die bereits gemessenen Lagen im Abschnitt und schließt
ihn in seinen Reiter; das Schließen des Fensters tut dasselbe. Beginnt der
Verlauf neu, weil sich eine Einstellung der Messung ändert oder
#ui[Zurücksetzen] gedrückt wird, endet die Messung, und die gemessenen Lagen
sind verloren. Mit einer importierten Aufnahme ist die geführte Messung
nicht verfügbar, da ihre Lagen die einer echten Uhr sind. Eine Lage kann
innerhalb derselben Messung nicht erneut gemessen werden: beginnen Sie eine
neue.
== Diagramme
Unten teilen sich drei Diagramme eine Zeitachse: Gangabweichung, Amplitude
und Abfallfehler. Jedes zeigt eine gestrichelte Linie für den Mittelwert,
wenn dieser im sichtbaren Bereich liegt. Eine senkrechte Linie mit dem
Lagenkürzel (DU, DD, ...) markiert jeden Lagenwechsel. Die Bedienelemente
unten auf der Seite legen fest:
/ Gangabweichung: den vertikalen Bereich des Gangabweichungs-Diagramms:
  #ui[Auto], #ui[±10 s/t] oder #ui[±50 s/t].
/ Abfallfehler: #ui[Alle] skaliert den Abfallfehler automatisch; < 1 ms und
  < 2 ms legen die Obergrenze fest. Größere Werte erscheinen am Rand; Daten
  und Statistiken bleiben unverändert. Die Einstellung gilt auch für Korrelationen.
/ Zeige: den angezeigten Zeitraum: #ui[Alle], #ui[Letzte Std.],
  #ui[Letzte 6 Std.] oder #ui[Letzte 24 Std.].

== Einen Zeitraum löschen

Ein Zeitraum mit schlechten Messwerten, etwa durch Störgeräusche, eine
schlechte Abnahme oder die Minuten, in denen die Uhr neu gelegt wird, lässt
sich aus dem Verlauf herausschneiden, ohne den Rest der Messung zu verlieren.
Ziehen Sie über die Diagramme, in beliebiger Richtung und Höhe: der Zeitraum
wird in allen drei Diagrammen zugleich schattiert, und die Zeile unter der
Seite zeigt seine Zeiten und wie viele Messwerte er enthält. Auch ein
Zeitraum ohne Messwerte, eine Stille, kann gewählt werden. Ein Klick oder
#ui[Esc] hebt die Auswahl auf; das Ziehen allein löscht nichts.

#ui[Ausgewählten Zeitraum löschen] fragt zuerst nach, mit dem Zeitraum und
der Zahl der Messwerte, und schneidet ihn dann heraus. Die späteren Messwerte
rücken um seine Länge nach vorn, sodass beide Teile ohne Lücke
aneinanderschließen, und die Aufzeichnung wird um diese Zeit kürzer. Die
Statistik, die Statistik pro Lage, die Lagenbewertung, die Korrelationen, die
exportierten Daten und der PDF-Bericht werden aus den übrigen Messwerten neu
berechnet, mit denselben Regeln (Messwerte in Stabilisierung und ohne
Amplitude zählen weiterhin nicht). bph, Hebungswinkel, Kalibrierung und die
Werte in der Ergebnisleiste ändern sich nicht. Auf der Live-Registerkarte geht
die Aufzeichnung nach der Verbindungsstelle weiter.

Es gibt kein Rückgängigmachen. Die Sitzungsdatei ändert sich erst beim
Speichern; nach dem Speichern und erneuten Öffnen bleibt der Schnitt
erhalten. Während der Kalibrierung und einer geführten Messung ist das
Löschen nicht möglich.

== Korrelationen

Die Seite #ui[Korrelationen] verwendet dieselben aufgezeichneten Messwerte.
Die drei Streudiagramme zeigen Amplitude → Gangabweichung, Abfallfehler →
Gangabweichung und Abfallfehler → Amplitude. Die Punkte werden nicht
verbunden; ein Zusammenhang beweist keine Ursache. Der Lagenfilter zeigt alle
Lagen als getrennte Reihen oder eine einzelne Lage. Farben und Symbole sind
in allen Diagrammen gleich. #ui[(nicht gesetzt)] bezeichnet eine unbekannte,
keine weitere physische Lage.

#shot("correlations.png", [Die Seite Korrelationen mit ihren drei
Streudiagrammen und dem Lagenfilter.])

Der Zeitraum #ui[Zeige] und die Achsenbereiche werden unabhängig vom
Lagenfilter mit Verlauf geteilt. Werte außerhalb dieser Bereiche erscheinen
am Rand. Ein Hinweis beim Überfahren eines Punkts zeigt die vergangene Zeit,
aufgezeichnete Lage und verfügbaren Werte. Ein Messwert ohne Amplitude kann
im Diagramm Abfallfehler → Gangabweichung erscheinen; null ist für beide
Werte gültig. Als Stabilisierung markierte Messwerte werden ausgeschlossen,
beeinflussen aber weiterhin die Achsenbereiche von Verlauf. In alten Dateien
ohne solche Markierungen lassen sie sich nicht identifizieren. Werte mit nur
Gangabweichung werden nicht im Verlauf aufgezeichnet.

Jeder Messwert behält die bei der Aufzeichnung gewählte Lage. Der Verlauf
speichert nicht den Beginn des Audiofensters des Detektors; Fenster über
einen Lagenwechsel lassen sich daher nicht zuverlässig erkennen oder
ausschließen. Alte Dateien ohne aufgezeichnete Lagen werden als
#ui[(nicht gesetzt)] dargestellt; Dateien ohne Verlauf enthalten keine
Korrelationspunkte.

== Daten exportieren

Wählen Sie im Menü #ui[Datei] #ui[Daten exportieren…], um die
Verlaufsdaten der aktiven Registerkarte zu speichern. Die Zeitwerte sind die
verstrichenen Sekunden seit Beginn der Aufzeichnung, keine Uhrzeiten. Die
Datei enthält Lagenkürzel und Messeinstellungen. Aufgezeichnet werden nur
Messwerte mit gutem Signal, daher erscheinen ausgelassene Zeiträume als
Lücken; die Zeilen sind als gültig oder in Stabilisierung markiert. Ist keine Amplitude
verfügbar, bleibt das Feld leer.

Der Algorithmus wird als #ui[Leicht (angepasst)] oder #ui[Vollständig
(angepasst)] gekennzeichnet, wenn ein in diesem Modus verwendeter
Messparameter vom Standard abweicht. Kalibrierungsparameter zählen nicht,
ebenso wenig Rauschunterdrückungsparameter im leichten Modus. Aufnahmen
bewahren diese Information; ältere Aufnahmen ohne sie werden als #ui[Leicht]
oder #ui[Vollständig] exportiert.

Im Speicherdialog können Sie zwischen portablem CSV (Komma als Trennzeichen,
Dezimalpunkt) und lokalisiertem CSV (Semikolon als Trennzeichen,
Dezimalkomma) wählen. Das lokalisierte Format wird nur angezeigt, wenn die
Oberflächensprache Deutsch oder Spanisch ist. Die Auswahl wird gespeichert
und bei späteren Exporten, auch nach einem Programmneustart, wiederverwendet.
Spaltennamen und beschreibende Werte richten sich nach der
Oberflächensprache; die Lagenkürzel bleiben unverändert.
Beide Formate verwenden UTF-8 mit Byte-Reihenfolge-Markierung, damit Excel
Sonderzeichen erkennt.

== Gangreserve messen
1. Die Uhr voll aufziehen und die Lage einstellen.
2. Die Messung starten und die Uhr ungestört liegen lassen.
3. Nach einigen Stunden zurückkehren. Das Amplitudendiagramm zeigt, wie die
  Amplitude mit dem Ablaufen der Zugfeder sinkt, und das
  Gangabweichungs-Diagramm zeigt, wie die Gangabweichung ihr folgt.
4. Eine Aufnahme machen und speichern. Die Daten des Verlaufs werden mit
  gespeichert.
#note[*Vor dem Ändern von Einstellungen:* Erstellen und speichern Sie eine Aufnahme, wenn die aktuelle Verlaufsaufzeichnung erhalten bleiben soll. Änderungen an bph, Hebungswinkel, cal, Audioeingang, Abtastrate oder Algorithmuseinstellungen setzen die Verlaufsdaten zurück. Für lange Aufzeichnungen die bekannte Schlagzahl eingeben, anstatt sich auf die automatische Erkennung zu verlassen.]
