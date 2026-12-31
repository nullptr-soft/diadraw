# Importeigenschaften entfernen

Ein Import behält einige Daten des anderen Werkzeugs als Eigenschaften, die im Text erscheinen:

```
api = process "API" prop "drawio.id" "2" prop "drawio.style" "rounded=1;whiteSpace=wrap;html=1;"
```

Willst du das Diagramm in DiaDraw weiter bearbeiten und nie zurückschicken, kannst du sie herausnehmen.

| Wo                                 | Wie                                                                                                                                              |
| ---------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------ |
| In der Web-App und der Desktop-App | Wähle **Diagram ▸ Remove import properties**                                                                                                     |
| Auf der Befehlszeile               | `diadraw strip shop.draw --write` oder `-o out.draw` für eine Kopie, die die Datei unberührt lässt; ohne beides gibt der Befehl das Ergebnis aus |
| In einem KI-Agenten                | Das [Werkzeug](agents.md#was-der-agent-kann) `strip`, für Dateien mit `write: true`                                                              |

In den Apps holt ein einziges **Undo** (Ctrl+Z oder ⌘Z auf dem Mac) sie zurück.

## Was geht und was bleibt

| Verschwindet        | Geschrieben vom Import aus | Wozu sie da sind                                                                                                               |
| ------------------- | -------------------------- | ------------------------------------------------------------------------------------------------------------------------------ |
| Alle `drawio.*`     | draw.io                    | Das meiste davon liest der draw.io-Export: ID, Stil, HTML-Beschriftung und Verankerung jeder Zelle. Die Ebene ist nur vermerkt |
| `structurizr.style` | Structurizr                | Ein Vermerk der Stile des Elements. Die, die der Import kennt, hat er in ein Aussehen umgesetzt; die anderen stehen nur hier   |

Alles andere bleibt, wie du es geschrieben hast, samt Kommentaren: Namen, Notizen, Aussehen, Positionen und die Eigenschaften mit deinen eigenen Daten. Ebenso bleiben diese Eigenschaften anderer Importe:

| Bleibt                            | Geschrieben vom Import aus | Warum                                               |
| --------------------------------- | -------------------------- | --------------------------------------------------- |
| `sprite`, `type`, `order`, `tags` | C4-PlantUML                | Nichts unterscheidet sie von deinen                 |
| `bpmn.*`                          | BPMN                       | Der [BPMN-Export](exporting.md) schreibt sie zurück |
| `dmn.id`, `cmmn.id`               | DMN, CMMN                  | Es sind die eigenen IDs der Datei                   |

Nur die geöffnete Datei ändert sich. Andere Dateien, die sie importiert, behalten ihre.

## Was es ändert

Das Diagramm wird gleich gezeichnet, bis auf die Typzeile einer Form aus der C4-Palette von draw.io, die weiterhin `drawio.style` liest.

Ein späterer Export nach draw.io gibt jeder Zelle eine neue ID und bildet ihren Stil aus ihrem Aussehen. Was nur die Daten von draw.io selbst sagten, ist weg:

- Eine Schablonenform kommt als abgerundeter Kasten zurück.
- Eine Beschriftung verliert die Farben und Schriften ihrer Teile.
- Eine Verankerung oder ein ergänztes Startereignis wird zu einer gewöhnlichen Zelle.

Auf der Befehlszeile gibt es kein Rückgängig, behalte also die `.drawio`-Datei oder eine Kopie.

Repariere eine Datei aus [einem älteren Import](../dsl/drawio-diagrams.md#eine-datei-aus-einem-älteren-import), die einen Fehler meldet, bevor du ihre Eigenschaften entfernst. Ohne `drawio.id` wird aus diesem Fehler je einer für jedes Aussehen, und keiner davon sagt, dass du `theme drawio` schreiben sollst.

Wie du die Eigenschaften von draw.io von Anfang an weglässt, steht unter [Ohne draw.io-Eigenschaften importieren](../dsl/drawio-diagrams.md#importieren-ohne-drawio-eigenschaften).
