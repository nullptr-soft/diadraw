# Diagramme in Confluence

DiaDraw für Confluence Cloud ergänzt Confluence-Seiten um das Makro **DiaDraw diagram**. Du schreibst den Text des Diagramms im Editor des Makros, und die Seite zeigt das Diagramm. Der Text wird mit dem Makro gespeichert, wer die Seite bearbeiten darf, kann das Diagramm also wieder öffnen und ändern.

Das Diagramm wird im Browser des Lesers gezeichnet, vom selben Kern wie in den Apps. Es ist eine Atlassian-Forge-App ohne eigenen Server: Der Text des Diagramms bleibt auf deiner Confluence-Site.

```diadraw render
model {
  author = person "Author"
  confluence = system "Confluence page" {
    macro = container "DiaDraw macro" classifier "Forge app"
    core = container "DiaDraw core" classifier "WebAssembly"
  }
  author -> confluence.macro "writes the text"
  confluence.macro -> confluence.core "draws it in the browser"
}

view page of confluence {
  include *
  layout direction right
}
```

## Ein Diagramm hinzufügen

1. Bearbeite eine Seite, tippe `/diadraw` und wähle **DiaDraw diagram**. Der Editor öffnet sich mit einem kleinen Beispiel.
2. Ersetze das Beispiel durch dein Diagramm. Links steht der Text, und die Zeichnung rechts folgt beim Tippen.
3. Wähle unter **View** die Ansicht, die gezeigt werden soll, wenn der Text mehrere hat, und unter **Theme** ein Design.
4. Drücke **Save** oder Strg+S (⌘S auf dem Mac). **Cancel** lässt das Makro, wie es war.

Um das Diagramm später zu ändern, wähle das Makro im Seiteneditor aus und drücke seine Schaltfläche **Edit**.

## Der Editor

Der Textbereich ist der aus der Web-App, mit Zeilennummern und Syntaxfarben, und wird genauso bedient:

| Ziel                      | So geht es                                                                                                                        |
| ------------------------- | --------------------------------------------------------------------------------------------------------------------------------- |
| Sehen, was falsch ist     | Fehler sind im Text unterstrichen und stehen darunter mit Zeile und Spalte. Klicke auf einen in der Liste, um dorthin zu springen |
| Ein Wort vervollständigen | Tippe weiter: [Die Vervollständigung](completion.md) bietet an, was passt                                                         |
| Text finden               | Strg+F oder ⌘F auf dem Mac                                                                                                        |
| Den Text aufräumen        | **Format source**, Umschalt+Alt+F. Die [Einstellungen](formatting.md) dafür sind im Menü **⋯** neben **Source**                   |
| Einen Block einklappen    | Klicke auf das `⌄` am Rand seiner ersten Zeile (siehe [Blöcke im Text einklappen](folding.md))                                    |

Solange der Text Fehler hat, bleibt die Zeichnung abgeblendet auf dem letzten Stand. Im dunklen Design der Seite wird auch der Textbereich dunkel.

## Ein Design wählen

Die Auswahl **Theme** nennt die [eingebauten Designs](themes.md#eingebaute-designs) und die Designs, die dein Text deklariert. Sie hat keine eigene Einstellung: Sie ändert den Text, und der bleibt so die ganze Beschreibung des Diagramms.

| Du wählst                                                  | Was im Text geschieht                                                |
| ---------------------------------------------------------- | -------------------------------------------------------------------- |
| Ein Design                                                 | Eine Zeile `theme` wird geschrieben, dieselbe, die du tippen würdest |
| `default`                                                  | Die Zeile `theme` wird wieder entfernt                               |
| Ein Design, wenn die Ansicht eine eigene Zeile `theme` hat | Diese Zeile ändert sich                                              |

## Mermaid-, PlantUML- und andere Diagramme importieren

**Import…** wandelt ein Diagramm aus einem anderen Werkzeug in DiaDraw-Text um. Es liest Mermaid, PlantUML, Structurizr DSL, draw.io, BPMN 2.0, DMN und CMMN 1.1.

1. Drücke **Import…**.
2. Füge das Diagramm ein oder wähle eine Datei. Wähle unter **Format** das Format; bei einer Datei erkennt es der Editor am Dateinamen.
3. Drücke **Import**.

Der Import ersetzt den Text im Editor, und Strg+Z holt den alten zurück. Was sich nicht übernehmen ließ, steht unter dem Editor, du kannst es also von Hand ergänzen. So ziehst du Diagramme schnell aus Mermaid- oder PlantUML-Makros nach DiaDraw um.

## Ein Diagramm als Bild speichern

Zeige auf ein Diagramm in der Seite, und in seiner Ecke erscheinen zwei Schaltflächen. **SVG** und **PNG** speichern das Diagramm als Datei, die nach der Ansicht benannt ist. Das PNG ist doppelt so groß wie das Diagramm, damit es auf Folien scharf ist.

## Die Seite exportieren

Der PDF- und Word-Export von Confluence kann die App nicht ausführen. Das Makro zeigt dort den Text des Diagramms als Codeblock unter den Worten **DiaDraw diagram**. Muss ein Export das Bild zeigen, speichere das Diagramm als SVG oder PNG und hänge es an.

## Diagramme aus einem Repository veröffentlichen

Liegen deine Diagramme als `.draw`-Dateien in einem Repository, veröffentliche sie auf einer Seite, statt sie in Makros einzufügen. Das Werkzeug zeichnet jede Ansicht jeder Datei als SVG und hängt sie an die Seite an:

| Die Datei hat           | Name des Anhangs                              |
| ----------------------- | --------------------------------------------- |
| Eine oder keine Ansicht | `checkout.svg`                                |
| Mehrere Ansichten       | `checkout-<view>.svg`, einer für jede Ansicht |

Erneutes Veröffentlichen fügt jedem Anhang, dessen Zeichnung sich geändert hat, eine neue Version hinzu und überspringt den Rest. Die Bilder auf der Seite folgen also dem Repository.

Füge einen Anhang einmal in die Seite ein, und spätere Veröffentlichungen aktualisieren ihn an Ort und Stelle. Nimm dafür die Bildauswahl von Confluence, oder lass `--insert` ein Bild jedes neuen Anhangs ans Ende der Seite setzen.

### Aus einem Terminal

Wenn das Repository gebaut ist (siehe die [README der App](../../src/apps/confluence/README.md)):

```bash
export CONFLUENCE_BASE_URL=https://example.atlassian.net
export CONFLUENCE_EMAIL=you@example.com
export CONFLUENCE_API_TOKEN=…   # from id.atlassian.com, Security, API tokens
node path/to/diadraw/src/apps/confluence/dist/cli.js publish docs/diagrams/*.draw --page 123456 --insert
```

| Option          | Wirkung                                                                     |
| --------------- | --------------------------------------------------------------------------- |
| `--page <id>`   | Die Seite, an die angehängt wird: die Zahl in ihrer Adresse, nach `/pages/` |
| `--view <name>` | Veröffentlicht nur diese Ansicht; wiederhole die Option für mehrere         |
| `--insert`      | Setzt ein Bild jedes neuen Anhangs ans Ende der Seite                       |
| `--dry-run`     | Zeichnet die Dateien und nennt die Anhänge, ohne Confluence anzusprechen    |

Eine Datei mit Fehlern bricht die Veröffentlichung ab und zeigt sie, wie `diadraw check`. Site und Konto lassen sich auch als `--base-url` und `--email` angeben. Das Token wird nur aus `CONFLUENCE_API_TOKEN` gelesen und bleibt so aus dem Verlauf der Shell heraus.

### In GitHub Actions

Die Action `DiaDraw to Confluence` macht dasselbe bei jedem Push. Bewahre das Konto und sein API-Token in den Secrets des Repositorys auf:

```yaml
name: Diagrams to Confluence
on:
  push:
    branches: [main]
    paths: ['docs/diagrams/**']
jobs:
  publish:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - uses: nullptr-soft/diadraw/src/apps/confluence@main
        with:
          files: docs/diagrams/**/*.draw
          page-id: '123456'
          base-url: https://example.atlassian.net
          email: ${{ secrets.CONFLUENCE_EMAIL }}
          api-token: ${{ secrets.CONFLUENCE_API_TOKEN }}
```

Zwei weitere Eingaben entsprechen den Optionen im Terminal: `views`, eine Liste von Ansichtsnamen mit Leerzeichen dazwischen, und `insert: 'true'`.

Die Action baut bei jedem Lauf den Kern von DiaDraw, was ein paar Minuten dauert, bis der Kern als Paket veröffentlicht ist.

## Die App installieren

Die App ist noch nicht im Atlassian Marketplace. Ein Site-Administrator installiert sie aus dem DiaDraw-Repository mit dem Befehlszeilenwerkzeug von Forge; die Schritte stehen in [src/apps/confluence/README.md](../../src/apps/confluence/README.md).
