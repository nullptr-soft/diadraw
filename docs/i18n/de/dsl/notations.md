# Notationen

Manche Diagramme lassen sich auf mehr als eine Weise zeichnen: ein ER-Modell mit Krähenfüßen, nach Chen oder in IDEF1X. Eine Bibliothek, die mehrere anbietet, deklariert sie (unter `notations` in ihrem Manifest, siehe [Notationen im Manifest](../libraries/notations.md)) und zeichnet ihre Arten standardmäßig auf ihre eigene Weise. Eine Ansicht wählt mit `notation alias:name` eine andere:

```
import "er"

view lecture {
  include *
  notation er:chen
}
```

## Was eine Notation ändert

Die Notation ändert, wie die Element- und Beziehungsarten der Bibliothek in dieser Ansicht gezeichnet werden: Form, Größe, Stilschlüssel und ob die Multiplizitäten einer Linie als Krähenfüße oder als Text erscheinen. Sie ändert nie, was das Modell sagt, also können zwei Ansichten eines Modells zwei Notationen verwenden.

Arten anderer Bibliotheken und eingebaute Arten werden wie gewohnt gezeichnet. Ohne `notation` zeichnet eine Ansicht auf die eigene Weise der Bibliothek. Die Editoren bieten die Notationen der Bibliotheken des Dokuments in einer Auswahl für die aktuelle Ansicht an.

## Elemente, die an anderer Stelle gezeichnet werden

Manche Notationen zeichnen die Elemente des Modells auch an anderer Stelle:

| Notation             | Was sie an anderer Stelle zeichnet                                                                                                                                                                      |
| -------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `er:chen`            | Attribute als Ovale um ihre Entität, mit ihr verbunden, und eine Linie zwischen zwei Entitäten als Raute dazwischen                                                                                     |
| `er:idef1x`          | Die Schlüsselattribute einer Entität zuerst, über einer Linie                                                                                                                                           |
| `er:barker`          | Ein Subtyp in einem Supertyp ohne Attribute, ohne Kategoriemenge                                                                                                                                        |
| `uml:interfacelists` | Die Schnittstellen, die eine Komponente bereitstellt und benötigt, als [zwei Namenslisten in ihrem Kasten](provided-and-required-interfaces.md#schnittstellen-als-listen), statt als Kugeln und Buchsen |

Das Dokument, die Gliederung und der Bereich Properties behalten das Modell, wie es geschrieben ist. Einen Kasten, den nur die Notation zeichnet, etwa eine Chen-Raute, verschiebt die Zeichenfläche nicht.

Der draw.io-Export schreibt diese Ansichten in der eigenen Zeichnung der Bibliothek, denn seine Zellen sind die Elemente und Linien des Modells. Er weist in einer Meldung darauf hin ([Was nur eine Notation zeichnet](../libraries/notation-drawings.md#der-drawio-export)).

### Barker-Subtypen, die Linien bleiben

In `er:barker` behält ein Supertyp mit Attributen seine Tabelle. In diesen Fällen bleibt eine Subtyplinie eine Linie, und ihre Menge wird dann mit allen ihren Linien gezeichnet:

| Die Subtyplinie                                             | Das heißt                                                                                                                                                                             |
| ----------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Zeigt etwas Eigenes                                         | Eine Beschriftung, einen Klassifikator, einen Tag, einen eigenen Stil, eine Endangabe, einen Stilblock, der sie nennt, ein Element `on` ihr oder eine Linie von oder zu ihr           |
| Kann nicht in ihren Supertyp                                | Ihr Subtyp liegt in einem Container, in dem der Supertyp nicht ist, enthält den Supertyp schon, hat mehr als eine Linie zu einem Supertyp oder liegt in einem Zyklus von Subtyplinien |
| Hat an einem Ende eine Linie                                | Sie beginnt an einer Linie oder endet auf einer                                                                                                                                       |
| Gehört zu einer Menge, die von etwas anderem gebraucht wird | Die Menge hat ein Element `on` ihr oder in ihr, eine Linie von oder zu ihr oder eine andere Linie, die gezeichnet bleiben muss                                                        |

## Was gemeldet wird

Vor einer Notation steht immer der Alias der Bibliothek, wie vor ihren Arten und Designs. In einer Ansicht steht ein `notation`.

| Geschrieben                                 | Was gemeldet wird                                                                      |
| ------------------------------------------- | -------------------------------------------------------------------------------------- |
| Ein bloßer Name wie in `notation chen`      | Ein Fehler, der die richtige Schreibweise zeigt                                        |
| Ein Alias, den kein `import` deklariert     | Eine Warnung                                                                           |
| Eine Notation, die die Bibliothek nicht hat | Eine Warnung von `diadraw check`, `diadraw render`, dem Language Server und dem Editor |
| Ein zweites `notation` in einer Ansicht     | Eine Warnung, und das letzte gewinnt                                                   |

Eine Ansicht, deren Alias oder Notation unbekannt ist, zeichnet auf die eigene Weise der Bibliothek. Bei einem zweiten `notation` zählt eines, das die Bibliothek nicht hat, nicht als das letzte: Nach `notation er:chen` lässt ein `notation er:chan` die Ansicht nach Chen gezeichnet.

## Die Notationsprüfung

Die [Notationsprüfung](../guide/notation-check.md) liest das `notation` einer Ansicht nur, um bei Gleichstand zwischen den Bibliotheken zu entscheiden, von denen die Ansicht die meisten Kästen zeichnet.

## Was der draw.io-Import schreibt

| Eine Seite, gezeichnet mit                                       | Bekommt              |
| ---------------------------------------------------------------- | -------------------- |
| Chens Rauten und Ovalen oder den Spezialisierungskreisen von EER | `notation er:chen`   |
| Barkers verschachtelten Subtypen                                 | `notation er:barker` |

Der Import schreibt diese Zeile, wenn nichts auf der Seite zu einer anderen Notation gehört (siehe [ER-Diagramme und draw.io](../libraries/er-drawio.md)). Ein Chen-Oval behält seinen Platz aus draw.io als `pin`, und ein EER-Kreis ist eine Kategoriemenge (siehe [Kategoriemengen und exklusive Bögen](category-sets-and-exclusive-arcs.md)).
