# Arten im Manifest

In die DSL sind zwölf Elementarten eingebaut: `person`, `system`, `container`, `component`, `database`, `queue`, `process`, `decision`, `start`, `end`, `group` und `port`. Eine Bibliothek fügt unter `kinds` weitere hinzu, und Dokumente verwenden sie über den Alias der Bibliothek:

```
import "team-shapes@^0.1" as team

model {
  lb = team:edge "Load balancer"
  orders = team:topic "Orders"
  lb -> orders
}
```

Eine Art gibt ihren Elementen das Aussehen. Alles andere funktioniert wie bei jedem Element: Beschriftungen, Klassifikatoren, Kinder, Ports, Beziehungen und Ansichten.

Auch die Arten von UML, BPMN, ER-Diagrammen und Flussdiagrammen sind Bibliotheksarten, aus den eingebauten Bibliotheken `uml`, `bpmn`, `er` und `flowchart`.

Dazu kommt die Grundlage `note`. Kein Element ist eine `note`, aber eine Art, die als Notiz gezeichnet wird, etwa ein Kommentar, baut darauf auf.

## Die Schlüssel einer Art

Jeder Eintrag in `kinds` ist die ID der Art mit ihren Schlüsseln.

| Schlüssel                                                                                | Was sie sagen und wo sie erklärt sind                                                                                                                                                       |
| ---------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `label`, `description`, `category`, `keywords`                                           | Wie **Add shape** die Art einer eingebauten Bibliothek nennt, beschreibt, gruppiert und findet: [Arten in einem Dokument und in den Editoren](#arten-in-einem-dokument-und-in-den-editoren) |
| `kind`, `abstract`                                                                       | Die Art, auf der sie aufbaut, und ob sie nur als Grundlage dient: [Eine Art, die auf einer anderen aufbaut](#eine-art-die-auf-einer-anderen-aufbaut)                                        |
| `shape`, `base`, `fill`, `stroke`, `fontColor`, `style`, `width`, `height`, `factStyles` | Das Aussehen ihrer Elemente: [Wie eine Art gezeichnet wird](kind-looks.md)                                                                                                                  |
| `drawing`                                                                                | Eine Notation, die sich nach den Fakten des Elements aus Teilen zusammensetzt: [Eine Zeichnung aus Teilen](kind-looks.md#eine-zeichnung-aus-teilen)                                         |
| `hideName`, `kindLabel`, `stereotype`, `compartments`                                    | Der Text, den ihre Elemente zeigen: [Name, Beschriftung und Abschnitte einer Art](kind-text.md)                                                                                             |
| `canContain`, `owns`, `closed`, `on`                                                     | Was ihre Elemente enthalten und worauf sie sitzen: [Was die Elemente einer Art enthalten können](kind-contents.md)                                                                          |
| `marks`                                                                                  | Was eine Tabellenzeile für einen Fakt zeigt: [Tabellen, Zeilen, Kategoriemengen und Bögen](kind-tables.md)                                                                                  |
| `facts`                                                                                  | Was ihre Elemente über sich angeben können: [Fakten im Manifest](facts.md)                                                                                                                  |

## Die Fakten

`facts` deklariert, was ein Element der Art angeben kann, etwa `"key": { "type": "bool", "default": false }`. Ein Dokument schreibt einen Fakt als Angabe: `key true`, `alternate "AK1"` oder `trigger timer`. Siehe [Fakten im Manifest](facts.md), und für die Angaben [Fakten einer Art](../dsl/kind-facts.md).

## Eine Art, die auf einer anderen aufbaut

`kind` nennt die Art, auf der diese aufbaut: eine eingebaute Art oder eine andere Art der Bibliothek. Zwei Einträge der Bibliothek `flowchart` zeigen beides: `"merge": { "kind": "process", "base": "merge" }` und `"tape": { "kind": "data", … }`.

| Was die Art erreicht                          | Wie                                                                                        |
| --------------------------------------------- | ------------------------------------------------------------------------------------------ |
| Stilblöcke, Selektoren und `include`          | Einer, der die Grundart nennt, erreicht auch die Elemente der Art, die darauf aufbaut      |
| Die Fakten                                    | Die Art hat auch die Fakten ihrer Grundlage                                                |
| Die Form und der Umriss                       | Ohne eigenes `shape` oder `base` wird sie wie die Art gezeichnet, auf der sie aufbaut      |
| Die Farben                                    | `fill`, `stroke` und `fontColor` ihrer Grundlage, wenn sie keinen der drei Schlüssel setzt |
| Der Stereotyp                                 | Der ihrer Grundlage, wenn sie keinen hat                                                   |
| Die Abschnitte                                | Die der Bibliotheksarten, auf denen sie aufbaut, kommen vor ihren eigenen                  |
| `width` und `height`, `hideName`, `kindLabel` | Der nächstliegende Wert unter den Arten, auf denen sie aufbaut, wenn sie keinen angibt     |

`style bpmn:event { … }` erreicht also jedes BPMN-Ereignis. Die Form ist das nächstliegende `shape` unter den Arten, auf denen die Art aufbaut, und der Umriss, für Layout und Exporte, der nächstliegende Umriss.

Eine Art, die ein Dokument deklariert, übernimmt dasselbe von ihrer Grundlage: siehe [Eigene Arten](../dsl/your-own-kinds.md).

Eine Art mit `abstract` dient nur als Grundlage. Ein Element dieser Art ist ein Fehler, der die Arten aufführt, die du schreiben kannst.

## Formen, die Arten sind, und umbenannte Arten

Eine Form, deren Eintrag im Manifest `kind` hat, ist auch eine Art und wird mit dieser Form gezeichnet: `db = team:store "Orders"` ist eine Datenbank.

Eine Art in `kinds` geht einer Form mit demselben Namen vor: Hat die Bibliothek eine Art `store`, ist `team:store` diese Art, und `kind` und `facts` der Form werden nicht gelesen.

Eine Art oder Beziehungsart, die die Bibliothek unter `renamed` aufführt, ist ein Fehler, der zeigt, was jetzt zu schreiben ist: `"bpmn:user_task" was renamed: write bpmn:usertask`. [Umbenannte Arten](manifest.md#umbenannte-arten) führt drei Stellen auf, an denen eine Bibliothek, die du hinzufügst, den Fehler nicht bekommt.

## Arten in einem Dokument und in den Editoren

Im Modell behalten Arten ihren Alias (`team:topic`); ein Dokument behält sie also auch, wenn DiaDraw es neu schreibt.

| Wo                                   | Was es mit den Arten einer Bibliothek macht                                                             |
| ------------------------------------ | ------------------------------------------------------------------------------------------------------- |
| Der Language Server                  | Ergänzt nach `=` die Arten mit `alias:` und warnt bei einer Art, die die Bibliothek nicht hat           |
| `diadraw check` und `diadraw render` | Warnen ebenso                                                                                           |
| **Add shape** in der Web-App         | Führt die Arten der eingebauten Bibliotheken auf, unter **Kinds**, wenn eine Art keine `category` nennt |

**Add shape** zeigt `label` und `description` einer Art, gruppiert Arten nach `category` und findet eine Art auch über ihre `keywords`. Eine Art von dort hinzuzufügen, deklariert ein Element dieser Art. Aufgeführt sind nur die mit DiaDraw gelieferten Bibliotheken; eine eigene Bibliothek steht also nicht dort.
