# Tabellen, Zeilen, Kategoriemengen und Bögen

Vier Grundformen zeichnen die Elemente einer Art aus dem, was in ihnen steht, oder aus ihren Linien. Die Bibliothek `er` verwendet alle vier.

| Eine Art auf der Grundform | Wird gezeichnet als                                                                       | In der Bibliothek `er`                  |
| -------------------------- | ----------------------------------------------------------------------------------------- | --------------------------------------- |
| `table`                    | Eine Tabelle: ihr Name in einer Kopfzeile und ihre Kinder als Zeilen                      | `entity`, `relationship`, `associative` |
| `row`                      | Eine Zeile einer Tabelle                                                                  | `attribute`                             |
| `category`                 | Ein Kreis zwischen dem Element, das seine Linien gemeinsam haben, und ihren anderen Enden | `category`                              |
| `arc`                      | Ein Bogen quer über seine Linien, nahe dem Element, das sie gemeinsam haben               | `arc`                                   |

## Tabellen

Eine Art auf `table` zeichnet ein Element als Tabelle, wenn alle seine Kinder als `row` gezeichnet werden. Der Name kommt in eine Kopfzeile und jedes Kind darunter als Zeile. Das Layout platziert eine Zeile nicht als eigenen Kasten.

| Was die Tabelle enthält                             | Wie sie gezeichnet wird                   |
| --------------------------------------------------- | ----------------------------------------- |
| Zeilen und Ports an der Tabelle selbst              | Als Tabelle: Ein solcher Port zählt nicht |
| Irgendein anderes Kind oder ein Port an einer Zeile | Als gewöhnlicher Container                |

## Zeilen

Eine Art auf `row` ist eine solche Zeile: ihr Name in einer Textzeile, ihre Klassifikatoren rechts und eine Spalte für ihre Zeichen.

- Die Kinder einer Zeile sind Zeilen derselben Tabelle, eingerückt.
- Eine Linie zu einer Zeile verlässt die Tabelle seitlich auf der Höhe dieser Zeile, auch wenn sie als Konnektoren gezeichnet wird.

### Zeichen

`marks` sagt, was eine Zeile für einen Fakt zeigt, den sie angibt.

| Das Zeichen                                | Eine Zeile mit    | Zeigt                     |
| ------------------------------------------ | ----------------- | ------------------------- |
| `"key": { "text": "PK" }`                  | `key`             | `PK`                      |
| `"alternate": {}`, ein Zeichen ohne `text` | `alternate "AK1"` | Den Wert des Fakts, `AK1` |

Eine Notation kann die Schlüsselzeilen einer Tabelle an den Anfang setzen, über einen Strich: siehe `keyArea` in [Was nur eine Notation zeichnet](notation-drawings.md#der-schlüsselbereich-von-idef1x).

### Keine Abschnitte

Weder eine Tabelle noch eine ihrer Zeilen nimmt Abschnittszeilen an. Die Zeilen einer Tabelle und die unter einer Zeile eingerückten Zeilen sind Elemente darin. Ein Abschnitt an einer solchen Art ist deshalb eine Warnung und eine Zeile darin ein Fehler.

## Kategoriemengen

Eine Art auf `category` wird aus den Linien gezeichnet, die mit `in` ihr Element nennen, als Kreis zwischen dem Element, das sie gemeinsam haben, und ihren anderen Enden: siehe [Kategoriemengen und exklusive Bögen](../dsl/category-sets-and-exclusive-arcs.md).

Der Kreis bezieht seine Zeichen aus den Fakten, die die Art deklariert, wie geschrieben oder mit ihren Vorgaben:

| Der Fakt                    | Was der Kreis zeigt   |
| --------------------------- | --------------------- |
| `overlap` ist `overlapping` | `o`                   |
| `overlap` ist etwas anderes | `d`                   |
| `complete` ist `true`       | Einen doppelten Stamm |

Eine Art, die keinen der beiden Fakten deklariert, zeichnet `d` und einen einfachen Stamm.

## Exklusive Bögen

Eine Art auf `arc` wird quer über ihre Linien gezeichnet, nahe dem Element, das sie gemeinsam haben, und nimmt im Layout keinen Platz ein.
