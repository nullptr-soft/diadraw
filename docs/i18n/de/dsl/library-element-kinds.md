# Elementarten aus Bibliotheken

Eine Bibliothek kann Elementarten hinzufügen (die `kinds` ihres Manifests, siehe [Arten im Manifest](../libraries/kinds.md)). Ein Dokument nennt sie über den Alias der Bibliothek, wie deren Formen:

```
import "acme-platform@^1" as acme

model {
  orders = acme:service "Orders" classifier "Go"
  events = acme:topic "Order events"
  jobs = acme:queue "Jobs" {
    worker = component "Worker"
  }
  orders -> events "publishes"
}
```

Die Art wird gespeichert, wie sie geschrieben ist, `acme:topic`; Modell und geschriebener Text behalten sie also. Bibliotheksarten haben immer einen Alias und kollidieren daher weder mit eingebauten Arten noch miteinander.

## Wie ein Element einer Bibliotheksart gezeichnet wird

Ein Element einer Bibliotheksart wird in der Form der Art (einer Zeichnung der Bibliothek oder einer Grundform) und in ihren Farben gezeichnet, außer wenn es ein eigenes `shape` oder `style` setzt.

Mit Kindern wird es als Grenze gezeichnet, mit der Zeichnung der Art in der Ecke, wenn sie eine hat. Die Grenze trägt die Klassifikatoren des Elements oder, wenn es keine hat, den Stereotyp der Art (`Jobs [queue]`), wie bei den C4-Arten.

Einige Arten behandeln ihre Kinder anders:

| Die Art                    | Ihre Kinder                                                                                  |
| -------------------------- | -------------------------------------------------------------------------------------------- |
| Gezeichnet als `looplimit` | Das Element wird als Schleife um sie herum gezeichnet                                        |
| Geschlossen                | Sie sind die Definition des Elements und werden nur in einer Ansicht des Elements gezeichnet |

Zu einer geschlossenen Art siehe `*` unter [Ansichten und Selektoren](views-and-scenarios.md#ansichten-und-selektoren).

Eine Ansicht kann die Arten einer Bibliothek mit `notation` anders zeichnen, wenn die Bibliothek das anbietet (siehe [Notationen](notations.md)).

## Eine Form, die auch eine Art ist

Eine Form einer Bibliothek, die sagt, welche Elementart sie zeichnet (ihr `kind` im Manifest), ist auch eine Art. `db = team:store "Orders"` zeichnet also diese Form, wie `db = database "Orders"` mit `style db { shape team:store }`.

Eine Art der Bibliothek geht einer Form desselben Namens vor: Hat die Bibliothek auch eine Art `store`, ist `team:store` diese Art.

Die Formen der Bibliothek c4 geben keine an: Sie sind Aussehen (`style db { shape c4:database }`), und die Elemente von C4 sind die eingebauten Arten und die eigenen der Bibliothek.

## Was gemeldet wird

| Geschrieben                                              | Was gemeldet wird                                                             |
| -------------------------------------------------------- | ----------------------------------------------------------------------------- |
| Eine Art, deren Alias kein `import` deklariert           | Eine Warnung des Parsers                                                      |
| Eine Art, die die Bibliothek nicht hat                   | Eine Warnung an der geschriebenen Art, mit der ähnlichsten Art der Bibliothek |
| Die Beziehungsart der Bibliothek an einem Element        | Eine Warnung, die sagt, dass sie in einen Pfeil gehört                        |
| Eine Form der Bibliothek, die keine Art ist              | Eine Warnung, die zeigt, wie du sie als Form zeichnest                        |
| Eine Art, die die Bibliothek umbenannt hat               | Ein Fehler, der die neue Schreibweise zeigt                                   |
| Eine Art, auf der andere nur aufbauen, etwa `bpmn:event` | Ein Fehler, der die darauf aufbauenden Arten aufführt                         |

Bei `er:attribute2` fragt die Warnung: did you mean `er:attribute`? Ein Element einer Art, die die Bibliothek nicht hat, wird als Kasten in den Standardfarben gezeichnet.

Die Arten der eingebauten Bibliotheken werden beim Lesen des Textes geprüft, in jedem Editor. Eine Bibliothek auf der Festplatte wird dort geprüft, wo Bibliotheken aufgelöst werden: von `diadraw check`, `diadraw render` und dem Language Server. In beiden Fällen ergibt ein Dokument mit diesen Warnungen trotzdem ein Modell.
