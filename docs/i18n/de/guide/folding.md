# Blöcke im Text einklappen

In einem langen Diagramm findest du dich leichter zurecht, wenn einige seiner Blöcke eingeklappt sind. Das Einklappen verbirgt die Zeilen eines Blocks im Textbereich und ändert sonst nichts.

## Ein- und ausklappen

Jeder Block über mehrere Zeilen hat am Rand, zwischen den Zeilennummern und dem Text, einen kleinen Pfeil: `⌄`, solange der Block offen ist, `›`, solange er eingeklappt ist.

| Ziel                   | So geht es                                                                                   |
| ---------------------- | -------------------------------------------------------------------------------------------- |
| Einen Block einklappen | Klicke auf sein `⌄` oder drücke Ctrl+Umschalt+[ mit der Schreibmarke in seiner ersten Zeile  |
| Ihn ausklappen         | Klicke auf sein `›` oder das `…` nach seiner `{` oder drücke Ctrl+Umschalt+] in seiner Zeile |
| Alle Blöcke einklappen | Drücke Ctrl+Alt+[                                                                            |
| Alle Blöcke ausklappen | Drücke Ctrl+Alt+]                                                                            |

Auf dem Mac sind die Tasten für einen einzelnen Block ⌘⌥[ und ⌘⌥].

Ein eingeklappter Block behält seine erste Zeile, mit `…` nach der `{`, und seine `}` rückt direkt darunter:

```
⌄ model {
›   shop = system "Shop" {…
    }
    customer -> shop "buys"
  }
```

## Was sich einklappen lässt

- der `model`-Block und jede `view`;
- ein Element mit untergeordneten Elementen, etwa ein System mit seinen Containern oder eine Gruppe;
- ein Szenario und jeder Rahmen darin, etwa `alt` und sein `else`;
- ein `style`- oder `theme`-Block.

Ein Block in einer einzigen Zeile hat keinen Pfeil.

## Was das Einklappen nicht berührt

Das Einklappen ändert nur, was der Textbereich zeigt. Datei, Zeichenfläche und Rückgängig bleiben unberührt, und beim Kopieren oder Speichern bleiben alle Zeilen erhalten.

| Wenn du                                               | Der eingeklappte Block                           |
| ----------------------------------------------------- | ------------------------------------------------ |
| Den Text um ihn herum bearbeitest                     | Bleibt eingeklappt                               |
| Eine Änderung rückgängig machst oder wiederholst      | Bleibt eingeklappt                               |
| Eines seiner Elemente auf der Zeichenfläche auswählst | Öffnet sich, um die Zeile des Elements zu zeigen |

## In den anderen Editoren

Die Desktop-App und der Editor des Confluence-Makros klappen ein wie die Web-App. In VS Code gibt der Sprachserver von DiaDraw dieselben Blöcke an das eigene Einklappen des Editors weiter.
