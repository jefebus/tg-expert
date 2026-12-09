#import "../lib.typ": *

= Der Messalgorithmus <algorithm>

Dieses Kapitel ist für alle, die wissen möchten, wie die Messwerte entstehen, oder die Erkennung anpassen
müssen. Für alltägliche Messungen brauchen Sie es nicht.

tg-expert nutzt das Geräusch der Hemmung, um Gangabweichung, Abfallfehler und Amplitude zu messen. Es
vergleicht mehrere Schläge, um Tick und Tack zu unterscheiden. Ihre Geräusche müssen sich deutlich genug
wiederholen; ein guter Mikrofonkontakt hilft daher oft mehr als geänderte Algorithmuseinstellungen.

== Wie die Messung entsteht

=== Das gemessene Signal

Vor der Messung filtert das Programm langsame Schwingungen heraus und bildet eine Hüllkurve, die die Geräusche
jedes Schlags hervorhebt. Der Vollmodus entfernt außerdem ungewöhnlich energiereiche Passagen, um Störungen zu
verringern. Die Rauschunterdrückung kann eine Störung nicht von selbst von einem sehr kräftigen Tick
unterscheiden: Verschwinden echte Schläge, prüfen Sie ihre Schwelle.

Die Erkennung vergleicht das Signal mit zeitlich verschobenen Kopien, um eine regelmäßige Wiederholung zu
finden. Ein lauterer Ton ergibt nicht unbedingt eine bessere Messung.

=== Schlagzahl und Gangabweichung

Die gemessene Periode ist ein vollständiger *Tick-zu-Tick*-Zyklus: *7200/bph Sekunden*. Der mittlere Abstand
benachbarter Schläge ist die Hälfte, *3600/bph Sekunden*. Bei 14400 bph dauert der Zyklus zum Beispiel 500 ms,
mit durchschnittlich 250 ms zwischen Tick und Tack.

Wenn Sie die Schlagzahl des Werks kennen, wählen Sie sie, damit das Programm nahe dieser Periode sucht.
#ui[auto] schätzt den Rhythmus und ordnet ihn der nächstgelegenen Voreinstellung zu. Vergleichen Sie ein
unerwartetes Ergebnis mit den Daten der Uhr: Auch eine stabile Schätzung kann dem falschen Rhythmus
entsprechen. Die mit \~ markierte Schätzung ändert die gewählte Schlagzahl nicht.

RATE zeigt, wie viel die Uhr gegenüber diesem Nennrhythmus vor- oder nachgeht. Der Wert hängt auch von der
Genauigkeit des Soundkartentakts ab; @calibration erklärt, wie sie korrigiert wird.

Der Vollmodus analysiert die letzten 2, 4, 8 und 16 Sekunden Ton, der leichte Modus die letzten 1, 2, 4 und 8.
Die Ergebnisse werden nach Stabilität ausgewählt. Warten Sie nach geänderten Einstellungen, bis sich diese
Fenster wieder gefüllt haben.

=== Signalformen und Abfallfehler

Die Signalformen vereinen viele Zyklen in einem Bild. Vor der Mittelung werden die höchsten Werte jeder Position
verworfen, um einzelne Stöße abzuschwächen. Die Anzeige stellt einen typischen Klang dar, nicht die Aufzeichnung
eines einzelnen Ticks.

Der Tack wird nahe der Mitte dieses Zyklus gesucht. Ungleiche Intervalle von Tick zu Tack und von Tack zu Tick
ergeben den Abfallfehler. Eine breitere Suche kann bei tatsächlich ungleichen Schlägen helfen, korrigiert aber
kein gleichmäßiges Vor- oder Nachgehen.

=== Amplitude und Punkte im Gangdiagramm

Die Amplitude wird aus der akustischen Hebungszeit und dem gewählten Hebungswinkel geschätzt, der zum Werk passen
muss. Der Detektor prüft, dass die Schätzungen für Tick und Tack über dem Minimum und unter 360° liegen und nicht
zu stark voneinander abweichen. Trotzdem beweist eine plausible Zahl nicht, dass die richtigen Impulse erkannt
wurden.

Erkannte Hebungszeiten verfeinern auch B.E. und die Zeitpunkte der Punkte im Gangdiagramm. Ohne Amplitude wird
trotzdem ein vorläufiger Abfallfehler gezeigt. Lassen sich Tick und Tack nicht trennen, ist die Periode aber
stabil, wird RATE weiterhin aktualisiert ("Nur Gang"), ohne Abfallfehler, Amplitude oder neue Punkte.

Die Punkte werden einzeln gesucht. Daher können einige fehlen, obwohl der Rhythmus erkannt ist, besonders bevor um
einen Schlag genügend Ton verfügbar ist.

== Vollmodus und leichter Modus <modes>

Der Vollmodus ist der Standard und die übliche Wahl. Der leichte Modus verringert die Rechenlast und liefert früher
Messwerte, ist aber meist weniger stabil und störanfälliger: Er verarbeitet die Hälfte der Samples und lässt die
Rauschunterdrückung aus.

Um den Modus zu wechseln, markieren Sie #ui[Leichter Algorithmus] auf dem Reiter #ui[Grundlegend] der
#ui[Algorithmuskonfiguration…] oder heben Sie die Markierung auf. Im leichten Modus sind die drei Regler der
Rauschunterdrückung inaktiv, behalten aber ihre Werte.

== Konfigurationsparameter <algorithm-configuration>

#note(color: orange)[*Für erfahrene Benutzer:* Ändern Sie Algorithmusparameter nur, wenn Sie verstehen, was sie
steuern und wie sie die Erkennung beeinflussen. Andernfalls lassen Sie die Standardwerte stehen. Änderungen nach
Versuch und Irrtum können falsche Messwerte liefern, die trotzdem plausibel aussehen.]

=== Dialog, Ebenen und Anwenden von Änderungen

Öffnen Sie #ui[Algorithmuskonfiguration…] im Menü #ui[Einstellungen]. Unter #ui[Grundlegend] wählen Sie den
leichten Modus; #ui[Fortgeschritten] zeigt die sechs nützlichsten Werkeinstellungen. Um eine bestimmte Stufe zu
untersuchen, ergänzt #ui[Experteneinstellungen anzeigen] sechzehn weitere unter denselben Überschriften. Das
Einblenden ändert keine Werte und wendet keine an.

Sie können jede Gruppe einklappen; halten Sie den Mauszeiger über einen Parameter oder setzen Sie den Fokus auf
seinen Regler, um Hilfe und Standardwert zu sehen. Vom Standard abweichende Werte sind zur leichteren Kontrolle
hervorgehoben. Schlagzahl und Hebungswinkel bleiben in der oberen Leiste, die Abtastrate in den
Audioeinstellungen. #ui[Kalibrierung] hat einen eigenen Reiter, beschrieben in @calibration-parameters.

- #ui[Anwenden] wendet Änderungen an und speichert sie; der Dialog bleibt offen.
- #ui[Speichern] wendet sie ebenfalls an und speichert sie, schließt dann aber den Dialog.
- #ui[Standardwerte wiederherstellen] setzt die Werkeinstellungen und den Modus zurück. Die
  Kalibrierungseinstellungen werden nur bei aktivierter Bearbeitung zurückgesetzt. Angewendet wird das erst, wenn
  Sie #ui[Anwenden] oder #ui[Speichern] wählen.
- #ui[Abbrechen] verwirft nicht angewendete Änderungen, macht aber ein früheres #ui[Anwenden] nicht rückgängig.

#note[Das Anwenden von Änderungen startet die Analyse neu und löscht den Verlauf des laufenden Abschnitts. Um ihn zu
behalten, drücken Sie zuerst #ui[Beenden]: Der Abschnitt kommt dann in einen eigenen Reiter. Um nur Messwerte zu
vergleichen, machen Sie eine Aufnahme.]

Lässt sich die Konfiguration nicht speichern, erscheint ein Fehler, und die Änderungen werden nicht angewendet.

=== Einheiten, Bereiche und gespeicherte Werte

In den Tabellen finden Sie den ursprünglichen Wert und den Einstellbereich. Achten Sie besonders auf *± ms*: 20
bedeutet 20 ms auf jeder Seite, nicht eine Suche von insgesamt 20 ms. Ohne ± beschreiben Millisekunden die Länge
eines Fensters oder Segments. *×* ist ein Faktor; jeder Prozentsatz bezieht sich auf die verglichene Größe. Die
Amplitude steht in Grad, die Kalibrierung verwendet auch Sekunden und s/d. Alle Zahlen verwenden einen
Dezimalpunkt.

Ein Wert im erlaubten Bereich reicht nicht immer: Nach der Umrechnung in Samples müssen die Fenster in den
verfügbaren Ton passen. Das Programm prüft, dass mindestens ein Rauschreferenzabschnitt und Platz für die Glättung
bleiben und dass die Kalibrierungspositionen in der Mitte der gefalteten Sekunde geordnet sind.

Die Einstellungsdatei speichert Änderungen unter `[algorithm]` mit den Schlüsseln aus den Tabellen. Kehrt ein
Parameter zu seinem Standardwert zurück, wird sein Eintrag entfernt, sodass nur Anpassungen bleiben. Gültige ältere
Werte und unbekannte Schlüssel bleiben erhalten. Ein ungültiger älterer Wert löst eine Warnung aus, und gemessen wird
mit dem Standardwert. Das Speichern von Werkeinstellungen überschreibt keine gesperrten, unbearbeiteten
Kalibrierungswerte.

=== Fortgeschrittene Werkeinstellungen

#table(
  columns: (2.8fr, 1.2fr, 0.65fr, 0.95fr),
  table.header([Parameter], [Schlüssel in der Datei], [Standard], [Bereich]),
  [Grenzfrequenz für Audio und Hüllkurve (Hz)], [`filter`], [3000], [500–5000],
  [Rauschunterdrückungsschwelle (× Referenz)], [`noise_threshold`], [2], [1–3],
  [Halbbreite der Periodensuche (± ms)], [`guess_search`], [20], [10–30],
  [Suchhalbbreite für den Gegenschlag (± ms)], [`be_search`], [20], [10–30],
  [Stärke der Amplitudenglättung (%)], [`amp_smooth_strength`], [85], [0–100],
  [Minimal akzeptierte Unruhamplitude (°)], [`amp_min`], [135], [90–135],
)

/ Grenzfrequenz für Audio und Hüllkurve:
  Nimmt das Mikrofon langsame Schwingungen auf, kann eine höhere Grenzfrequenz
  helfen, sie zu unterdrücken und feinere Hüllkurvendetails zu erhalten.
  Audio-Hochpass und Hüllkurven-Tiefpass nutzen denselben Wert; er ist
  kein Lautstärkeregler.
/ Rauschunterdrückungsschwelle:
  Im Vollmodus werden Passagen stummgeschaltet, deren Energie dieses
  Vielfache der Referenz überschreitet. Verschwinden kräftige echte Ticks,
  versuchen Sie einen höheren Wert: *Höher schaltet weniger stumm*.
  Niedrigere Werte verstärken die Unterdrückung. Es gibt keine unabhängige
  Aus-Option; im leichten Modus wirkt der Regler nicht.
/ Halbbreite der Periodensuche:
  Gibt Spielraum für eine Uhr, deren Periode vom Nominalwert abweicht.
  Bei gewählter Schlagzahl liegt die Mitte bei 7200/bph Sekunden: Mit 14400 bph
  und ±20 ms wird von 480 bis 520 ms gesucht, nicht von 230 bis 270.
  Erweitern Sie den Bereich, wenn der echte Zyklus außerhalb liegt.
  Er wird auch mit #ui[auto] zum Prüfen der Kandidaten verwendet.
/ Suchhalbbreite für den Gegenschlag:
  Tack wird nahe der Mitte des gemessenen Zyklus gesucht. Mehr Spielraum
  kann bei tatsächlich ungleichen Tick/Tack-Abständen helfen, erlaubt
  aber auch ein fremdes Maximum und damit einen falschen Abfallfehler.
  Gleichmäßiger Vor- oder Nachgang ist kein Grund für eine Erweiterung.
/ Stärke der Amplitudenglättung:
  Steuert die Glättung vor der Suche nach Hebungsimpulsen. Bei 0% wird
  die ungeglättete Signalform verwendet; 100% ist die volle Glättung.
  Höhere Werte können Welligkeit verringern, aber auch nahe Merkmale
  verbinden, etwa ein kurzes Auslösegeräusch mit dem folgenden Impuls: Die
  Hebung beginnt dann bei diesem Schlag zu spät, was seine Amplitude und den
  Abfallfehler erhöht.
/ Minimal akzeptierte Unruhamplitude:
  Für ein tatsächlich amplitudenarmes Uhrwerk können Sie den Wert senken.
  Tick- und Tack-Schätzung müssen ihn beide überschreiten; niedrigere Werte
  verbessern nicht die Impulserkennung. Bei Bedarf erweitert sich die
  Tick/Tack-Ansicht nach links für das gewählte Minimum; die Hervorhebungen
  der vollen Periode folgen ihr. Das verändert die Darstellung, bestätigt
  aber keine korrekte Erkennung.

=== Experteneinstellungen für das Werk

#table(
  columns: (2.8fr, 1.2fr, 0.65fr, 0.95fr),
  table.header([Parameter], [Schlüssel in der Datei], [Standard], [Bereich]),
  [Rauschenergiefenster (ms)], [`noise_window`], [20], [10–30],
  [Länge des Rauschreferenzabschnitts (ms)], [`noise_segment`], [500], [300–700],
  [Halbbreite der Periodenverfeinerung (± ms)], [`period_refine`], [20], [10–30],
  [Mindestmaximum der kürzeren Periode (%)], [`harmonic`], [90], [80–100],
  [Prüfschwelle für Doppelauslösung (%)], [`double_trigger`], [20], [10–30],
  [Glättung der Tick/Tack-Ausrichtung (ms)], [`tic_smoothing`], [0.5], [0.1–1],
  [Verworfene hohe Samples je Phasenintervall (%)], [`trim`], [20], [10–30],
  [Halbbreite der Spurereignissuche (± ms)], [`event_search`], [20], [10–30],
  [Amplitudenglättungsfenster (ms)], [`amp_smoothing`], [1], [0.5–2],
  [Schwelle der letzten Impulsgruppe (% des Maximums)], [`amp_fall_threshold`], [75], [5–90],
  [Anfangsschwelle des Hebungsimpulses (% des Maximums)], [`amp_initial`], [1], [0.1–5],
  [Hintergrundfaktor für Hebungsimpulse (×)], [`amp_noise`], [1.4], [1.2–2],
  [Höchstschwelle des Hebungsimpulses (% des Maximums)], [`amp_limit`], [20], [10–30],
  [Maximaler Tick/Tack-Amplitudenunterschied (°)], [`amp_difference`], [60], [60–100],
  [Stille nach einem einzelnen Anfangsgeräusch (ms)], [`amp_onset_gap`], [1], [0.2–5],
  [Kürzestes Anfangsgeräusch des Hebungsimpulses (% der kürzesten Hebung)], [`amp_onset_burst`], [40], [0–80],
)

/ Rauschenergiefenster:
  So viel Audio geht in jede lokale Energiemessung ein. Ein längeres
  Fenster lässt einen kurzen Stoß über mehr Zeit wirken. Betrachten Sie
  es zusammen mit der Rauschschwelle, wenn Sie stummgeschaltete Passagen
  untersuchen; es arbeitet nur im Vollmodus.
/ Länge des Rauschreferenzabschnitts:
  Die Referenz ist keine mittlere Mikrofonlautstärke: Jeder Abschnitt
  liefert seine höchste lokale Energie, danach wird der Median dieser
  Maxima genommen. Längere Abschnitte liefern weniger Referenzmessungen
  je Block. Wie die übrigen Rauschregler wirkt dieser nicht im leichten Modus.
/ Halbbreite der Periodenverfeinerung:
  Nach dem Finden der Periode sucht das Programm spätere Korrelationsmaxima
  nahe ihren erwarteten Positionen, um die Messung zu verfeinern.
  Dieser Spielraum gehört zu jener zweiten Suche. Erweitern hilft, wenn
  das richtige Maximum außerhalb liegt; sonst kann ein benachbartes gewählt werden.
/ Mindestmaximum der kürzeren Periode:
  Macht mit #ui[auto] die Wahl einer kürzeren Periode strenger oder
  großzügiger. Ihr Korrelationsmaximum muss diesen Anteil des ursprünglichen
  Maximums überschreiten. Ein höherer Prozentsatz lässt weniger kurze
  Kandidaten zu. Verglichen werden Korrelationsmaxima, keine Mikrofonlautstärken.
/ Prüfschwelle für Doppelauslösung:
  Hilft zu entscheiden, ob eine doppelte Periode geprüft werden soll.
  Die Korrelation nahe der 1.5-fachen Kandidatenperiode wird mit der
  Korrelation bei dieser Periode verglichen. Liegt das Verhältnis unter
  der Schwelle, wird die doppelte Periode geprüft. Erhöhen macht diese
  Prüfung wahrscheinlicher, setzt aber keine zweite Lautstärkeschwelle.
  Dieser und der vorige Regler wirken auch auf die mit \~ markierte
  Schätzung, nicht auf die Hauptsuche um die gewählte Schlagzahl.
/ Glättung der Tick/Tack-Ausrichtung:
  Vor der Wahl der Zeitreferenz wird die kombinierte Tick/Tack-Hüllkurve
  geglättet. Stärkere Glättung entfernt feine Details, kann aber den
  Ausrichtungspunkt verschieben. Ein saubereres Bild allein ist kein
  Grund, sie zu erhöhen.
/ Verworfene hohe Samples je Phasenintervall:
  Für die repräsentative Signalform werden vor der Mittelung die höchsten
  Samples jeder Position entfernt. Höhere Prozentsätze reduzieren einzelne
  Stöße, geben aber auch ungewöhnlich lauten Schlägen weniger Gewicht.
  Die verworfene Anzahl wird aufgerundet; selbst bei wenigen Samples
  bleibt mindestens eines erhalten.
/ Halbbreite der Spurereignissuche:
  Fehlen Punkte, kann mehr Spielraum um jeden erwarteten Schlag sie
  wiederfinden. Dabei kann auch ein anderes akustisches Merkmal desselben
  Ticks gewählt werden. Dieser Regler betrifft einzelne Diagrammpunkte,
  nicht die anfängliche Periodensuche.
/ Amplitudenglättungsfenster:
  Der Detektor sucht Impulse in einer geglätteten Signalform. Ein breiteres
  Fenster kann Welligkeit entfernen, aber nahe Merkmale auch zusammenführen
  und ihre Erkennung erschweren.
/ Schwelle der letzten Impulsgruppe:
  Jede zusammenhängende Impulsgruppe nahe einem Schlag wird durch diesen
  Prozentsatz ihres Maximums begrenzt. Berücksichtigt werden nur Gruppen, die
  eine Hebungszeit im zulässigen Amplitudenbereich (von der Mindestamplitude
  bis 360°) beenden können; je Schlag werden bis zu vier der stärksten davon
  behalten, und Gruppen, die schwächer als dieser Prozentsatz der stärksten
  sind, werden ignoriert. Verwendet werden die Tick- und
  Tack-Gruppen, deren Amplituden im zulässigen Bereich am besten
  übereinstimmen; das erste lokale Maximum jeder Gruppe ist der Endpunkt der
  Amplitudenmessung. So bleibt die Messung richtig, wenn der letzte Impuls
  leiser als das vorausgehende Hebungsgeräusch ist oder ein doppeltes Maximum
  hat. Eine Gruppe, die schwächer als ein Viertel des stärksten Geräuschs
  ihres Schlags ist, wird nie verwendet, damit Rauschen vor dem Schlag nicht
  als letzter Impuls gilt; und Hebungsimpulse, die einen Abfallfehler über
  der Suchhalbbreite für den Gegenschlag ergäben, werden verworfen, sodass die
  Suche mit einer höheren Schwelle weitergeht. Ein kleinerer Wert kann benachbarte Geräusche verbinden, ein höherer
  ein frühes Maximum ausschließen. Lässt sich im Suchfenster keine Gruppe
  trennen, ist die Amplitude nicht verfügbar.
/ Anfangsschwelle des Hebungsimpulses:
  Der Ausgangspunkt der Suche ist dieser Anteil des stärksten geglätteten
  Signalformmaximums. Er wird nicht immer verwendet: Liefert die
  Hintergrundberechnung einen höheren Wert, beginnt die Suche dort.
/ Hintergrundfaktor für Hebungsimpulse:
  Der geschätzte Hintergrund wird mit diesem Wert zur Erkennungsschwelle
  multipliziert. Erhöhen erschwert die Annahme schwacher Merkmale als
  Hebungsimpulse; das aufgenommene Signal wird dadurch nicht stärker.
/ Höchstschwelle des Hebungsimpulses:
  Die Suche versucht steigende Schwellen bis zu diesem Anteil des Maximums.
  Eine höhere Grenze erlaubt Versuche mit höheren Schwellen, keine höhere
  maximale Amplitude. Erreicht die Anfangsschwelle bereits die Grenze,
  werden keine Versuche mit niedrigerer Schwelle durchgeführt.
/ Maximaler Tick/Tack-Amplitudenunterschied:
  Für die Annahme des Paars muss der Unterschied seiner Amplituden kleiner
  als diese Grenze sein. Erhöhen erlaubt mehr Abweichung, macht die
  Schätzungen aber nicht genauer. Auch ein akzeptiertes Paar kann aus
  falsch erkannten Impulsen stammen.
/ Stille nach einem einzelnen Anfangsgeräusch und kürzestes Anfangsgeräusch:
  Auslösung und Impuls sind ein zusammenhängendes Geräusch. Ein kurzes
  Geräusch vor dem Schlag, das auf den Hintergrundpegel zurückfällt, etwa
  ein Störknacken, ist nicht der Beginn der Hebung. Dauert das als Beginn
  gefundene Geräusch kürzer als der angegebene Anteil der kürzesten
  möglichen Hebungszeit (der einer Amplitude von 360°) und folgt ihm die
  angegebene Stille, wird es übersprungen und der Beginn danach gesucht.
  Nur die Dauer des Anfangsgeräuschs zählt, nicht die Lautstärke späterer
  Geräusche: Die Stille vor dem lauten Abfall einer Taschen- oder
  Tischuhr spielt keine Rolle. Bleibt nach dem Überspringen keine
  annehmbare Amplitude, wird der Beginn so verwendet, wie er gefunden
  wurde. 0% schaltet dies ab; ein höherer Anteil kann eine schwache, aber
  echte Auslösung überspringen, auf die eine Stille folgt.

=== Kalibrierungseinstellungen <calibration-parameters>

Normalerweise müssen Sie diese Werte nicht ändern. Falls doch, beenden Sie zuerst die Kalibrierung. Auf dem Reiter
#ui[Kalibrierung] gibt #ui[Kalibrierungseinstellungen bearbeiten (Experte)] die sechs Regler frei. Wird die
Markierung aufgehoben, sind sie gesperrt, ohne dass Änderungen verworfen oder angewendet werden. Lassen Sie die
Bearbeitung aktiviert, wenn #ui[Standardwerte wiederherstellen] auch diese Regler einschließen soll.

Diese Einstellungen gehören zur Quarzreferenz, nicht zum Werk, das Sie danach messen. Die Referenz tickt weiterhin
einmal pro Sekunde; das Programm fasst diese Geräusche in einer einsekündigen Signalform zusammen und verfolgt ihre
zeitliche Drift, um den Wert cal zu berechnen. Prüfen Sie Platzierung und Störgeräusche (siehe @calibration), bevor
Sie hier etwas anpassen.

#table(
  columns: (2.8fr, 1.2fr, 0.65fr, 0.95fr),
  table.header([Parameter], [Schlüssel in der Datei], [Standard], [Bereich]),
  [Anzahl der Beobachtungen], [`cal_count`], [900], [300–3600],
  [Kalibrierungsflankenschwelle (%)], [`cal_edge`], [5], [3–10],
  [Mindestabstand der Beobachtungen (s)], [`cal_interval`], [0.9], [0.5–2],
  [Akzeptanzgenauigkeit der Anpassung (s/d)], [`cal_precision`], [0.1], [0.1–0.5],
  [Untere Position in der gefalteten Sekunde (%)], [`cal_lock_low`], [40], [35–45],
  [Obere Position in der gefalteten Sekunde (%)], [`cal_lock_high`], [60], [55–65],
)

/ Anzahl der Beobachtungen:
  So viele gültige Beobachtungen werden vor der Anpassung gesammelt.
  Es ist keine Dauer in Sekunden: Eine höhere Anzahl erfordert meist,
  die Referenz länger ungestört liegen zu lassen.
/ Kalibrierungsflankenschwelle:
  Hilft, den Beginn des Referenzimpulses zu finden. Zum umgebenden
  Hintergrundmaximum wird dieser Anteil des Abstands zum gefalteten
  Impulsmaximum addiert. Die Schwelle ist weder eine absolute
  Mikrofonlautstärke noch eine Position innerhalb der Sekunde.
/ Mindestabstand der Beobachtungen:
  Verhindert die Annahme zu dicht aufeinanderfolgender Beobachtungen.
  Seit der vorigen muss mehr als diese Zeit vergangen sein. Das garantiert
  keinen entsprechenden Aktualisierungstakt: Fehlende Impulse oder ein
  längerer Abstand verlängern das Sammeln.
/ Akzeptanzgenauigkeit der Anpassung:
  So viel Unsicherheit darf die Kalibrierung zur Annahme haben.
  Der berechnete Wert muss darunter liegen, in s/d. Erhöhen erlaubt
  eine weniger genaue Anpassung, verbessert aber weder die Referenz
  noch bestimmt es den Wert cal.
/ Untere Position in der gefalteten Sekunde:
  Beginnt den Bereich, in dem das Referenzmaximum liegen darf; die
  gewählte steigende Flanke muss nach dieser Position kommen. Die üblichen
  40% bedeuten 400 ms innerhalb der einsekündigen Signalform, keinen
  Beobachtungsabstand.
/ Obere Position in der gefalteten Sekunde:
  Schließt den erlaubten Bereich für das Referenzmaximum. Die
  voreingestellten 60% entsprechen 600 ms innerhalb der einsekündigen
  Signalform. Zusammen mit der unteren Grenze beschreibt dies die
  erwartete Lage des Maximums, keine zusätzliche Flankenschwelle.

== Die Diagnoseansicht <diagnostic-view>

Solange die #ui[Algorithmuskonfiguration…] geöffnet ist, zeigt der Echtzeit-Reiter Stufe für Stufe, wie der Ton
verarbeitet wird. Warten Sie auf die nächste Messung, um es zu sehen. Das Schließen des Dialogs stellt die vorherige
Ansicht wieder her. Die Diagnoseansicht braucht mehr CPU und Speicher, wird nicht gespeichert und ändert die Ergebnisse
nicht.

#shot("algorithm-diagnostic.png", [Die Diagnoseansicht einer Uhr mit gutem Signal.], width: 85%)

- #ui[Anzeigeoptionen] wählt die angezeigten Stufen, jede mit ihrer Farbe.
- *Das Zeitdiagramm* zeigt höchstens die letzte Sekunde Ton. Alle Stufen teilen sich eine Skala. Die Zeiten beziehen
  sich auf den Tick oder, wenn er nicht bekannt ist, auf das Ende des Tons. #ui[Zeitfenster] und der Schieberegler
  daneben wählen den gezeigten Teil; Bereiche ohne erfassten Ton bleiben leer. Im leichten Modus gibt es keine Stufe
  für die Rauschunterdrückung.
- *Die Diagramme für Tick und Tack* zeigen die gefaltete Signalform und die Ausgabe des Amplitudendetektors, jeweils auf
  einer eigenen senkrechten Skala. Die gezeigte Schwelle ist die zuletzt geprüfte, auch wenn die Amplitude verworfen
  wurde.
- #ui[Hebungsintervall] zeigt bei akzeptierten Amplituden einen Doppelpfeil über der gemessenen Hebungszeit, mit der
  Amplitude dieses Schlags. Er reicht vom erkannten Maximum nahe der Auslösung bis zum ersten lokalen Maximum der letzten
  Impulsgruppe. Das sind akustische Referenzen: Sie beweisen nicht, welcher mechanische Vorgang das Geräusch erzeugt hat.
- *Autokorrelation* hat eine eigene Achse, die Zeitverschiebung.

== Jeweils eine Änderung ausprobieren

1. Beginnen Sie mit den Standardwerten, der richtigen Schlagzahl, dem richtigen Hebungswinkel und sauberem Ton.
  Verbessern Sie den Mikrofonkontakt, bevor Sie die Erkennung lockern. Machen Sie eine Aufnahme zum Vergleich.
2. Bestimmen Sie die fehlerhafte Stufe und ändern Sie einen passenden Regler. Wenden Sie die Änderung an, warten Sie auf
  stabile Messwerte und vergleichen Sie dann: Vertrauen Sie nicht der ersten plausiblen Zahl.
3. Behalten Sie die Änderung nur, wenn sie hilft; setzen Sie sonst zurück und wenden Sie erneut an. Zum Zurücksetzen der
  Kalibrierung muss das Kästchen für ihre Bearbeitung markiert sein.

Wenn Sie nur die Gangabweichung messen, lassen Sie die Regler für Hebungsimpulse auf den Standardwerten. Versuchen Sie bei
einem Werk mit tatsächlich niedriger Amplitude zuerst das Minimum unter #ui[Fortgeschritten] statt mehrerer
Impulsschwellen. Dass ein Ergebnis akzeptiert wird, beweist nicht seine Genauigkeit.
