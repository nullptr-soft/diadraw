# Die Bibliothek er

`import "er"` gibt dir die Arten für Entity-Relationship-Diagramme: `customer = er:entity "Customer"`. Eine Entität wird als Tabelle ihrer Attribute gezeichnet und eine Linie zwischen zwei Entitäten in der Krähenfuß-Notation. Eine Ansicht kann stattdessen die Notation von Chen, IDEF1X oder Barker wählen.

```diadraw example
import "er"

model {
  customer = er:entity "Customer" {
    id = er:attribute classifier "uuid" key true
    email = er:attribute classifier "text" alternate "AK1"
  }
  purchase = er:entity "Order" {
    number = er:attribute key true
    customerId = er:attribute "customer_id" foreign true
  }
  line = er:entity "Order line" {
    position = er:attribute partial true
    quantity = er:attribute
  }

  customer -[er:relates]-> purchase "places"
    source multiplicity "1"
    target multiplicity "0..*"
  purchase -[er:relates]-> line "contains" identifying true
    source multiplicity "1"
    target multiplicity "1..*"
}

view orders {
  include *
  layout direction right
}
```

Wie du ein solches Diagramm in der App zeichnest, zeigt die Seite [ER-Diagramme auf der Zeichenfläche zeichnen](../guide/er-diagrams.md).

## Alle Arten

[Alle Arten der Bibliothek er](../../assets/builtin/er/diadraw-library.json)

### Alle Arten von Linien

Die Zeichen an den Enden einer Linie kommen aus ihren [Zeilen für die Multiplizität](#die-multiplizität-an-jedem-ende), wie hier an `er:relates`. Auch `er:participates` nimmt sie an.

[Alle Arten von Linien der Bibliothek er](../../assets/builtin/er/diadraw-library.json#relationships)

## Arten

| Art               | Was es ist                                                                   | Gezeichnet als              |
| ----------------- | ---------------------------------------------------------------------------- | --------------------------- |
| `er:entity`       | Eine Entität                                                                 | Eine Tabelle                |
| `er:attribute`    | Ein Attribut des Elements, in dem es steht                                   | Eine Zeile dieser Tabelle   |
| `er:relationship` | Eine Beziehung mit eigenen Attributen oder zwischen drei oder mehr Entitäten | Eine Tabelle                |
| `er:associative`  | Eine Beziehung, die zugleich eine Entität ist und eigene Beziehungen hat     | Eine Tabelle                |
| `er:category`     | Eine Menge von Subtypen                                                      | Ein Kreis auf ihren Linien  |
| `er:arc`          | Eine Auswahl: Für jede Instanz gilt eine ihrer Linien                        | Ein Bogen über ihren Linien |

- Der Typ eines Attributs ist sein Klassifikator: `classifier "uuid"`.
- Ein zusammengesetztes Attribut enthält seine Teile, die selbst Attribute sind.
- Attribute sind Elemente, daher ist eine Zeile `attribute "…"` in einer Entität ein Fehler: Diese Arten deklarieren keine Abschnitte.

`er:category` und `er:arc` enthalten Linien, keine Elemente. Eine Kategoriemenge kann `complete true` und `overlap overlapping` angeben. Beides zeigt die Seite [Kategoriemengen und exklusive Bögen](../dsl/category-sets-and-exclusive-arcs.md).

## Die Fakten eines Attributs

| Fakt               | Das Attribut                                   | Seine Zeile                          |
| ------------------ | ---------------------------------------------- | ------------------------------------ |
| `key true`         | Gehört zum Primärschlüssel                     | `PK` vor einem unterstrichenen Namen |
| `partial true`     | Gehört zum Schlüssel einer schwachen Entität   | `PK` vor einem unterstrichenen Namen |
| `foreign true`     | Stammt aus dem Schlüssel einer anderen Entität | `FK` vor dem Namen                   |
| `alternate "AK1"`  | Gehört zum Alternativschlüssel `AK1`           | Der Text des Fakts vor dem Namen     |
| `multivalued true` | Hat mehrere Werte                              | Kein Zeichen                         |
| `derived true`     | Wird aus anderen berechnet                     | Kein Zeichen                         |
| `optional true`    | Muss keinen Wert haben                         | Kein Zeichen                         |

Ein Attribut kann zu mehreren Alternativschlüsseln gehören: `alternate "AK1, AK2"`. Die Fakten ohne Zeichen sind in den [anderen Notationen](#die-anderen-notationen) zu sehen.

## Linien

| Art               | Quelle                      | Ziel                                                 |
| ----------------- | --------------------------- | ---------------------------------------------------- |
| `er:relates`      | Eine Entität                | Eine andere Entität                                  |
| `er:participates` | Eine Entität, die teilnimmt | Die Beziehung oder die assoziative Entität           |
| `er:subtype`      | Ein Subtyp                  | Sein Supertyp, meist mit einem `er:category` in `in` |

`er:relates` verbindet auch zwei Attribute, für einen Fremdschlüssel, der von Zeile zu Zeile gezeichnet ist. Eine Linie, die an einem Attribut endet, verlässt die Tabelle direkt an dessen Zeile.

### Die Multiplizität an jedem Ende

Die Multiplizität eines Endes sagt, wie viele von diesem Ende zu einem vom anderen gehören. Im Beispiel hat ein Kunde `"0..*"` Bestellungen, und eine Bestellung hat `"1"` Kunden.

| Multiplizität | Bedeutet                        | Gezeichnet als               |
| ------------- | ------------------------------- | ---------------------------- |
| `"1"`         | Genau eins                      | Zwei Striche                 |
| `"0..1"`      | Null oder eins                  | Ein Ring und ein Strich      |
| `"1..*"`      | Eins oder mehr                  | Ein Strich und ein Krähenfuß |
| `"0..*"`      | Null oder mehr                  | Ein Ring und ein Krähenfuß   |
| `"*"`         | Viele, ohne angegebenes Minimum | Ein Krähenfuß                |
| `"N"`, `"M"`  | Dasselbe, wie Chen es schreibt  | Ein Krähenfuß                |
| Jede andere   | Was sie sagt                    | Der Text am Ende der Linie   |

### Identifizierende Beziehungen

Eine Linie `er:relates` ist gestrichelt. Mit `identifying true` ist sie durchgezogen, und die Entität, an der sie endet, ist **schwach**: Man erkennt sie nur über die andere, wie eine Bestellposition über ihre Bestellung.

Auch ein `er:relationship` hat den Fakt `identifying`.

## Die anderen Notationen

Eine Ansicht zeichnet dasselbe Modell mit `notation er:chen`, `notation er:idef1x` oder `notation er:barker` in einer anderen Notation. Ein gezeichnetes Beispiel für jede hat die Seite [Was nur eine Notation zeichnet](notation-drawings.md).

### Die Notation von Chen

| Das Modell hat                    | Gezeichnet als                                                      |
| --------------------------------- | ------------------------------------------------------------------- |
| Eine Entität                      | Ein Kasten, doppelt, wenn die Entität schwach ist                   |
| Ein Attribut                      | Ein Oval, verbunden mit seinem Besitzer                             |
| `key` oder `partial`              | Ein unterstrichener Name                                            |
| `multivalued`                     | Ein doppeltes Oval                                                  |
| `derived`                         | Ein gestricheltes Oval                                              |
| `er:relationship`                 | Eine Raute, doppelt bei `identifying`                               |
| Eine Linie `er:relates`           | Dieselbe Raute zwischen den beiden Entitäten                        |
| Ein Ende einer Linie `er:relates` | `1` oder `N`; `"M"`, `"2..5"` oder `"7"` so, wie es geschrieben ist |
| Eine Kategoriemenge               | Ein Kreis, wie in der Krähenfuß-Notation                            |

Eine Linie `er:participates` hat denselben Text am Ende bei der Entität: `1`, `N` oder so, wie er geschrieben ist. Ihr anderes Ende sagt, wie oft die Entität teilnimmt:

| Die Multiplizität bei der Beziehung | Gezeichnet als                               |
| ----------------------------------- | -------------------------------------------- |
| `"1..*"`                            | Eine doppelte Linie: Jede Entität nimmt teil |
| `"0..*"`, `"*"` oder keine          | Eine einfache Linie                          |
| Jede andere, zum Beispiel `"0..1"`  | Ein Paar `(min,max)`, etwa `(0,1)`           |

### Die Notation IDEF1X

| Das Modell hat            | Gezeichnet als                                               |
| ------------------------- | ------------------------------------------------------------ |
| Eine Entität              | Eine Tabelle, mit runden Ecken, wenn die Entität schwach ist |
| `key`                     | Die Zeile des Attributs über der Linie, ohne `PK`            |
| `partial`                 | Kein Zeichen, und die Zeile bleibt unter der Linie           |
| `foreign` und `alternate` | `FK` und der Text des Alternativschlüssels                   |
| `er:relates`              | Eine gestrichelte Linie, durchgezogen bei `identifying`      |

Nur `er:entity` hat die Linie unter seinem Schlüssel, und nur `er:relates` hat die Punkte: `er:participates` behält seine Krähenfüße.

Ein Punkt an einem Ende sagt, dass es mehrere sein können, oder er markiert das Ziel:

| Multiplizität                 | Am Ziel           | An der Quelle     |
| ----------------------------- | ----------------- | ----------------- |
| `"1"`                         | Ein Punkt mit `1` | Kein Zeichen      |
| `"0..1"`                      | Ein Punkt mit `Z` | Eine leere Raute  |
| `"1..*"`                      | Ein Punkt mit `P` | Ein Punkt mit `P` |
| `"0..*"`, `"*"`, `"N"`, `"M"` | Ein Punkt         | Ein Punkt         |

### Die Notation von Barker

| Das Modell hat                         | Gezeichnet als                                             |
| -------------------------------------- | ---------------------------------------------------------- |
| Eine Entität                           | Eine Tabelle mit runden Ecken                              |
| `key` oder `partial`                   | `#` vor dem Namen                                          |
| `optional`                             | `o` vor dem Namen                                          |
| `foreign` und `alternate`              | Kein Zeichen                                               |
| `er:relates`                           | Eine durchgezogene Linie                                   |
| Ein Ende, an dem mehrere stehen können | Ein Krähenfuß ohne Strich und Ring                         |
| Ein Ende, an dem höchstens eines steht | Kein Zeichen                                               |
| `er:subtype`                           | Ein Subtyp innerhalb seines Supertyps, ohne Kategoriemenge |

Ein Supertyp mit eigenen Attributen behält seine Tabelle, die Subtyplinien und die Menge. Die übrigen Fälle nennt der Abschnitt [Barker-Subtypen, die Linien bleiben](../dsl/notations.md#barker-subtypen-die-linien-bleiben).

## Was die Importe schreiben

### Mermaid

Aus einem `erDiagram` werden Arten dieser Bibliothek:

| In Mermaid                         | Geschrieben als                                                                  |
| ---------------------------------- | -------------------------------------------------------------------------------- |
| `CUSTOMER`                         | `er:entity`                                                                      |
| `string email UK "for sign-in"`    | `er:attribute`, mit dem Typ als Klassifikator und dem Kommentar als Beschreibung |
| `PK` und `FK`                      | `key true` und `foreign true`                                                    |
| `UK`                               | `alternate "AK1"`, und `"AK2"` für das nächste in dieser Entität                 |
| `CUSTOMER \|\|--o{ ORDER : places` | Eine Linie `er:relates` mit beiden Multiplizitäten                               |
| Eine durchgezogene Linie, `--`     | `identifying true`                                                               |

### draw.io

Der draw.io-Importer liest Seiten in der Krähenfuß-Notation, nach Chen und nach EER sowie verschachtelte Subtypen nach Barker als diese Arten. Wie er jede Form liest und was der Export schreibt, sagt die Seite [ER-Diagramme und draw.io](er-drawio.md).
