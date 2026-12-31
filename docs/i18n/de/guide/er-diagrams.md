# ER-Diagramme auf der Zeichenfläche zeichnen

Die Bibliothek er gibt einem Entity-Relationship-Diagramm seine Arten: Entitäten mit ihren Attributen, Beziehungen, assoziative Entitäten, Kategoriemengen und exklusive Bögen. In der Web-App und in der Desktop-App fügst du sie hinzu, setzt Attribute in eine Entität, ziehst zwischen zweien die richtige Linie und wählst die Kardinalität jedes Endes, alles ohne zu tippen.

```diadraw example
import "er"

model {
  customer = er:entity "Customer" {
    id = er:attribute "id" key true
    name = er:attribute "name"
  }
  purchase = er:entity "Order" {
    number = er:attribute "number" key true
    customer_id = er:attribute "customer_id" foreign true
  }
  product = er:entity "Product"
  item = er:associative "Order line" {
    quantity = er:attribute "quantity"
  }
  customer -[er:relates]-> purchase "places"
    source multiplicity "1"
    target multiplicity "0..*"
  purchase -[er:participates]-> item
    source multiplicity "1"
    target multiplicity "1..*"
  product -[er:participates]-> item
}

view main {
  include *
}
```

| Ziel                                | So geht es                                               | Was geschrieben wird                        |
| ----------------------------------- | -------------------------------------------------------- | ------------------------------------------- |
| Eine Entität hinzufügen             | Wähle **Entity** in **Add shape** unter **ER**           | `entity1 = er:entity "New entity"`          |
| Ein Attribut hinzufügen             | Wähle die Entität aus und dann dort **Attribute**        | `attribute1 = er:attribute "New attribute"` |
| Zwei Entitäten verbinden            | Zieh eine Linie zwischen ihnen                           | `customer -[er:relates]-> purchase`         |
| Die Kardinalität eines Endes setzen | Wähle sie unter **Ends** im Bereich Properties der Linie | `target multiplicity "0..*"`                |
| Einen Schlüssel kennzeichnen        | Schreibe `key true` in das Feld **Facts** des Attributs  | `id = er:attribute "id" key true`           |

[Die Bibliothek er](../libraries/er.md) sagt, was jede Art bedeutet und zeichnet.

## Entitäten und Attribute hinzufügen

**Add shape** führt die Bibliothek unter **ER** in drei Gruppen auf. [Ein Symbol hinzufügen](flowcharts.md#ein-symbol-hinzufügen) beschreibt die Liste selbst.

| Gruppe                     | Ihre Arten                               |
| -------------------------- | ---------------------------------------- |
| Entities and relationships | Entity, Relationship, Associative entity |
| Attributes                 | Attribute                                |
| Subtypes                   | Category set, Exclusive arc              |

Klicke auf eine Art, um sie hinzuzufügen. Die erste bringt `import "er"` mit, und Undo nimmt beides in zwei Schritten zurück.

### Wohin ein Attribut kommt

Ein Attribut ist eine Zeile seiner Entität, deshalb fügt **Attribute** es dort hinzu, wo es hingehört:

| Was ausgewählt ist                                         | Wohin das neue Attribut kommt   |
| ---------------------------------------------------------- | ------------------------------- |
| Eine Entität, eine Beziehung oder eine assoziative Entität | Hinein                          |
| Ein Attribut                                               | Daneben, in dieselbe Entität    |
| Nichts oder etwas anderes                                  | Ins Modell, wie jede andere Art |

Das neue Attribut ist ausgewählt. Wenn du Attribute immer wieder wählst, füllst du also eine Zeile der Entität nach der anderen:

```
customer = er:entity "Customer" {
  attribute1 = er:attribute "New attribute"
  attribute2 = er:attribute "New attribute"
}
```

Um die Reihenfolge der Zeilen zu ändern, wähle eine aus und drücke Alt+↑ oder Alt+↓ (⌥↑ und ⌥↓ auf dem Mac), oder wähle **Move up** oder **Move down** unter **Edit › Order**.

### Zusammengesetzte Attribute

Ein zusammengesetztes Attribut hat eigene Attribute, die darunter eingerückt sind:

```
customer = er:entity "Customer" {
  id = er:attribute "id" key true
  address = er:attribute "address" {
    street = er:attribute "street"
    city = er:attribute "city"
  }
}
```

Setze die Attribute in Zeilen darunter, wähle das erste aus und dann **Edit › Order › Move into the row above**, danach das nächste. **Move out of its row** setzt ein Attribut zurück in die Tabelle, hinter die Zeile, in der es war. Beide Befehle stehen auch im Menü der Zeichenfläche.

Die ID eines verschobenen Attributs zieht mit, `customer.street` wird zu `customer.address.street`, und mit ihr alles im Dokument, was es nennt.

### Schlüssel und andere Fakten

Ob ein Attribut ein Schlüssel oder Fremdschlüssel ist, ist ein Fakt des Attributs. Wähle das Attribut aus und schreibe den Fakt in **Facts**, unter **Advanced** im Bereich [Properties](panels.md#der-bereich-properties), einen pro Zeile:

| In Facts          | Was geschrieben wird                                    | Wie die Zeile gezeichnet wird |
| ----------------- | ------------------------------------------------------- | ----------------------------- |
| `key true`        | `id = er:attribute "id" key true`                       | Unterstrichen, nach **PK**    |
| `foreign true`    | `customer_id = er:attribute "customer_id" foreign true` | Nach **FK**                   |
| `alternate "AK1"` | `email = er:attribute "email" alternate "AK1"`          | Nach **AK1**                  |

Das Feld nennt die Fakten, die die Art hat. Bei einem Attribut sind es `key`, `partial`, `alternate`, `foreign`, `multivalued`, `derived` und `optional`.

## Linien zwischen Entitäten

Zieh eine Linie zwischen zwei Elementen, und sie bekommt die Linienart, die die Bibliothek zwischen ihren Arten zeichnet:

| Zwischen                                                 | Die Linie wird                                                |
| -------------------------------------------------------- | ------------------------------------------------------------- |
| Zwei Entitäten oder zwei assoziative Entitäten           | `er:relates`, eine binäre Beziehung                           |
| Zwei Attribute                                           | Ebenfalls `er:relates`, ein Fremdschlüssel von Zeile zu Zeile |
| Eine Entität und eine Beziehung oder assoziative Entität | `er:participates`                                             |
| Alles andere                                             | Eine einfache Linie (`->`)                                    |

```
customer -[er:relates]-> purchase
purchase.customer_id -[er:relates]-> customer.id
student -[er:participates]-> enrolment
```

Eine `er:participates`-Linie wird von der Entität aus geschrieben, egal in welche Richtung du sie gezogen hast.

Für einen Subtyp wählst du die Linie aus und tippst oder wählst `er:subtype` in **Kind**, unter **Advanced** in ihrem Bereich Properties.

Eine Bibliothek sagt in `connects` ihres Manifests, welche Arten jede ihrer Linienarten verbindet. Eine eigene Bibliothek kann das also auch ([Beziehungsarten im Manifest](../libraries/relationships.md#auf-der-zeichenfläche-gezogene-linien)).

## Kardinalität an jedem Ende

Wähle eine Linie aus und öffne **Ends** im Bereich Properties. **Source multiplicity** und **Target multiplicity** bieten an, was die Art der Linie zeichnet. Bei `er:relates` und `er:participates` ist das:

| Multiplizität | Bedeutet       |
| ------------- | -------------- |
| `1`           | Genau eins     |
| `0..1`        | Null oder eins |
| `1..*`        | Eins oder mehr |
| `0..*`        | Null oder mehr |
| `*`, `N`, `M` | Viele          |

Jede wird als ihr Krähenfuß gezeichnet:

```
customer -[er:relates]-> purchase
  source multiplicity "1"
  target multiplicity "0..*"
```

Du kannst jede andere Multiplizität eintippen, etwa `2..5`. Sie steht dann als Text am Ende. Eine Linie einer anderen Art bietet keine Liste an, ihre Multiplizitäten tippst du ein.

## Kategoriemengen und exklusive Bögen

**Category set** und **Exclusive arc** in Add shape fügen eine Menge oder einen Bogen hinzu. Was gezeichnet wird, ergibt sich aus den zugehörigen Linien: Subtyplinien bei einer Menge, Beziehungslinien bei einem Bogen.

Um eine Linie zum Mitglied zu machen, wähle sie aus und schreibe den Namen der Menge oder des Bogens in **In groups**, unter **Advanced** in ihrem Bereich Properties:

```
byKind = er:category "kind"
individual -[er:subtype]-> customer in byKind
company -[er:subtype]-> customer in byKind
```

[Kategoriemengen und exklusive Bögen](../dsl/category-sets-and-exclusive-arcs.md) sagt, wie beides gezeichnet wird.
