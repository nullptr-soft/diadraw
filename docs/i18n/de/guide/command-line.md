# Die Befehlszeile

`diadraw` prüft, formatiert, zeichnet und wandelt Diagramme um, im Terminal, in einem Skript oder in CI. Wie du es bekommst, steht unter [DiaDraw installieren](install.md#die-befehlszeile).

```bash
diadraw check shop.draw                  # is the text right?
diadraw render shop.draw -o shop.svg     # draw it
```

## Die Befehle

| Befehl                            | Wirkung                                                                     |
| --------------------------------- | --------------------------------------------------------------------------- |
| [`check`](#prüfen)                | Meldet die Fehler in einer Datei                                            |
| [`render`](#zeichnen)             | Zeichnet eine Ansicht als SVG, PNG oder PDF oder schreibt draw.io oder BPMN |
| [`format`](#formatieren)          | Schreibt den Text in seiner Standardform                                    |
| [`import`](#importieren)          | Macht aus der Datei eines anderen Werkzeugs eine `.draw`-Datei              |
| [`strip`](import-properties.md)   | Entfernt, was ein Import für das andere Werkzeug aufgehoben hat             |
| [`lib`](../libraries/commands.md) | Erstellt und installiert Formenbibliotheken                                 |
| [`mcp`](agents.md)                | Startet den Server, den KI-Agenten verwenden                                |
| `lsp`                             | Startet den Language Server, den Editoren verwenden                         |

`diadraw --help` nennt alle Optionen. Kein Befehl greift auf das Netzwerk zu.

## Prüfen

```bash
diadraw check shop.draw
```

Bei einer Datei ohne Fehler erscheint `shop.draw: ok`. Ein Fehler nennt Zeile und Spalte und oft auch die Lösung:

```text
shop.draw:2:3: error: Unknown element "a"; declare it in the model first, as a = container "a"
```

`--lint` warnt auch vor Formen, die nicht zur Notation ihrer Ansicht gehören, etwa einer UML-Klasse in einer C4-Ansicht. Warnungen lassen den Befehl nicht fehlschlagen. Siehe [Die Notation einer Ansicht prüfen](notation-check.md).

`check` liest jeweils nur eine Datei. Um mehrere zu prüfen, nimm [eine Schleife](#in-einem-skript-oder-in-ci).

## Zeichnen

Das Ende des Namens der Ausgabedatei bestimmt das Format:

```bash
diadraw render shop.draw --view context -o context.png --scale 2
```

| Ausgabe                | Inhalt         |
| ---------------------- | -------------- |
| `.svg`, `.png`, `.pdf` | Eine Ansicht   |
| `.drawio`, `.bpmn`     | Alle Ansichten |

| Option        | Wirkung                                                                                 |
| ------------- | --------------------------------------------------------------------------------------- |
| `--view NAME` | Zeichnet diese Ansicht. Ohne die Option die erste                                       |
| `--scale N`   | Macht ein PNG dichter: `2` ergibt doppelt so viele Pixel in jeder Richtung. Höchstens 8 |

Ohne `-o` gibt `render` das SVG aus. Eine Datei mit Fehlern wird nicht gezeichnet: `render` meldet sie wie `check`.

## Formatieren

`format` gibt den Text in seiner Standardform aus. `--write` ändert stattdessen die Datei:

```bash
diadraw format shop.draw --write
```

Was sich dabei ändert, steht unter [Den Text formatieren](formatting.md).

## Importieren

```bash
diadraw import diagram.mmd -o diagram.draw
```

Der Name der Datei oder ihr Text sagt, was sie ist. Wenn nicht, gib `--from` an:

| Option                     | Wirkung                                                                                       |
| -------------------------- | --------------------------------------------------------------------------------------------- |
| `--from FORMAT`            | Liest die Datei als `mermaid`, `plantuml`, `structurizr`, `drawio`, `bpmn`, `dmn` oder `cmmn` |
| `--geometry drop`          | Lässt die Positionen weg, damit DiaDraw das Layout macht                                      |
| `--drawio-properties drop` | Lässt weg, [was nur draw.io braucht](import-properties.md)                                    |

Was sich nicht übernehmen ließ, wird mit seiner Zeile gemeldet, und der Rest wird importiert. Was jedes Format mitbringt, sagt [Import und Export](import-export.md).

## In einem Skript oder in CI

| Exit-Code | Bedeutung                                                                                   |
| --------- | ------------------------------------------------------------------------------------------- |
| 0         | Es hat geklappt. Auch ein Import, der etwas weggelassen hat, endet mit 0                    |
| 1         | Das Diagramm hat Fehler, oder eine Datei lässt sich nicht lesen oder schreiben              |
| 2         | Der Befehl wurde nicht verstanden, oder `import` konnte das Format der Datei nicht erkennen |

So prüfst du jedes Diagramm in einem Ordner. Das Skript schlägt fehl, wenn eines einen Fehler hat:

```bash
status=0
for file in docs/diagrams/*.draw; do
  diadraw check "$file" || status=1
done
exit $status
```

Ein Diagramm, das nur die eingebauten Bibliotheken verwendet, braucht sonst nichts. Für andere Bibliotheken nimm [`diadraw-lock.json`](../libraries/resolution.md) und die darin genannten Bibliotheksdateien ins Repository auf und führe zuerst `diadraw lib install` aus. Wann das fehlschlägt, sagt [Was lib install prüft](../libraries/commands.md#was-lib-install-prüft).
