# Den Text formatieren

**Format source** räumt den Text des geöffneten Diagramms auf. Der Befehl rückt jede Zeile danach ein, wie tief sie in `{ … }`-Blöcken steht, und gleicht die Leerzeichen zwischen den Wörtern an. So liest sich von Hand getippter oder eingefügter Text wie der Rest.

```
model {
    customer=person "Customer"
  shop = system "Shop" {
  web = container "Web app"   classifier "React"
      }
customer->shop.web "places order"   // the main flow
}
```

wird zu

```
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
  }
  customer -> shop.web "places order" // the main flow
}
```

Das Formatieren ist eine einzige Änderung, ein einziges **Undo** (⌘Z oder Ctrl+Z) nimmt es also zurück.

## Wo du es findest

| Wo                                 | Wähle                                                                                                                         |
| ---------------------------------- | ----------------------------------------------------------------------------------------------------------------------------- |
| In der Web-App und der Desktop-App | **Edit ▸ Format source** oder **Format source** im Menü **⋯** neben der Überschrift **Source** oder im Kontextmenü des Textes |
| In VS Code                         | **Format Document**, das auch bei `.draw`-Dateien funktioniert                                                                |
| Überall                            | Die Tastenkombination ⇧⌥F (Umschalt+Alt+F). In VS Code unter Linux ist es Ctrl+Umschalt+I                                     |

Die drei Einstellungen dazu stehen im Menü **⋯** neben der Überschrift **Source**, und die App merkt sie sich für alle Diagramme. In VS Code öffnest du **Settings** und suchst nach `diadraw.format`.

| Einstellung          | Auswahl                                     | Wenn du nichts wählst | In VS Code                                                     |
| -------------------- | ------------------------------------------- | --------------------- | -------------------------------------------------------------- |
| **Indentation**      | 2, 3, 4 oder 8 Leerzeichen                  | 2 Leerzeichen         | Die Tabulatorgröße des Editors selbst, bis zu 8 Leerzeichen    |
| **Wrap properties**  | Never, Longer Than 80, 100 oder 120, Always | Never                 | **Wrap Properties**: `never`, `80`, `100`, `120` oder `always` |
| **Group statements** | Ein oder aus                                | Aus                   | **Group Statements**                                           |

## Was es ändert

Das Formatieren ändert nur Leerraum und leere Zeilen.

| Was                                      | Nach dem Formatieren                                                                                                        |
| ---------------------------------------- | --------------------------------------------------------------------------------------------------------------------------- |
| Eine Zeile                               | Um die Einrückungsgröße eingerückt, für jede `{`, in der sie steht                                                          |
| Eine Zeile, die eine Anweisung fortsetzt | Einen Schritt weiter als die Zeile, in der ihre Anweisung beginnt                                                           |
| Ein Kommentar in einer eigenen Zeile     | Eingerückt wie die Zeile darunter oder vor einer `}` wie die Anweisungen des Blocks                                         |
| Eine `{` am Zeilenanfang                 | Eingerückt wie ihre Anweisung                                                                                               |
| Wörter                                   | Ein Leerzeichen Abstand: eines um `=` und Pfeile, nach einem Komma und vor einem Kommentar mit `//`, keines vor einem Komma |
| Das Ende einer Zeile                     | Seine Leerzeichen verschwinden, außer nach einer noch nicht geschlossenen Zeichenkette                                      |
| Leere Zeilen                             | Aus zwei oder mehr wird eine, und die direkt nach einer `{` oder direkt vor einer `}` verschwinden                          |

Welche Zeilen eine Anweisung fortsetzen, ergibt sich aus dem Text, wie du ihn geschrieben hast, nach den [Zeilenregeln](../dsl/lines.md). Eine Zeile, die tiefer eingerückt ist als die Zeile, in der ihre Anweisung beginnt, bleibt einen Schritt tiefer. Das Formatieren verschiebt also nie eine Zeile von einer Anweisung in eine andere.

Sonst ändert sich nichts:

- Anweisungen bleiben in der Reihenfolge, in der du sie geschrieben hast, solange du [Group statements](#anweisungen-gruppieren) nicht einschaltest.
- Kommentare bleiben, wo sie sind.
- Zeilen werden nie verbunden oder geteilt, solange du [Wrap properties](#eigenschaften-umbrechen) nicht einschaltest.
- Die Zeilen innerhalb eines Blockstrings `"""` wandern mit der Zeile, in der er beginnt, die Beschreibung liest sich danach also genauso.

Auch Text mit Fehlern wird formatiert. Wo das Einrücken seine Bedeutung ändern würde, behält jede Zeile die Einrückung, die du ihr gegeben hast.

## Einrückungsgröße

Die Einrückungsgröße sagt, wie viele Leerzeichen jede Einrückungsebene einnimmt. Auch die Taste **Tab** richtet sich im Text danach:

| Taste                                                  | Im Text                                                                                                        |
| ------------------------------------------------------ | -------------------------------------------------------------------------------------------------------------- |
| **Tab**                                                | Schreibt Leerzeichen bis zur nächsten Einrückungsposition oder rückt die ausgewählten Zeilen um eine Ebene ein |
| **Umschalt+Tab**                                       | Nimmt eine Ebene weg                                                                                           |
| **Tab**, solange die Vervollständigungsliste offen ist | Übernimmt den ausgewählten Eintrag                                                                             |
| **Esc**, dann **Tab**                                  | Bewegt den Fokus aus dem Text heraus                                                                           |

## Eigenschaften umbrechen

Ein Element oder eine Beziehung mit vielen Eigenschaften, etwa aus draw.io importiert, ergibt eine lange Textzeile. **Wrap properties** setzt jede Eigenschaft in eine eigene Zeile, ausgerichtet unter der Art nach `=` oder bei einer Beziehung ohne Namen um einen Schritt eingerückt:

```
n1_0 = process "1.0"
       tag "blue ellipse"
       prop "drawio.id" "4"
```

| Auswahl                                                      | Eine Anweisung bekommt eine Eigenschaft pro Zeile                                                 |
| ------------------------------------------------------------ | ------------------------------------------------------------------------------------------------- |
| **Never**, die Voreinstellung                                | Nie: Zeilenumbrüche bleiben, wo du sie gesetzt hast                                               |
| **Longer Than 80**, **Longer Than 100**, **Longer Than 120** | Wenn sie in einer Zeile länger als so viele Zeichen wäre. Eine kürzere kommt wieder in eine Zeile |
| **Always**                                                   | Wenn sie zwei oder mehr Eigenschaften hat. Mit nur einer bleibt sie in einer Zeile                |

Umbrochen werden nur die Deklarationen von Elementen und die Beziehungen in `model`, sonst nichts. Ihre Eigenschaften sind `classifier`, `tag`, `description`, `prop`, `in`, `on` und die Fakten ihrer Art, etwa `trigger` oder `condition`.

Die Zeilen in den Abschnitten einer Klasse (`attribute …`, `method …`) und die Enden einer Beziehung (`source …`, `target …`) bekommen immer eigene Zeilen, wenn das Umbrechen eingeschaltet ist. Sie stehen einen Schritt eingerückt, wie `diadraw format` sie schreibt, oder richten sich an den anderen Eigenschaften aus, wenn auch diese umbrochen sind.

Manche Anweisungen werden nicht so umbrochen, wie du es vielleicht erwartest:

- Eine Anweisung behält ihre eigenen Zeilenumbrüche, wenn zwischen ihren Eigenschaften ein Kommentar oder ein Blockstring `"""` steht und wenn ihr Verschieben ändern würde, wie DiaDraw sie liest.
- In einem Text mit Fehlern kann ein Fehler das Umbrechen im ganzen betroffenen Block `model { … }` verhindern, bis er behoben ist.
- Ein Kommentar mit `//` am Ende einer Anweisung zählt nicht zu ihrer Länge.
- **Never** behält die Zeilen bei, rückt aber jede umbrochene Eigenschaft um einen Schritt ein, wie jede Zeile, die eine Anweisung fortsetzt.

## Anweisungen gruppieren

**Group statements** ordnet die Anweisungen jedes Blocks `model { … }` und des `{ … }`-Blocks jedes Elements darin in Gruppen: zuerst die Elemente (mit den `group`-Blöcken), dann die Beziehungen, dann die Szenarien. Zwischen zwei Gruppen kommt eine leere Zeile.

```
model {
  customer = person "Customer"
  customer -> shop "places order"
  shop = system "Shop"
}
```

wird zu

```
model {
  customer = person "Customer"
  shop = system "Shop"

  customer -> shop "places order"
}
```

Innerhalb einer Gruppe behalten die Anweisungen deine Reihenfolge und die leeren Zeilen, die du zwischen sie gesetzt hast. Für den Rest gelten diese Regeln:

- Eine Anweisung nimmt ihre Kommentare mit: die zwischen ihr und der vorherigen Anweisung und einen Kommentar am Ende ihrer letzten Zeile.
- Kommentare nach der letzten Anweisung eines Blocks bleiben an seinem Ende.
- Ansichten, Stile und Designs werden nicht gruppiert, und auch die Reihenfolge der Blöcke in der Datei ändert sich nicht.

Das Diagramm bleibt gleich, deshalb behält ein Block seine Reihenfolge, wenn das Gruppieren die Zeichnung ändern würde. Das ist der Fall, wenn eine Beziehung hinter ein Element rücken würde, dessen eigener `{ … }`-Block Beziehungen enthält: DiaDraw zeichnet Beziehungen in der Reihenfolge des Textes, die spätere liegt also oben.

Der eigene Block des Elements wird trotzdem gruppiert. Auch ein Block, der sich nicht lesen lässt, der zwei Anweisungen in einer Zeile hat oder dessen `}` in derselben Zeile auf eine Anweisung folgt, behält seine Reihenfolge.

## Auf der Befehlszeile

`diadraw format` ist ein anderes Werkzeug. Es schreibt die Datei aus dem Diagramm selbst in der einen kanonischen Form von DiaDraw neu, bringt die Anweisungen also in seine eigene Reihenfolge und lässt Kommentare weg.
