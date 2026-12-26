<p align="center"><img src="docs/screenshots/start.jpg" width="640" alt="Startbild von nimPlayer mit Neon-Herzschlag"></p>

<h1 align="center">nimPlayer</h1>

<p align="center">Ein Videoplayer für Windows mit neuem Aussehen, Playlist-Tabs und einem Herzschlag, der dem Ton folgt.<br>
Fork von <a href="https://github.com/Aleksoid1978/MPC-BE">Media Player Classic – Black Edition (MPC-BE)</a></p>

<p align="center"><a href="README.md">English</a> · <b>Deutsch</b></p>

![nimPlayer mit dem Thema „Herzschlag bunt“ und einer Playlist mit Tabs](docs/screenshots/tabs.jpg)

nimPlayer spielt alles ab, was MPC-BE abspielt, mit denselben eingebauten Codecs. Diese Seite zeigt, was anders ist. Die Oberfläche gibt es auch auf Deutsch, die Bilder zeigen die englische.

## Herunterladen

**[Neueste Version herunterladen](../../releases/latest)** (Windows 64 Bit, ZIP-Datei)

ZIP-Datei entpacken und `mpc-be64.exe` starten, installiert wird nichts. Das Programm ist nicht signiert, deshalb kann Windows beim ersten Start eine Warnung zeigen.

Unter `Optionen > Sonstiges` sucht der Player auf Knopfdruck nach einer neueren Version auf dieser Seite.

## Zehn Themen

Sieben ruhige Themen mit flachen Knöpfen und drei Herzschlag-Themen mit schrägen Tasten. Die Akzentfarbe ist frei wählbar, und die Steuerleiste hat drei Größen. Das Thema wechselst du unter `Ansicht > Thema` oder auf der Einstellungsseite `Design`, die jede Änderung sofort zeigt.

![Alle zehn Themen](docs/screenshots/themes.jpg)

## Der Herzschlag folgt dem Ton

In den Herzschlag-Themen zeigen der Suchbalken und die laufende Zeile der Playlist den Tonpegel des Films als Herzschlag. Er schlägt aus, wenn etwas zu hören ist, und ist eine gerade Linie, wenn es still ist. (Nicht bei Bitstream/SPDIF, dort kann der Player den Ton nicht messen.)

Zeigst du auf den Suchbalken, siehst du eine Vorschau der Szene.

![Vorschau über dem Suchbalken](docs/screenshots/preview.jpg)

## Playlist

- **Tabs:** Eine Datei, die du im Explorer doppelt anklickst, öffnet sich in einem eigenen Tab. Deine bisherige Playlist bleibt erhalten. Jeder Tab merkt sich Datei und Position, auch nach einem Neustart.
- **Gruppen:** Gruppiere die Dateien nach Name, Typ, Datum oder Größe. Beim Datum wählt der Player selbst Tage, Wochen, Monate oder Jahre. Größen gibt es wie im Windows-Explorer oder in festen Stufen ab über 10 GB. Die Gruppen lassen sich auf- und zuklappen, jede hat ihre eigene Farbe.
- **Positionen:** Die Playlist merkt sich zu jeder ihrer Dateien, wo du aufgehört hast.
- **Knöpfe unten:** Suche, Ordner hinzufügen, Liste leeren, Menü.

![Playlist, nach Dateigröße gruppiert](docs/screenshots/groups.jpg)

## Schnell den Ordner wechseln

Der kleine Pfeil neben dem Ordner-Knopf zeigt die Nachbarordner. Ein Klick spielt den nächsten ab.

![Liste der Nachbarordner](docs/screenshots/folders.jpg)

## Vollbild

Auch hier gehören die Leisten zum Thema: oben Dateiname und Fensterknöpfe, unten Suchbalken und Tasten, und auf Wunsch die Playlist an der Seite.

![Vollbild mit Playlist](docs/screenshots/fullscreen.jpg)

## Maus

| Aktion | Funktion |
| --- | --- |
| Klick auf das Video | Pause / Wiedergabe |
| Mausrad drehen | 20 Sekunden springen |
| Klick auf das Mausrad | Rad umschalten auf 50 Sekunden, 120 Sekunden, Lautstärke und zurück |
| Mausrad nach links / rechts kippen | Vorherige / nächste Datei |
| Rechte Taste halten und nach links / rechts ziehen | Vorherige / nächste Datei |

Alles davon kannst du auf der Einstellungsseite `Maus` selbst belegen.

![Einstellungsseite für die Maus](docs/screenshots/options-mouse.jpg)

Eine kurze Meldung im Stil des Themas zeigt, was Mausrad, Sprung oder Lautstärke gerade tun.

![Meldung im Bild](docs/screenshots/message.jpg)

## Dateien hineinziehen

Links loslassen spielt die Datei sofort ab, rechts loslassen hängt sie an die Playlist.

![Zwei Ziele für eine gezogene Datei](docs/screenshots/drop.jpg)

## Einstellungen zum Zurechtfinden

- **Schnellstart:** die wichtigsten Schalter auf einer Seite
- **Suche:** Wort eintippen und direkt zur Option springen
- **Einfache Ansicht und Expertenansicht:** Die einfache blendet selten gebrauchte Seiten aus, entfernt wurde nichts
- **Erklärungen** zu den Optionen und ein Fenster, dessen Text mitwächst
- **Profile:** alle Einstellungen unter einem Namen speichern und wechseln, oder mit Kino, Musik oder Alltag beginnen

| Schnellstart | Design |
| --- | --- |
| ![Schnellstart](docs/screenshots/options-quick.jpg) | ![Design](docs/screenshots/options-design.jpg) |

![Profile](docs/screenshots/options-profiles.jpg)

## Außerdem neu

- `Entf` verschiebt die laufende Datei nach einer Rückfrage in den Papierkorb
- Das Menü sitzt in der Titelleiste, so bleibt mehr Platz für das Video
- Ein Hänger bei schnellen Dateiwechseln ist behoben. Sollte der Player doch einmal hängen, bietet der nächste Start an, ihn zu beenden, und ein Protokoll (`%APPDATA%\MPC-BE\mpcPlayerNim.log`, ohne Dateinamen) hilft bei der Suche nach der Ursache

## Voraussetzungen

- Windows 7 oder neuer, 64 Bit
- Prozessor mit SSE2, Grafikkarte mit DirectX 9.0c (Pixel Shader 3.0)

nimPlayer speichert seine Einstellungen am selben Ort wie MPC-BE. Wer beide auf einem Computer benutzt, hat in beiden dieselben Einstellungen.

## Vorschläge sind willkommen

Du hast eine Idee oder einen Fehler gefunden? Öffne ein [Issue](../../issues) oder schicke einen [Pull Request](../../pulls). Jede Änderung wird geprüft, und nur der Besitzer dieses Repositorys entscheidet, was hineinkommt.

## Selbst bauen

nimPlayer wird wie MPC-BE gebaut, siehe [docs/Compilation.txt](docs/Compilation.txt). Die Downloads baut [dieser Workflow](.github/workflows/release.yml) auf GitHub, aus dem Quellcode ihres Tags.

## Lizenz und Dank

nimPlayer ist eine veränderte Fassung von [MPC-BE](https://github.com/Aleksoid1978/MPC-BE), geändert seit Dezember 2026, ausgehend vom MPC-BE-Commit `7931938a0`. Er wird nicht vom MPC-BE-Team entwickelt oder betreut. Bitte melde Probleme mit nimPlayer deshalb hier und nicht dort.

Der Code steht wie MPC-BE unter der [GNU GPL v3](LICENSE.txt). Wer eine veränderte Fassung weitergibt, muss ihren Quellcode unter derselben Lizenz zugänglich machen.

Danke an die Autoren von MPC-BE, MPC-HC und des ursprünglichen Media Player Classic von Gabest. Sie stehen in [docs/Authors.txt](docs/Authors.txt), der Code anderer Projekte in der [README von MPC-BE](docs/README.md).

Der Film auf den Bildern ist das Startbild von nimPlayer, die Dateinamen sind Beispiele.
