# Star Fox 64 für den Miyoo Mini Plus

*[English](README.md)*

Eine Portierung von [Starship](https://github.com/HarbourMasters/Starship), der PC-Fassung von Star Fox 64 / Lylat Wars, auf den Miyoo Mini Plus mit Onion OS. Der Handheld hat keinen Grafikchip. Deshalb zeichnet diese Fassung alles mit einem eigenen Software-Renderer, geschrieben für die NEON-Einheit des Miyoo.

> **Keine Spieldaten enthalten.** Du brauchst einen eigenen Dump deines Moduls von Star Fox 64 oder Lylat Wars. Dieses Repository und die Releases enthalten weder ROM noch Grafik, Musik oder Texte des Spiels. Bitte frag nicht danach. (Der von Starship übernommene, dekompilierte C-Code enthält einige Zahlentabellen und vier winzige Texturen, wie jede Kopie von Starship.) Dies ist ein Fanprojekt ohne Verbindung zu Nintendo.

## Was du brauchst

- Miyoo Mini **Plus** (getestet mit Onion 4.3.1-1; der Miyoo Mini ohne Plus ist ungetestet)
- die Sammlung *Ports*, installiert über den Package Manager von Onion
- eine dieser ROMs als `.z64`, `.n64` oder `.v64`:

| Version | Sprachen | SHA-1 in der Form `.z64` | Stand |
|---|---|---|---|
| Europa 1.0 (Lylat Wars) | Deutsch, Französisch, Englisch | `05b307b8804f992af1a1e2fbafbd588501fdf799` | getestet |
| USA 1.1 (Rev A) | Englisch | `09f0d105f476b00efa5303a3ebc42e60a7753b7a` | getestet |
| USA 1.0 | Englisch | `d8b1088520f7c5f81433292a9258c1184afa1457` | sollte gehen, ungetestet |

Dateien mit `.n64` und `.v64` enthalten dieselben Daten in anderer Byte-Reihenfolge. Ihre Prüfsummen weichen ab, umgewandelt werden sie automatisch.

## Installation

1. Lade `StarFox64-MiyooMiniPlus-<Version>.zip` unter [Releases](https://github.com/raph-ael/StarshipMiyooMiniPlus/releases) herunter und entpacke es direkt auf die SD-Karte. Der Ordner `Roms` wird mit dem vorhandenen zusammengeführt.
2. Kopiere deine ROM nach `Roms/PORTS/Games/StarFox64/`. Der Dateiname ist egal.
3. Öffne auf dem Miyoo *Ports* und starte *~Import ports*. Danach steht das Spiel unter *Platform*.
4. Starte es. Beim ersten Start entsteht aus deiner ROM die Datei `sf64.o2r`. **Auf dem Gerät des Autors dauerte das knapp 2 Minuten.** Lass das Gerät dabei an. Spätere Starts überspringen diesen Schritt.

Danach darfst du die ROM von der Karte löschen. Behalte `sf64.o2r`.

**Aktualisieren:** Entpacke das neue ZIP über das alte. Dein Spielstand ist nicht im ZIP und bleibt erhalten. Falls es in den Hinweisen zum Release steht, lösche `sf64.o2r` und lege die ROM wieder dazu, damit die Datei neu entsteht. `settings.txt` wird ersetzt, merke dir also deine Änderungen.

## Steuerung

| Miyoo | Aktion |
|---|---|
| Steuerkreuz | lenken |
| A | Laser (halten zum Aufladen) |
| B | Bombe |
| X | Ansicht wechseln |
| Y | Funkspruch annehmen |
| L1 / R1 | nach links / rechts neigen, zweimal drücken für die Rolle |
| L2 | bremsen |
| R2 | Schub |
| Start | Pause |
| Select | L-Taste des N64 |
| Menu (kurz) | beenden |

## Sprache

Mit der europäischen ROM richten sich die Texte nach der Sprache von Onion (Deutsch, Französisch, sonst Englisch). Selbst wählen kannst du in `Roms/PORTS/Games/StarFox64/settings.txt`:

```
LANGUAGE=de       # auto, en, de oder fr
VOICES=lylat      # english oder lylat
```

Wie auf dem Originalmodul sprechen die Figuren Englisch oder die Tiersprache „Lylat". Eine deutsche oder französische Sprachausgabe gibt es nicht. Einzelne Wörter, etwa in der Rangliste, sind in jeder Sprache englisch. Die amerikanische ROM enthält nur Englisch.

## Spielstand

Das Spiel speichert selbst in `default.sav` im Spielordner. Kopiere diese Datei, wenn du sie sichern möchtest.

## Tempo

Die Spiellogik läuft mit 30 Schritten pro Sekunde wie in der amerikanischen Fassung, auch mit der europäischen ROM. Auf dem Gerät des Autors zeichnete eine normale Sitzung 28,8 bis 30 Bilder pro Sekunde. Volle Szenen in Zoness und Solar können auf etwa 24 fallen. Das Spiel lässt dann Bilder aus, statt langsamer zu werden.

## Bekannte Grenzen

- Jedes Level wurde automatisch gestartet und kurz gespielt. Nicht jeder Endgegner, jeder Abspann und jeder geheime Weg ist geprüft.
- Der Mehrspielermodus braucht mehrere Controller und ist auf diesem Gerät nicht sinnvoll.
- Das Einstellungsmenü von Starship, Mods mit neuer Grafik und Breitbild gibt es hier nicht oder sie sind ungetestet.

## Wenn etwas nicht geht

| Problem | Hilfe |
|---|---|
| Das Spiel fehlt in der Liste | *~Import ports* starten. Der Pfad muss `Roms/PORTS/Games/StarFox64/starship.o2r` lauten |
| „Keine ROM gefunden" | Die ROM muss entpackt sein (kein `.zip`) und neben `start.sh` liegen |
| „Diese ROM ist nicht verwendbar" | SHA-1 mit der Tabelle vergleichen. Japanische, chinesische und veränderte ROMs gehen nicht. Einzelheiten stehen in `convert.log` |
| Der erste Start wurde unterbrochen | Einfach neu starten, eine halbfertige Datei wird nie benutzt |
| Das Spiel beendet sich | Ein [Issue](https://github.com/raph-ael/StarshipMiyooMiniPlus/issues) öffnen und `log.txt` anhängen. **Niemals ROM, `sf64.o2r` oder Spielstand anhängen** |

## Selbst bauen

Das steht in der [englischen README](README.md#building-it-yourself).

## Dank und Lizenzen

Grundlage sind Starship (Commit `cb19785b`), libultraship (`45c4f8d6`) und Torch (`f75facb`). Danke an HarbourMasters, an die [Dekompilierung von Star Fox 64](https://github.com/sonicdcer/sf64), an alle in [Starships README](docs/STARSHIP.md) Genannten und an das Onion-Team.

Starship steht unter [CC0](LICENSE.md). Die übrigen Teile und ihre Lizenzen nennt [THIRD_PARTY.md](THIRD_PARTY.md). Star Fox und Lylat Wars sind Marken von Nintendo.
