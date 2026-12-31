# DiaDraw-Benutzerhandbuch

Dieses Handbuch ist für alle, die mit DiaDraw Diagramme zeichnen, ob im Texteditor, auf der Zeichenfläche oder mit beidem. Es erklärt, wozu die Funktionen da sind und wann du sie verwendest. Die genaue Syntax steht in der [DSL-Referenz](../dsl/README.md); das Handbuch verweist darauf, statt sie zu wiederholen.

## Kapitel

### Zurechtfinden

- [Was ist DiaDraw?](what-is-diadraw.md): Text und Zeichenfläche, das Modell und seine Ansichten, was sich damit zeichnen lässt und wann ein anderes Werkzeug besser passt.
- [DiaDraw installieren](install.md): die Web-App, die keine Installation braucht, die Desktop-App für jedes System, die Befehlszeile und was du selbst aus dem Quellcode baust.
- [Was ist neu](releases.md): was jede Version gebracht hat und was in einem Diagramm aus einer älteren Version zu ändern ist.
- [Ein Rundgang durch die App](tour.md): die Teile des Fensters, in einem Bild nummeriert, und wo du findest, was man zuerst sucht.
- [Tutorial auf der Zeichenfläche](canvas-tutorial.md): einen kleinen Onlineshop mit der Maus zeichnen, in sechs Schritten mit je einem Bild.
- [Spickzettel](cheat-sheet.md): der Teil der Sprache, den die meisten Diagramme brauchen, auf einer Seite.
- [Hilfe finden](help.md): das Menü Help, die Liste der Maus- und Tastenbefehle und wo du eine Taste änderst.
- [Die Tutorials der App](tutorials.md): der Rundgang und die übrigen Tutorials unter **Help ▸ Tutorials**, was jedes lehrt und was seine Schritte gelten lassen.
- [Text und Eigenschaften ausblenden](panels.md): der Zeichenfläche das ganze Fenster geben, Text und Bereich wieder einblenden und im Vollbild präsentieren.
- [Die Zeichenfläche leeren](clear-canvas.md): das offene Diagramm ganz von vorn beginnen, wann die App vorher fragt und wie Undo es zurückholt.

### Formen platzieren und anordnen

- [Kästen verschieben](moving.md): einen Kasten ziehen, ihn nach seinen Nachbarn ausrichten, ihn in einen Container hinein- oder herausziehen und mehrere auf einmal verschieben.
- [Größe ändern und drehen](resize-and-rotate.md): einen Kasten vergrößern, verkleinern und drehen und die Zeilen `size` und `rotate`, die das festhalten.
- [Layouts](layouts.md): die Layout-Algorithmen, welcher wann passt und wie Hinweise und Container damit arbeiten.
- [Von Hand in festen Ansichten zeichnen](fixed-views.md): Kästen verschieben und in der Größe ändern, Linien auf der Zeichenfläche knicken und die Zeilen `pin` und `route`, die das festhalten.
- [Formen gruppieren](grouping.md): Formen in einen Rahmen mit Titel setzen, worin er sich von einem Container unterscheidet und wie du die Gruppe auflöst.
- [Das Raster](grid.md): ein Raster auf der Zeichenfläche zeigen und wie Verschieben, Größenänderungen und Knicke daran einrasten.
- [Hilfslinien](alignment-guides.md): wie ein gezogener Kasten an den Kästen ringsum einrastet und wie du das abschaltest.

### Linien

- [Beziehungen](relationships.md): Elemente verbinden, Pfeile und Beschriftungen, Ports und Schnittstellen und eine Linie als Konnektoren zeichnen.
- [Linien neu verbinden](reconnecting-lines.md): das Ende einer Linie an ein anderes Element, einen Port oder eine andere Linie setzen und was die Zeichenfläche dabei schreibt.
- [Linienenden und Linienstile](line-styles.md): Pfeile, Rauten, Krähenfüße und andere Enden sowie gepunktete, doppelte, gebogene und abgerundete Linien.
- [Eigenschaften einer Beziehung auf der Zeichenfläche](relationship-properties.md): der Bereich für eine Linie, ihre Enden, ihre Art und ihr Name und welche Namen abgelehnt werden.
- [IDs und Namen von Beziehungen](relationship-ids.md): die ID, die jede Linie hat, wann eine Linie einen Namen braucht und was beim neuen Verbinden mit beiden geschieht.

### Ansichten

- [Was eine Ansicht zeigt](what-a-view-shows.md): wählen, wovon eine Ansicht handelt und was sie zeigt, eine Form aus einer einzelnen Ansicht nehmen und die Reihenfolge der Ansichten.
- [Eine Ansicht mit Anmerkungen versehen](annotating-a-view.md): Notizen, Text, Rahmen und Legenden in eine Ansicht setzen, sie bearbeiten und anheften und Pfeile von ihnen ziehen.
- [Die Schritte eines Sequenzdiagramms bearbeiten](scenario-steps.md): der Bereich Steps, Schritte hinzufügen und tippen, sie in Rahmen hinein und heraus verschieben, sie entfernen, der Titel des Szenarios und ein Szenario samt seinen Ansichten entfernen.
- [Die Notation einer Ansicht prüfen](notation-check.md): die Warnungen vor Formen und Linien, die nicht zur Notation einer Ansicht gehören, und wie diese Notation bestimmt wird.

### Eigenschaften und Aussehen

- [Eigenschaften auf der Zeichenfläche bearbeiten](element-properties.md): der Bereich Properties für ein Element, was jedes Feld schreibt, und Beschreibungen.
- [Ein Element umbenennen](renaming.md): im Bereich Properties, auf der Zeichenfläche oder im Text und was dem neuen Namen folgt.
- [Das Aussehen eines Elements](element-look.md): seine Form, die Einstellungen unter Appearance, Farbpalette und Farbwähler und der Stilblock, den sie schreiben.
- [Stile und Designs auf der Zeichenfläche](styles-and-themes.md): Stilblöcke für Arten, Tags und Beziehungen und die vordefinierten Farben.
- [Designs auf der Zeichenfläche](themes.md): ein eingebautes Design für das Dokument oder eine Ansicht wählen und ein eigenes mit Schlüsseln und Regeln anlegen.

### Arbeiten im Text

- [Vervollständigen beim Tippen](completion.md): die Liste dessen, was an der Einfügemarke passt, wann sie sich öffnet, welche Tasten sie nutzt und was sie wo anbietet.
- [Den Text formatieren](formatting.md): was Format source ändert, was es unberührt lässt und seine Einstellungen.
- [Blöcke im Text einklappen](folding.md): einen `model`-, `view`- oder Containerblock hinter dem Pfeil am Rand verbergen und wieder zeigen.
- [Importeigenschaften entfernen](import-properties.md): was ein Import für draw.io oder Structurizr aufgehoben hat, aus einem Diagramm nehmen, das nicht dorthin zurückgeht.

### Dateien und Teilen

- [Ein Diagramm exportieren](exporting.md): die Formate, der Dateiname und eine Ansicht oder alle.
- [Google Drive und OneDrive](cloud-storage.md): Diagramme in beiden Diensten öffnen und speichern, was DiaDraw dort sieht und wie du einen eigenen Build registrierst.

### Diagrammtypen

- [Beispiele](examples.md): die siebzehn Beispieldiagramme, die mit den Apps kommen, was jedes zeigt und wie du eines öffnest.
- [C4-Diagramme](c4-diagrams.md): Personen, Systeme, Container und Komponenten als ein Modell mit einer Ansicht für jede Ebene.
- [Flussdiagramme auf der Zeichenfläche zeichnen](flowcharts.md): Symbole hinzufügen, die Art eines Schritts oder einer Linie ändern, in einer Schleife arbeiten und Kommentare anheften.
- [Sequenzdiagramme](sequence-diagrams.md): Nachrichten, Antworten, Verzweigungen und Schleifen als Schritte eines Szenarios.
- [UML-Diagramme auf der Zeichenfläche zeichnen](uml.md): UML-Arten hinzufügen, Elemente in anderen und an deren Rand, Abschnitte und Linien zu einer Schnittstelle.
- [ER-Diagramme auf der Zeichenfläche zeichnen](er-diagrams.md): Entitäten, Attribute und Beziehungen hinzufügen, Schlüssel, die Kardinalität jedes Endes, Kategoriemengen und exklusive Bögen.
- [BPMN-Diagramme](bpmn-diagrams.md): Ereignisse, Aufgaben, Gateways, Pools und Lanes.
- [Diagramme für AWS und Google Cloud](cloud-diagrams.md): Dienste beim Namen, mit den Symbolen und Rahmen jedes Anbieters.
- [Freie Diagramme](freeform-diagrams.md): Kästen, wo du sie hinsetzt, mit dem Aussehen, das du ihnen gibst.

### Agenten, Dokumente und Code

- [Import und Export](import-export.md): die Werkzeuge, deren Dateien DiaDraw liest und schreibt, und was jeder Import übernimmt.
- [Die Befehlszeile](command-line.md): Diagramme im Terminal, in einem Skript oder in CI prüfen, zeichnen, formatieren und umwandeln.
- [DiaDraw in VS Code](vscode.md): die Befehle der Erweiterung, was sie bei Text und Zeichenfläche ergänzt, und ihre Einstellungen.
- [Zeichnen mit KI-Agenten](agents.md): der MCP-Server (`diadraw mcp`) und der Skill für Claude Code, mit denen ein Agent Diagramme schreibt, prüft, zeichnet und korrigiert.
- [Diagramme in Markdown](markdown.md): ein Diagramm als Block ` ```diadraw ` schreiben und es auf Dokumentationsseiten oder im Browser zeichnen.
- [Diagramme in Confluence](confluence.md): das DiaDraw-Makro für Confluence Cloud, sein Editor und das Veröffentlichen von `.draw`-Dateien aus einem Repository auf Seiten.
- [DiaDraw in Python](python.md): das Paket `diadraw`, das Diagramme in einem Skript prüft, formatiert, zeichnet und importiert.

### So erreichst du uns

- [Fehler melden und Feedback geben](feedback.md): die zwei Formulare, was die App für dich ausfüllt und was sie nie sendet.
- [Der Code von DiaDraw](code.md): für alle, die DiaDraw ändern oder aus einem Programm aufrufen: wie es gebaut ist, wie der Text gelesen wird und welche Namen das Modell hat.

<!-- repository-only -->

_Dieses Handbuch wurde mit KI geschrieben. Fehler gefunden? [Sag uns Bescheid](https://github.com/nullptr-soft/diadraw/issues/new?template=feedback.yml)._

<!-- /repository-only -->
