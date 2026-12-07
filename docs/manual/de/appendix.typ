#import "../lib.typ": *

#set heading(numbering: "A.1")
#counter(heading).update(0)

= Grenzwerte

#table(
  columns: 2,
  table.header([Größe], [Bereich]),
  [Schlagzahl], [8100 bis 72000 bph],
  [Hebungswinkel], [10° bis 90°, Standard 52°],
  [Wert cal], [−100.0 bis +100.0 s/t],
  [Abtastraten], [22.05, 32, 44.1 und 48 kHz, sofern das Gerät sie unterstützt],
  [Aufzeichnung des Verlaufs], [ein Messwert alle 2 s, bis zu 100 Stunden],
  [Kalibrierung], [standardmäßig etwa 15 Minuten (900 Ticks einer 1-Hz-Quarzreferenz)],
)

= Glossar

/ Abfallfehler: wie ungleich die Intervalle von Tick zu Tack und von Tack zu Tick sind, in ms. Er ist immer positiv.
/ Abschnitt: eine Zeit ununterbrochener Aufzeichnung, von #ui[Aufzeichnen] bis #ui[Pause].
/ Amplitude: der Ausschlag der Unruh aus ihrer Ruhelage, in Grad.
/ Audiodatei: eine WAV- oder FLAC-Datei mit dem Ton einer Uhr.
/ Aufnahme: ein Moment eines Abschnitts, in einem eigenen Reiter aufbewahrt.
/ bph: Schläge pro Stunde, die Einheit der Schlagzahl.
/ dBFS: Dezibel relativ zur Vollaussteuerung. 0 dBFS ist das lauteste Signal, das der Eingang aufzeichnen kann.
/ Echtzeit-Reiter: der erste Reiter, mit der laufenden Messung.
/ Einstellungsdatei: `tg-expert.ini`, in der das Programm seine Einstellungen speichert.
/ Gangabweichung: das Vor- oder Nachgehen der Uhr, in s/t.
/ Gangdiagramm: die Darstellung der Schlagzeitpunkte, entsprechend den Papierstreifen älterer Zeitwaagen.
/ Hebungswinkel: der Winkel, über den die Unruh mit der Hemmung in Kontakt steht, in Grad.
/ Hebungszeit: die Zeit, in der die Unruh den Hebungswinkel durchläuft. Aus ihr wird die Amplitude berechnet.
/ Kalibrierung: das Verfahren, das den Wert cal mit einer Quarzuhr misst.
/ Lage: wie die Uhr liegt oder gehalten wird: Zifferblatt oben (DU), Zifferblatt unten (DD), Krone oben (CU), Krone unten
  (CD), Krone links (CL) oder Krone rechts (CR).
/ Lagenfehler: die größte Differenz der mittleren Gangabweichung zwischen Lagen.
/ Leichter Modus: eine schnellere Art, den Ton zu analysieren, weniger stabil und störanfälliger.
/ Periode: die Zeit von einem Tick zum nächsten Tick. Sie enthält zwei Schläge.
/ s/t: Sekunden pro Tag, die Einheit der Gangabweichung. In der Ergebnistabelle steht dafür s/d.
/ Schätzung: die Einstellung von BEAT, mit der das Programm die Schlagzahl findet.
/ Schlag: ein Tick oder ein Tack. Die Unruh macht zwei Schläge pro Schwingung.
/ Schlagzahl: die Zahl der Schläge pro Stunde, für die das Werk ausgelegt ist.
/ Sitzung: alles, was an einer Uhr gemessen wurde, gespeichert als eine `.tgj`-Datei.
/ Stabilisierungszeit: die Sekunden, die nach einem Start oder Lagenwechsel aus der Statistik weggelassen werden.
/ .tgj: das Dateiformat von Tg, tg-timer und tg-expert.
/ Tick, Tack: die beiden abwechselnden Schläge einer Uhr.
/ Verlauf: die Messwerte eines Abschnitts über die Zeit.
/ Vollmodus: die Standardart, den Ton zu analysieren, mit Rauschunterdrückung.
/ Wert cal: der Fehler des Soundkartentakts in s/t, mit dem die Gangabweichung korrigiert wird.

= Danksagung und Lizenz

tg-expert basiert auf *Tg*, geschrieben von Marcello Mamino und den Mitwirkenden von
#link("https://github.com/vacaboja/tg")[vacaboja/tg], und auf *tg-timer*, Alejandro Grigeras Weiterführung von Tg.
tg-expert wird von jefebus gepflegt unter
#link("https://github.com/jefebus/tg-expert")[github.com/jefebus/tg-expert].

tg-expert ist freie Software und wird unter der GNU General Public License, Version 2, verbreitet. Es wird ohne jede
Gewährleistung geliefert. Die vollständige Lizenz steht in der Datei `LICENSE`, die mit dem Programm ausgeliefert wird.

Dieses Handbuch wird unter derselben Lizenz verbreitet.
