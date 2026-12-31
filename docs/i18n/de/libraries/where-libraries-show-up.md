# Wo Bibliotheken auftauchen

Die Bibliotheken eines Dokuments werden überall verwendet, wo das Dokument gelesen wird.

| Wo                         | Was Bibliotheken dort tun                                                                          |
| -------------------------- | -------------------------------------------------------------------------------------------------- |
| Die CLI                    | `render` und `check` finden die Bibliotheken des Dokuments; `render` zeichnet sie                  |
| Der Language Server        | Vervollständigt die Namen einer Bibliothek und warnt vor einem Namen, den die Bibliothek nicht hat |
| Der Web-Editor             | **Add shape** listet die Arten, Formen und Fragmente der eingebauten Bibliotheken auf              |
| Eine Ansicht               | `notation alias:name` zeichnet die Arten der Bibliothek anders                                     |
| Ein Dokument, eine Ansicht | `theme alias:name` wählt ein Design der Bibliothek                                                 |
| Der Renderer               | Zeichnet die Formen, Arten und Beziehungsarten einer Bibliothek, die ihm die Anwendung gibt        |

## Der Language Server

Die Vervollständigung bietet an, was die Bibliotheken des Dokuments enthalten:

| Nach                               | Was sie anbietet                                                      |
| ---------------------------------- | --------------------------------------------------------------------- |
| `import "`                         | Bibliotheksnamen                                                      |
| `shape`                            | Die Formen der Bibliotheken                                           |
| Einem Alias und seinem Doppelpunkt | Die Namen dieser Bibliothek                                           |
| `=`                                | Die Arten der Bibliotheken                                            |
| `-[`                               | Die Beziehungsarten der Bibliotheken                                  |
| Einer neuen Zeile in `model { … }` | Fragmente zum Einfügen, mit ihren Parametern als Felder zum Ausfüllen |
| `notation`                         | Die Notationen der Bibliotheken                                       |
| `theme`                            | Die Designs der Bibliotheken                                          |

Eine Stelle mit mehr als 400 möglichen Namen zeigt stattdessen den Alias jeder Bibliothek mit Doppelpunkt. Die Namen kommen, sobald etwas getippt ist.

Eine fehlende Bibliothek, eine unbekannte Form und eine unbekannte Art sind Warnungen. Ebenso eine Notation und ein Design, die die Bibliothek nicht hat; auch `diadraw check` und `diadraw render` melden sie.

## Der Web-Editor

**Add shape** öffnet eine Liste der eingebauten Arten und der Arten, Formen, zusammengesetzten Formen und Fragmente jeder eingebauten Bibliothek. Ihr Suchfeld durchsucht sie alle, nach Namen und nach Schlagwort. [Ein Symbol hinzufügen](../guide/flowcharts.md#ein-symbol-hinzufügen) zeigt die Liste.

| Was du anklickst | Was es schreibt                                        |
| ---------------- | ------------------------------------------------------ |
| Eine Form        | Ein Element und einen Stilblock, der ihm die Form gibt |
| Eine Art         | Ein Element dieser Art                                 |
| Ein Fragment     | Den Text des Fragments, am Ende des Modells            |

Das Erste, was du aus einer Bibliothek einfügst, schreibt auch deren `import`. Rückgängig nimmt das Eingefügte in einem Schritt zurück und das `import` in einem zweiten.

### Die Reihenfolge in der Liste einer Bibliothek

**Add shape** listet den Inhalt einer Bibliothek nach Kategorien auf. Die Reihenfolge hängt von dem ab, was keine Art ist: Formen, zusammengesetzte Formen und Fragmente.

| Was keine Art ist                                   | Die Reihenfolge                                                  |
| --------------------------------------------------- | ---------------------------------------------------------------- |
| Alles steht in Kategorien, die auch Arten enthalten | Die Kategorien, wie `kinds` im Manifest sie zum ersten Mal nennt |
| Etwas steht in einer Kategorie ohne Arten           | Die Reihenfolge des Kerns: zuerst Formen, dann Arten             |

Im ersten Fall listet jede Kategorie ihre Arten in der Reihenfolge des Manifests auf und danach das Übrige.

## Notationen und Designs

Eine Ansicht wählt die Notation einer Bibliothek mit `notation alias:name`. Ein Dokument oder eine Ansicht wählt das Design einer Bibliothek mit `theme alias:name`. Die Web-App, die Desktop-App und die VS-Code-Erweiterung bieten die Notationen im Bereich für Design und Stile an, unter **This view's notation**.

## In einem Programm

[Der Code von DiaDraw](../guide/code.md#bibliotheken-in-c) listet auf, wonach ein Programm, das den Kern aufruft, eine Bibliothek fragt.
