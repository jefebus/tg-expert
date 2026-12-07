#import "../lib.typ": *

= Installation <installation>

== Windows

Laden Sie das Windows-Installationsprogramm `.msi` der neuesten Version von der
#link("https://github.com/jefebus/tg-expert/releases")[Releases-Seite]
herunter und führen Sie es aus. Es legt tg-expert in einem eigenen Ordner unter
`Program Files` ab, fügt dem Startmenü Einträge für das Programm und dieses Handbuch hinzu
und verknüpft `.tgj`-Dateien mit dem Programm.

Zum Deinstallieren verwenden Sie *Einstellungen > Apps* in Windows.

Windows fragt möglicherweise, ob das Programm das Mikrofon verwenden darf. Wurde der
Zugriff verweigert, siehe @troubleshooting.

== Linux

Für Debian- und Ubuntu-Systeme mit x86-64 (amd64) gibt es in der neuesten Version auf der
#link("https://github.com/jefebus/tg-expert/releases")[Releases-Seite]
ein `.deb`-Paket. Laden Sie es herunter und installieren Sie es mit Ihrer
Paketverwaltung.

Alternativ bauen Sie das Programm aus dem Quellcode, wie in `BUILDING.md` im Quellarchiv
beschrieben, und führen dann `make install` aus. Das installiert das Programm, die
Man-Page, einen Desktop-Eintrag und den Dateityp `.tgj`, außerdem dieses Handbuch, sofern
Typst beim Bauen verfügbar war.

== macOS

Es gibt kein macOS-Paket. Das Bauen aus dem Quellcode mit Homebrew sollte nach
`BUILDING.md` funktionieren, wurde für diese Version aber nicht überprüft. Beim ersten
Start fragt macOS nach der Mikrofonerlaubnis für das Programm oder für das Terminal, aus
dem es gestartet wurde. Erteilen Sie sie unter *Systemeinstellungen > Datenschutz &
Sicherheit > Mikrofon*.

== Dieses Handbuch

#ui[Benutzerhandbuch] im Menü #ui[Hilfe] (F1) öffnet dieses Handbuch. Ist es nicht
installiert, öffnet das Programm die Releases-Seite, von der Sie das PDF herunterladen
können.

== Einstellungsdatei <settings-file>

tg-expert speichert seine Einstellungen in einer *Einstellungsdatei*, `tg-expert.ini`, im
Konfigurationsordner des Benutzers (`%LOCALAPPDATA%` unter Windows, `~/.config` unter
Linux). Sie enthält die Fenstergröße, die Audioeinstellungen, den Wert cal, die
gespeicherten Uhren, die Einstellungen des Gangdiagramms und die von Ihnen geänderten
Algorithmusparameter.

#note[Wenn Sie die Einstellungsdatei löschen, kehrt das Programm zu seinen Standardwerten
zurück. Die gespeicherten Uhren und der Wert cal gehen verloren.]

== Sprache

Das Programm zeigt seine Texte in der Sprache des Betriebssystems: Englisch, Spanisch oder
Deutsch. Bei jeder anderen Sprache verwendet es Englisch. Das Handbuch öffnet sich in
derselben Sprache.

Einiges bleibt in jeder Sprache gleich, damit sich die Messwerte mit jeder Zeitwaage
vergleichen lassen:

- Zahlen verwenden immer den Punkt als Dezimaltrennzeichen, wie in +2.5 s/d;
- die Spaltenköpfe der Ergebnistabelle RATE, AMP., B.E., L.A. und BEAT sowie ihre
  Einheiten;
- die Lagenkürzel DU, DD, CU, CD, CL und CR;
- der Kalibrierstatus: cal (wait), cal (acq.), cal (done), cal (fail).

Unter Linux lässt sich die Sprache beim Start des Programms wählen, zum Beispiel mit
`LANGUAGE=de tg-expert`.
