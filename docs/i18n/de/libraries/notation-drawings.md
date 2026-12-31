# Was nur eine Notation zeichnet

Die meisten Schlüssel einer [Notation](notations.md) ändern, wie eine Art aussieht. Sieben gehören nur zu einer Notation. Sechs davon ändern, welche Kästen und Linien eine Ansicht zeichnet oder wo, und `participation` ändert, was ein Ende einer Linie zeigt:

| Schlüssel             | Die Ansicht zeichnet                                                            |
| --------------------- | ------------------------------------------------------------------------------- |
| `attached: true`      | Ein Element außerhalb seines Elternelements, mit ihm durch eine Linie verbunden |
| `node`                | Eine Linie als Kasten zwischen ihren Enden                                      |
| `participation: true` | Eine doppelte Linie oder ein Paar `(min,max)` an einem Ende einer Linie         |
| `nest: true`          | Die Quelle einer Linie in ihrem Ziel, ohne die Linie                            |
| `hidden: true`        | Nichts für ein Element, aber seine Kinder in seinem Elternelement               |
| `keyArea`             | Die Zeilen einer Tabelle, die einen Fakt angeben, zuerst, über einem Strich     |
| `listed: true`        | Ein Element als Zeilen in den Elementen, von denen Linien zu ihm führen         |

Drei stehen im Eintrag einer Notation für eine Beziehungsart: `node`, `nest` und `participation`. Die anderen vier stehen in ihrem Eintrag für eine Elementart.

Die eigene Zeichnung der Bibliothek zeigt das Modell, wie es geschrieben ist. `lib build` meldet einen solchen Schlüssel deshalb als Fehler, wenn er an der Art oder Beziehungsart selbst steht:

```text
team-model: error: kinds.attribute.attached: `attached` is a notation's drawing: set it under notations.<name>.kinds.attribute
```

## Chens Ovale und Rauten

Ein Teil von `chen` aus der Bibliothek `er`:

```json
"chen": {
  "kinds": {
    "attribute": { "base": "ellipse", "attached": true },
    "relationship": { "base": "rhombus" }
  },
  "relationships": {
    "relates": { "node": "relationship" },
    "participates": { "participation": true }
  }
}
```

```diadraw example
import "er"

model {
  student = er:entity "Student" {
    id = er:attribute "id" key true
  }
  course = er:entity "Course"
  enrolment = er:relationship "enrols"
  student -[er:participates]-> enrolment
    target multiplicity "1..*"
  course -[er:participates]-> enrolment
    target multiplicity "0..*"
  student -[er:relates]-> course "tutors"
    source multiplicity "1"
    target multiplicity "0..*"
}

view chen {
  include *
  notation er:chen
}
```

### Ein Element, das mit seinem Elternelement verbunden ist

Mit `attached` wird ein Element der Art außerhalb seines Elternelements gezeichnet und mit ihm durch eine einfache Linie verbunden. Ein Kind dieses Elements, dessen Art ebenso angehängt wird, steht neben ihm und ist mit ihm verbunden. Ein Element ohne Elternelement wird wie üblich gezeichnet.

### Eine Linie, die als Knoten gezeichnet wird

`node` nennt eine Art der Bibliothek. Die Linie wird als Element dieser Art zwischen ihren Enden gezeichnet, so wie die Notation die Art zeichnet, mit einer Linie von ihm zu jedem Ende:

| Was die Linie hat                                 | Wo die Ansicht es zeichnet                                                 |
| ------------------------------------------------- | -------------------------------------------------------------------------- |
| Ihre Beschriftung und ihre Klassifikatoren        | Am Knoten: Die Beschriftung ist sein Name, in der Schrift der Beschriftung |
| Ihre Fakten                                       | Am Knoten und an beiden Linien                                             |
| Multiplizität und Rolle eines Endes               | An der Linie zu diesem Ende                                                |
| Eine Linie, die an ihr beginnt oder auf ihr endet | Am Knoten                                                                  |
| Ein Element `on` ihr                              | An der Linie zu ihrer Quelle                                               |
| Ein Stilblock, der sie nennt                      | An beiden Linien                                                           |

Die Raute einer identifizierenden Linie ist also doppelt, denn so zeichnet Chens `relationship` den Fakt `identifying`. Der Knoten kommt in das Elternelement, das ihre Enden gemeinsam haben, falls es eines gibt. Eine Linie, die an einem Ende eine andere Linie hat, bleibt eine Linie.

Ein `node`, das keine Art der Bibliothek nennt, meldet `lib build` als Fehler, der die Arten aufführt. Das Aussehen des Knotens gehört in den Eintrag der Notation für diese Art.

### Teilnahme

Mit `participation` zeigt eine Linie, wie oft ihr Element teilnimmt, an dem Ende, das [`participationEnd`](relationships.md#was-eine-notation-liest) der Beziehungsart nennt:

| Die Multiplizität an diesem Ende | Wird gezeichnet als                |
| -------------------------------- | ---------------------------------- |
| `1..*`                           | Eine doppelte Linie                |
| `0..*`, `*` oder keine           | Eine einfache Linie                |
| Jede andere, etwa `0..1`         | Ein Paar `(min,max)`, etwa `(0,1)` |

## Barkers Subtypen

```json
"barker": {
  "kinds": { "category": { "hidden": true } },
  "relationships": { "subtype": { "nest": true } }
}
```

```diadraw example
import "er"

model {
  vehicle = er:entity "Vehicle"
  car = er:entity "Car"
  truck = er:entity "Truck"
  byType = er:category "type"
  car -[er:subtype]-> vehicle in byType
  truck -[er:subtype]-> vehicle in byType
}

view barker {
  include *
  notation er:barker
}
```

### Eine Quelle, die in ihrem Ziel gezeichnet wird

Mit `nest` wird die Quelle einer Linie in ihrem Ziel gezeichnet und die Linie selbst nicht. In diesen Fällen bleibt die Linie eine Linie:

| Die Linie                                                               | Das heißt                                                                                                                                                           |
| ----------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Zeigt etwas Eigenes                                                     | Eine Beschriftung, einen Klassifikator, einen Tag, einen Stil, eine Endangabe, einen Stilblock, der sie nennt, ein Element `on` ihr oder eine Linie zu oder von ihr |
| Hat nicht genau einen Kasten, in den sie kommen kann                    | Ihre Enden haben verschiedene Elternelemente, ihr Ziel hat Kinder oder liegt in ihrer Quelle, oder ihre Quelle hat zwei solche Linien                               |
| Liegt in einem Zyklus                                                   | Solche Linien führen von ihrer Quelle zu dieser zurück                                                                                                              |
| Hat an einem Ende eine Linie                                            | Sie beginnt an einer Linie oder endet auf einer                                                                                                                     |
| Gehört zu einer verborgenen Menge, die von etwas anderem gebraucht wird | Die Menge hat ein Element `on` ihr oder in ihr, eine Linie zu oder von ihr, oder eine andere ihrer Linien bleibt gezeichnet                                         |

In `er:barker` hat ein Supertyp mit Attributen Kinder: Er behält seine Tabelle, und seine Subtypen behalten ihre Linien.

Eine Menge ist ein Element, das Linien mit `in` nennen, etwa eine Kategoriemenge ([Kategoriemengen und exklusive Bögen](../dsl/category-sets-and-exclusive-arcs.md)). Eine verborgene Menge, von der eine Linie gezeichnet bleibt, wird mit allen ihren Linien gezeichnet; keiner ihrer Subtypen steht also außerhalb von ihr.

Eine Menge, die die Notation nicht verbirgt, bleibt gezeichnet, und ihre Linien werden einzeln verschachtelt.

### Eine Art, die nicht gezeichnet wird

Mit `hidden` wird ein Element der Art nicht gezeichnet, und seine Kinder kommen in sein Elternelement.

Es wird wie üblich gezeichnet, wenn etwas, das die Ansicht zeichnet, es braucht: eine Linie oder ein Konnektor, die dort enden oder dazugehören, oder ein Element, das darin oder `on` ihm ist. Nichts, was die Ansicht zeigt, geht also verloren.

## Der Schlüsselbereich von IDEF1X

```json
"idef1x": {
  "kinds": { "entity": { "keyArea": "key" } }
}
```

```diadraw example
import "er"

model {
  purchase = er:entity "Order" {
    placed = er:attribute "placed"
    number = er:attribute "number" key true
    total = er:attribute "total"
  }
}

view idef1x {
  include *
  notation er:idef1x
}
```

`keyArea` nennt einen Fakt. In einer Tabelle der Art kommen die Zeilen, die diesen Fakt angeben, zuerst, in ihrer Reihenfolge, über einem Strich quer durch die Tabelle. `lib build` warnt in zwei Fällen:

| Der Eintrag                                                  | Die Warnung                                            |
| ------------------------------------------------------------ | ------------------------------------------------------ |
| Ist für eine Art, die nicht auf der Grundform `table` beruht | `Only a kind on the base shape table draws a key area` |
| Nennt einen Fakt, den keine Art der Bibliothek deklariert    | `No kind of this library declares the fact "primary"`  |

## Schnittstellen als Listen

Ein Teil des Manifests der Bibliothek `uml`:

```json
"relationships": {
  "provides": { "row": "provided" },
  "requires": { "row": "required" }
},
"notations": {
  "interfacelists": { "kinds": { "interface": { "listed": true } } }
}
```

```diadraw example
import "uml"

model {
  shop = uml:component "Shop"
  billing = uml:component "Billing"
  ipayment = uml:interface "IPayment"
  billing -[uml:provides]-> ipayment
  shop -[uml:requires]-> ipayment
}

view lists {
  include *
  notation uml:interfacelists
}
```

Mit `listed` wird ein Element der Art als Zeile mit seinem Namen gezeichnet, in jedem Element, von dem eine Linie zu ihm führt. Das Element und diese Linien werden nicht gezeichnet.

Die Art jeder Linie nennt den Abschnitt mit [`row`](relationships.md#eine-linie-die-auch-eine-zeile-ist). Die im Text geschriebenen Zeilen kommen zuerst, dann die Zeilen der Linien in der Reihenfolge der Linien, und jeder Name steht nur einmal da.

### Ein aufgeführtes Element, das gezeichnet bleibt

Das Element bleibt mit allen seinen Linien gezeichnet, wenn eine Zeile nicht alles über es sagen würde:

| Was               | Warum das Element gezeichnet bleibt                                                                                                                                                                                                               |
| ----------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Das Element       | Es hat keinen Namen, oder es hat einen Abschnitt, einen Klassifikator, einen Tag, einen eigenen Stil oder eine eigene Form, oder es ist `on` etwas                                                                                                |
| Was es nennt      | Ein Stilblock, eine Notiz, ein Rahmen oder ein Pfeil der Ansicht nennt es, oder etwas ist darin oder `on` ihm                                                                                                                                     |
| Wo es liegt       | Sein Elternelement, ein Element, das es mit `in` nennt, oder sein `group`-Block würde keine seiner Zeilen enthalten                                                                                                                               |
| Seine Linien      | Keine Linie endet an ihm, eine Linie beginnt an ihm, oder ein Konnektor berührt es                                                                                                                                                                |
| Eine Linie zu ihm | Ihre Art hat kein `row`, oder sie beginnt an einer Linie, geht in beide Richtungen, gehört zu einer Menge, steht für Linien, die die Ansicht weglässt, oder zeigt etwas Eigenes, [wie bei `nest`](#eine-quelle-die-in-ihrem-ziel-gezeichnet-wird) |
| Eine Quelle       | Ihre Art hat keinen solchen Abschnitt oder ist `hidden`, oder sie hat keinen Platz für Zeilen, so wie eine Tabellenzeile keinen hat                                                                                                               |

Eine Beschreibung, Fakten und Eigenschaften sorgen nicht dafür, dass es gezeichnet bleibt, ebenso wenig ein Stilblock für seine Art, dessen Aussehen dann nicht zu sehen ist. Eine Ansicht eines Szenarios macht nichts zu Zeilen: Ihre Lebenslinien werden wie üblich gezeichnet.

Ein Layout-Hinweis, der ein aufgeführtes Element nennt, hat nichts zu platzieren und bleibt im Text. `diadraw render` warnt, dass das Layout ihn nicht befolgen konnte.

`lib build` warnt in zwei Fällen:

| In einer Notation, die eine Art als Zeilen aufführt           | Die Warnung                                                          |
| ------------------------------------------------------------- | -------------------------------------------------------------------- |
| Keine Beziehungsart der Bibliothek hat `row`                  | `A kind is listed, but no relationship kind has a row to list it in` |
| Eine Beziehungsart mit `row` nimmt auch `node` oder `nest` an | `A line is drawn one way: as a row, or by node` oder `by nest`       |

## Ein Fakt, den eine Linie ihrem Ziel gibt

[`targetFacts`](relationships.md#was-eine-notation-liest) einer Beziehungsart gibt dem Ziel einer Linie einen Fakt. In der Bibliothek `er` ist das Ziel einer identifizierenden Linie `weak`. Eine Notation zeichnet den Fakt, wenn sie in `factStyles` einer Art ein Aussehen für ihn hat, so wie `er:chen` den Kasten einer schwachen Entität doppelt zeichnet:

```json
"entity": { "base": "rect", "factStyles": { "weak": { "double": "1" } } }
```

Eine Linie gibt den Fakt in einer Notation, die ein solches Aussehen hat, und in einer, die `attached`, `hidden`, `listed`, `keyArea`, `node` oder `nest` setzt. Die eigene Zeichnung der Bibliothek gibt ihn nie, und eine Notation, die nur `participation` setzt, auch nicht.

## Der draw.io-Export

Die Zellen von draw.io sind die Elemente und Linien des Modells mit ihren Fakten. In zwei Fällen schreibt der Export eine Ansicht deshalb in der eigenen Zeichnung der Bibliothek, als hätte sie kein `notation`:

- Die Notation setzt `attached`, `hidden`, `listed`, `keyArea`, `node` oder `nest`.
- Die Notation hat ein Aussehen für einen Fakt, den eine Linie ihrem Ziel gibt.

Der Export weist in einer Meldung darauf hin:

```text
chen.draw: note: view "chen" is exported as its library draws it without `notation er:chen`: the file's shapes are the model's elements, lines and facts, which that notation draws otherwise
```

Der BPMN-Export macht es ebenso, mit derselben Meldung. Eine Ansicht, deren Notation nur das Aussehen ändert oder `participation` setzt, wird in dieser Notation exportiert.
