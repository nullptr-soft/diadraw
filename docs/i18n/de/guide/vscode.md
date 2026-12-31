# DiaDraw in VS Code

Die Erweiterung zeichnet eine `.draw`-Datei auf einer Zeichenfläche neben ihrem Text. Du kannst beide Seiten bearbeiten, wie in der Web-App. Herunterladen kannst du sie noch nicht: [Baue sie aus dem Quellcode](install.md#aus-dem-quellcode).

## Loslegen

Diese Befehle stehen in der Befehlspalette (Command Palette) unter **DiaDraw:**.

| Ziel                                         | Führe aus                             |
| -------------------------------------------- | ------------------------------------- |
| Ein neues Diagramm beginnen                  | **DiaDraw: New Diagram**              |
| Mit einem Beispiel anfangen                  | **DiaDraw: Open Example…**            |
| Eine geöffnete `.draw`-Datei zeichnen        | **DiaDraw: Open Preview to the Side** |
| Nur die Zeichenfläche verwenden              | **DiaDraw: Open Canvas**              |
| Die Datei eines anderen Werkzeugs übernehmen | **DiaDraw: Import Diagram…**          |

Das Symbol **DiaDraw** in der Aktivitätsleiste (Activity Bar) öffnet eine Seitenleiste mit den Ansichten des Diagramms und den Formen, die du hinzufügen kannst.

**DiaDraw: Get Started** ist eine Einführung in drei Schritten.

## Im Text

| Was du bekommst                                     | Wie                                                          |
| --------------------------------------------------- | ------------------------------------------------------------ |
| Syntaxfarben                                        | In `.draw`-Dateien und in ` ```diadraw `-Blöcken in Markdown |
| Fehler beim Tippen                                  | Im Text und im Bereich Problems                              |
| Vorschläge                                          | Beim Tippen oder mit der Taste, die dein Editor dafür hat    |
| Was ein Name ist                                    | Zeige mit der Maus darauf                                    |
| Ein Sprung dorthin, wo ein Element deklariert ist   | **Go to Definition**                                         |
| Die Teile der Datei                                 | Outline                                                      |
| Eine Korrektur für einen falsch geschriebenen Namen | Die Glühbirne oder **Quick Fix…**                            |
| Aufgeräumter Text                                   | **Format Document**                                          |

## Auf der Zeichenfläche

Die Zeichenfläche funktioniert wie in der Web-App, deshalb gilt [das Handbuch](README.md) auch hier: [verschieben](moving.md), [verbinden](relationships.md), [Notizen hinzufügen](annotating-a-view.md) und alles andere. Jede Änderung auf der Zeichenfläche ist für Undo in VS Code ein Schritt.

Manches hat in VS Code einen anderen Platz:

| Ziel                                            | In VS Code                                                            |
| ----------------------------------------------- | --------------------------------------------------------------------- |
| Eine Form hinzufügen                            | Die Seitenleiste, **Add Shape** auf der Zeichenfläche oder Umschalt+A |
| Eine Form oder Linie ändern                     | **Properties** in der Leiste der Zeichenfläche                        |
| Eine Ansicht wählen, hinzufügen oder umbenennen | Klicke auf den Namen der Ansicht über der Zeichenfläche               |
| Das Diagramm präsentieren                       | **DiaDraw: Present Diagram**                                          |
| Es exportieren                                  | **DiaDraw: Export Diagram…**                                          |
| Es als Link teilen                              | **DiaDraw: Share Link…**                                              |
| Vom Text zur Zeichenfläche und zurück springen  | **Reveal on Canvas**, **Reveal in Source**                            |

Solange der Text einen Fehler hat, zeigt die Zeichenfläche den Fehler und lässt sich nicht bearbeiten.

## Was anders ist als in der App

- PDF-Seiten sind Rastergrafiken. Für Zeichnungen, die scharf bleiben, exportiere SVG.
- Bei Google Drive und OneDrive kannst du dich hier nicht anmelden. Öffne einen Ordner, den sie mit deinem Computer synchronisieren.
- [Die Tutorials der App](tutorials.md) laufen nur in der Web-App und in der Desktop-App.

## Einstellungen

Suche in den Einstellungen nach `diadraw`. Alle drei sind anfangs aus.

| Einstellung                  | Wirkung                                                                             |
| ---------------------------- | ----------------------------------------------------------------------------------- |
| **Check Notation**           | Warnt vor Formen, die nicht zur [Notation ihrer Ansicht](notation-check.md) gehören |
| **Format: Wrap Properties**  | Setzt die Eigenschaften langer Anweisungen in eigene Zeilen                         |
| **Format: Group Statements** | Ordnet ein Modell beim Formatieren in Elemente, Verbindungen und Szenarien          |

Die Einrückung folgt der Tabulatorgröße des Editors.
