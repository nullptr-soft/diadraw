# DiaDraw in Python

Das Python-Paket `diadraw` verwendet denselben C++-Kern wie die Apps und die Befehlszeile. Ein Skript, ein Notebook oder ein Build-Schritt kann Diagramme prüfen, formatieren, zeichnen und importieren, ohne das Programm `diadraw` aufzurufen. Es läuft auf macOS, Linux und Windows, mit Python 3.10 oder neuer.

```python
import diadraw

source = open("shop.draw", encoding="utf-8").read()

for problem in diadraw.check(source, file="shop.draw"):
    print(f"shop.draw:{problem}")  # shop.draw:3:24: error: Unexpected "42"; …

svg = diadraw.render(source, file="shop.draw")  # the first view, as SVG text
png = diadraw.render(source, "checkout", format="png", scale=2)  # bytes
open("shop.drawio", "w").write(diadraw.render(source, format="drawio"))  # every view

mermaid = diadraw.import_diagram(open("flow.mmd").read(), "mermaid")
open("flow.draw", "w").write(mermaid["source"])
```

## Was jeder Aufruf tut

Jeder Aufruf entspricht einem Befehl der Befehlszeile:

| Aufruf           | Befehl           | Was er liefert                                                                           |
| ---------------- | ---------------- | ---------------------------------------------------------------------------------------- |
| `check`          | `diadraw check`  | Alle Probleme: Syntax- und Modellfehler und Bibliotheken, die sich nicht laden ließen    |
| `format`         | `diadraw format` | Den Text in kanonischer Form                                                             |
| `render`         | `diadraw render` | Ein Diagramm in einem der Formate unten                                                  |
| `import_diagram` | `diadraw import` | DiaDraw-Text aus dem Diagramm eines anderen Werkzeugs und was sich nicht übernehmen ließ |

Gib den Pfad der Datei als `file=` an, damit Bibliotheken über die Lockdatei daneben gefunden werden, wie in der Befehlszeile.

### Zeichnen

`render` zeichnet die Ansicht, die du nennst, oder die erste. `format=` wählt, was zurückkommt:

| `format=`           | Gibt zurück | Inhalt                                                               |
| ------------------- | ----------- | -------------------------------------------------------------------- |
| `svg`, der Standard | `str`       | Eine Ansicht                                                         |
| `png`               | `bytes`     | Eine Ansicht; `scale=` setzt die Pixeldichte, über 0 bis höchstens 8 |
| `pdf`               | `bytes`     | Eine Ansicht                                                         |
| `drawio`            | `str`       | Alle Ansichten, jede als draw.io-Seite                               |
| `bpmn`              | `str`       | BPMN 2.0                                                             |

### Importieren

`import_diagram` liest Mermaid, PlantUML, Structurizr, draw.io, BPMN, DMN und CMMN. Nenne das Format, oder gib `file_name=` an, dann wird es aus Namen und Daten erraten. Das Ergebnis ist ein Dictionary:

| Schlüssel | Inhalt                                                                          |
| --------- | ------------------------------------------------------------------------------- |
| `source`  | Das Diagramm als DiaDraw-Text                                                   |
| `model`   | Dasselbe Diagramm als Modell                                                    |
| `report`  | `dropped`, alles, was sich nicht übernehmen ließ, mit seiner Zeile, und `notes` |

## Fehler und Warnungen

| Was geschehen ist                                    | Was Python bekommt                                                           |
| ---------------------------------------------------- | ---------------------------------------------------------------------------- |
| `check` hat Probleme gefunden                        | Ihre Liste; es wird keine Ausnahme ausgelöst                                 |
| `render` oder `format` hat Text mit Fehlern bekommen | `diadraw.DiaDrawError`, ein `ValueError`, mit den Problemen in `diagnostics` |
| DiaDraw hat etwas weggelassen                        | Eine `diadraw.DiaDrawWarning` über das Python-Modul `warnings`               |

Jedes Problem hat `line`, `column`, `severity` und `message` und wird ausgegeben wie `3:24: error: Unexpected "42"; …`.

DiaDraw lässt eine Bibliothek weg, die sich nicht laden ließ, und einen Hinweis, den das Layout nicht erfüllen konnte. Die Befehlszeile gibt dieselben Warnungen aus. Um bei ihnen abzubrechen, rufe zuerst `warnings.simplefilter("error", diadraw.DiaDrawWarning)` auf.

## Ein Diagramm bearbeiten

Zwei weitere Aufrufe sind für Werkzeuge, die Diagramme bearbeiten. `diadraw.Document` enthält ein Modell mit Rückgängig und Wiederholen. `diadraw.update_source` nimmt eine Änderung am Text vor und behält deine Kommentare und deine Zeilenaufteilung bei, so wie die Zeichenfläche ihre Änderungen zurückschreibt:

```python
edit = {"type": "addElement", "element": {"id": "pay", "kind": "system", "name": "Payments"}}
result = diadraw.update_source(source, edit)
open("shop.draw", "w", encoding="utf-8").write(result["source"])
```

## Installieren

Das Paket ist nicht auf PyPI. Installiere es aus dem Repository:

| Aus                         | Wie                                                                                                          |
| --------------------------- | ------------------------------------------------------------------------------------------------------------ |
| Einer Kopie des Repositorys | `pip install .` in ihrem Hauptordner. Nötig sind CMake, ein C++20-Compiler und Zugang zu github.com          |
| Einem fertigen Wheel        | Lade das für deine Plattform aus einem Lauf des Workflows `Python` im Repository herunter und installiere es |

Alle Funktionen und die Arbeit an den Bindings beschreibt [bindings/python/README.md](../../bindings/python/README.md).
