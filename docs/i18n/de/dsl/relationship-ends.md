# Die Enden einer Beziehung

`source` und `target` sagen, was eine Linie über jedes ihrer Enden aussagt, so wie UML es über die Enden einer Assoziation sagt. Auf das Schlüsselwort kann eine Rolle folgen, dann die Fakten des Endes in beliebiger Reihenfolge, alles in der Zeile des Schlüsselworts:

```
import "uml"

model {
  order = uml:class "Order"
  line = uml:class "OrderLine"
  order -[uml:associates]-> line
    source "order" multiplicity "1" composite qualifier "id: UUID"
    target "lines" multiplicity "1..*" navigable
}
```

## Die Fakten

| Fakt               | Was er sagt und wie er gezeichnet wird                                                                                                                  |
| ------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `"role"`           | die Rolle, die das Element an diesem Ende spielt, direkt nach dem Schlüsselwort; neben dem Ende gezeichnet                                              |
| `multiplicity "…"` | wie viele es an diesem Ende gibt: `1`, `0..1`, `1..*`; neben dem Ende auf der anderen Seite der Linie gezeichnet oder an einer `er`-Linie als Krähenfuß |
| `navigable`        | das andere Ende erreicht dieses; eine offene Pfeilspitze                                                                                                |
| `not navigable`    | es erreicht dieses nicht; ein Kreuz                                                                                                                     |
| `composite`        | das Element an diesem Ende ist das Ganze und besitzt die Teile am anderen Ende; eine gefüllte Raute                                                     |
| `shared`           | das Element an diesem Ende enthält das andere, das für sich allein besteht; eine leere Raute                                                            |
| `owned`            | das Ende gehört dem Element am anderen Ende; ein Punkt                                                                                                  |
| `qualifier "…"`    | ein Schlüssel, der das Element am anderen Ende auswählt; wiederholbar; ein Kasten direkt am Element dieses Endes                                        |

### An welchem Ende ein Fakt steht

`composite` und `shared` stehen am Ende des Ganzen, wo die Raute gezeichnet wird, und ein Qualifizierer an dem Ende, an dem sein Kasten gezeichnet wird. Der Text sagt, was man sieht. Ein Import oder Export für ein UML-Werkzeug, dessen Metamodell die Aggregation am anderen Ende führt, übersetzt das.

### Navigierbarkeit

`navigable` hat zwei Schreibweisen, weil ein Ende drei Zustände hat:

| Das Ende sagt   | Gezeichnet                          |
| --------------- | ----------------------------------- |
| nichts          | was das Aussehen der Linie bestimmt |
| `navigable`     | eine Pfeilspitze                    |
| `not navigable` | ein Kreuz                           |

`not navigable` ist der UML-eigene Ausdruck für den dritten, und `not` nimmt nichts anderes an.

`<->` zeichnet an jedem Ende eine Pfeilspitze und sagt nichts über die Enden. Bei einer Assoziation sagst du mit `navigable`, welches Ende das andere erreicht.

## Ein Ende schreiben

- Ein Ende wird einmal geschrieben, mit allen seinen Fakten.
- Die Fakten [enden mit der Zeile des Schlüsselworts](line-ends.md), also beginnt die nächste Zeile immer eine eigene Angabe oder Anweisung.
- DiaDraw schreibt jedes Ende, das etwas sagt, in eine eigene Zeile unter den Kopf der Linie, seine Fakten in der Reihenfolge der Tabelle.

Anderswo sind `source` und `target` Namen. Eine Zeile, die mit einem davon beginnt und nicht unter einer Linie eingerückt ist, beginnt eine eigene Deklaration oder Linie (`source = queue "In"`, `target -> db`).

### Warnungen und Fehler

| Geschrieben                                                             | Was geschieht                                                                                                           |
| ----------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------- |
| Ein zweimal genannter Fakt                                              | Eine Warnung, und der letzte gewinnt                                                                                    |
| Ein Ende, das nichts sagt, oder ein leerer Text (`multiplicity ""`)     | Eine Warnung                                                                                                            |
| Ein zweimal geschriebenes Ende                                          | Eine Warnung. Die Fakten der zweiten Angabe kommen hinzu, und ein Fakt, den beide nennen, nimmt den Wert der zweiten an |
| `composite` mit `shared` oder `navigable` mit `not navigable`           | Ein Fehler, und der letzte gewinnt                                                                                      |
| Ein unvollständiger Fakt: `multiplicity` ohne seinen Text, `not` allein | Ein Fehler, der zeigt, was du schreibst                                                                                 |
| Ein falsch geschriebener Fakt                                           | Ein Fehler, der zeigt, was du schreibst                                                                                 |
| Eine Rolle nach den Fakten                                              | Ein Fehler, der zeigt, was du schreibst                                                                                 |
| Ein Fakt ohne sein Ende (`a -> b composite`)                            | Ein Fehler, der zeigt, was du schreibst                                                                                 |
| `source` oder `target` an einem Element                                 | Ein Fehler: Ein Element hat keine Enden                                                                                 |

Das alte `multiplicity "src" "tgt"` an einer Linie ist ein Fehler, der die richtigen Enden zeigt (`source multiplicity "1" target multiplicity "*"`). Seine Werte werden weiterhin gelesen, sodass die Zeichnung bleibt, während du die Datei korrigierst. Änderst du ein Ende im Bereich Properties, werden an seiner Stelle beide Enden geschrieben.

## Das Aussehen eines Endes und das der Linie

Die Raute, die Pfeilspitze oder das Kreuz eines Endes gehört zum Aussehen der Linie, wie die Zeichnung ihrer Art. Es geht vor dem Aussehen der Art und dem Design, aber nach den Stilblöcken, die die Linie nennen. `style pay { startArrow none }` nimmt es also weiterhin weg.

Ein Ende, das nichts über Navigierbarkeit oder Aggregation sagt, behält die Pfeilspitze, die ihm das Aussehen der Linie gibt.

## Arten, die ein Ende vorgeben

`uml:associates` aus der Bibliothek uml ist eine Assoziation, gezeichnet als einfache Linie. `uml:composes` und `uml:aggregates` sind Assoziationen, deren Quellende mit `composite` oder `shared` vorgegeben ist. `a -[uml:composes]-> b` sagt dasselbe wie `a -[uml:associates]-> b source composite`.

Die eigenen Fakten einer Linie gehen vor denen ihrer Art, mit einer Warnung, wenn einer davon der Art einer eingebauten Bibliothek widerspricht (`-[uml:composes]-> … source shared`). Eine Bibliothek deklariert die Enden, die ihre Arten vorgeben, unter `ends` in deren Manifest (siehe [Beziehungsarten im Manifest](../libraries/relationships.md#vorgegebene-enden)).

## Was die Importe und Exporte lesen

### draw.io

Der Import liest eine Linie als `uml:associates` mit Enden, wenn sie Folgendes hat:

- eine Raute oder ein Kreuz an einem Ende oder
- eine Multiplizität in einer Beschriftung an einem ihrer Enden und höchstens offene Pfeilspitzen.

Nummerierte Schritte an den Pfeilen eines Flussdiagramms bleiben Beschriftungen.

| An der draw.io-Linie      | Das Ende sagt                                  |
| ------------------------- | ---------------------------------------------- |
| Eine gefüllte Raute       | `composite`                                    |
| Eine leere Raute          | `shared`                                       |
| Ein Kreuz                 | `not navigable`                                |
| Eine offene Pfeilspitze   | `navigable`                                    |
| Eine Beschriftung am Ende | die Multiplizität des Endes, sonst seine Rolle |

Dazu gehört auch die eigene Beschriftung der Linie, wenn sie an einem Ende steht, wo die UML-Vorlagen von draw.io sie platzieren.

Über die gelesenen Pfeilspitzen bestimmen danach die Enden. Die Stilblöcke der Linie behalten also nur die, die kein Ende liest (etwa eine klassische, die ausgeschrieben ist, wo draw.io sie standardmäßig zeichnet).

Ein Ende, das später seine Navigierbarkeit oder Aggregation nennt, während diese Blöcke dort noch eine andere Pfeilspitze oder die Füllung einer Raute setzen, bekommt eine Warnung, denn die Blöcke der Linie gewinnen.

Der Export schreibt die Enden als Pfeilspitzen zurück, über den draw.io-Stil einer importierten Linie, und als Beschriftungen an den Enden.

### PlantUML

Die Assoziationen eines Klassendiagramms liest der Import so, wie der draw.io-Import eine UML-Linie liest. `*--`, `o--` und `x--` sind `uml:associates` mit Enden, ebenso `-->` und `--` zwischen Klassenkästen oder mit einer Multiplizität. Klassenkästen sind Klassen, Objekte, Datentypen, Aufzählungen, Signale und Stereotype.

### Die Palette Entity Relation von draw.io

Auf einer Seite mit dieser Palette liest der Import Krähenfüße und Chens Beschriftungen der Enden stattdessen als Multiplizitäten von `er:relates`- und `er:participates`-Linien (siehe [ER-Diagramme und draw.io](../libraries/er-drawio.md)):

- Krähenfüße: `ERmandOne`, `ERone`, `ERzeroToOne`, `ERoneToMany`, `ERzeroToMany`, `ERmany`;
- Chens Beschriftungen der Enden: `1`, `N`, `M`, `(1,1)`.

Der Export schreibt keine Beschriftung für eine Multiplizität, die ihr Krähenfuß schon zeichnet, und zeichnet den Krähenfuß eines seither geänderten Endes neu.
