# Die Bibliothek dmn

`import "dmn"` gibt dir die Arten für die Entscheidungsanforderungsdiagramme von DMN: Entscheidungen, was sie brauchen und die Anforderungen dazwischen. Version 1.0.0 hat 7 Arten, 4 Beziehungsarten und ein Fragment. Die Logik einer Entscheidung, zum Beispiel eine Entscheidungstabelle, wird nicht gezeichnet.

```diadraw example
import "dmn"

model {
  quote = dmn:decisionservice "Quote"
  price = dmn:decision "Price" question "What does it cost?" in quote
  discount = dmn:decision "Discount" encapsulated true in quote
  customer = dmn:inputdata "Customer"
  rules = dmn:businessknowledgemodel "Discount rules"
  policy = dmn:knowledgesource "Pricing policy"
  remark = dmn:annotation "Reviewed each year"
  discount -[dmn:information]-> price
  customer -[dmn:information]-> discount
  rules -[dmn:knowledge]-> discount
  policy -[dmn:authority]-> discount
  remark -[dmn:association]-> policy
}

view requirements {
  include *
  layout direction up
}
```

## Alle Arten

[Alle Arten der Bibliothek dmn](../../assets/builtin/dmn/diadraw-library.json)

### Alle Arten von Linien

[Alle Arten von Linien der Bibliothek dmn](../../assets/builtin/dmn/diadraw-library.json#relationships)

## Arten

| Art                      | Was es ist und wie es gezeichnet wird                                                                   |
| ------------------------ | ------------------------------------------------------------------------------------------------------- |
| `decision`               | Ein Ergebnis, das aus Eingaben ermittelt wird: ein Kasten                                               |
| `businessknowledgemodel` | Logik, die Entscheidungen aufrufen: ein Kasten mit zwei abgeschnittenen Ecken                           |
| `decisionservice`        | Entscheidungen, die als eine aufgerufen werden: ein abgerundeter Kasten um alle, die ihn in `in` nennen |
| `inputdata`              | Informationen von außen: ein Kasten mit runden Enden                                                    |
| `knowledgesource`        | Eine Richtlinie oder ein Experte: ein Blatt mit welliger Unterkante                                     |
| `annotation`             | Ein Kommentar: sein Text neben einer offenen Klammer                                                    |
| `group`                  | Ein gestrichelter Kasten um die Elemente, die ihn in `in` nennen                                        |

Eine Entscheidung nennt ihren Service in `in` und bleibt im Modell, daher kann sie zu mehreren Services gehören ([Zugehörigkeit zu Gruppen](../dsl/belonging-to-groups.md)).

## Die Fakten einer Entscheidung

| Fakt                | Was er sagt                                                                                      |
| ------------------- | ------------------------------------------------------------------------------------------------ |
| `question "…"`      | Die Frage, die die Entscheidung beantwortet                                                      |
| `answers "…"`       | Die zulässigen Antworten, geschrieben wie in DMN                                                 |
| `encapsulated true` | Ihr Service nutzt sie nur intern. Ohne diesen Fakt ist die Entscheidung ein Ergebnis des Service |

Ein Fakt wird vor `in` geschrieben.

## Anforderungen

| Art           | Gezeichnet als                                 | Von wo nach wo                                                 |
| ------------- | ---------------------------------------------- | -------------------------------------------------------------- |
| `information` | Durchgezogen, mit gefüllter Pfeilspitze        | Von Eingabedaten oder einer Entscheidung zu einer Entscheidung |
| `knowledge`   | Gestrichelt, mit offener Pfeilspitze           | Von einem Geschäftswissensmodell zu dem, was es aufruft        |
| `authority`   | Gestrichelt, mit einem gefüllten Punkt am Ende | Von einer Wissensquelle zu dem, wofür sie maßgeblich ist       |
| `association` | Gepunktet, ohne Pfeilspitzen                   | Von einer Anmerkung zu dem, worum es darin geht                |

## Das Fragment

„Decision and its requirements“ fügt eine Entscheidung mit den Eingabedaten, dem Geschäftswissensmodell und der Wissensquelle hinzu, die sie braucht, und die drei Linien zu ihr.

## Import

Der DMN-Import schreibt diese Arten, mit der ID jedes Elements als `prop "dmn.id"`:

- Die Entscheidungen eines Entscheidungsservice werden mit diesem Service in `in` geschrieben, und jede, die nicht zu seinen Ergebnissen gehört, bekommt `encapsulated true`.
- Die Logik einer Entscheidung wird weggelassen, und der Import weist mit einer Zeile darauf hin.

DiaDraw hat keinen DMN-Export.

[Der Code von DiaDraw](../guide/code.md#bibliotheken-die-ein-skript-schreibt) sagt, welches Skript die Bibliothek schreibt.
