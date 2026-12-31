# Pins in einem Container

Der Punkt in `pin a.b at X, Y` zählt ab der linken oberen Ecke des Kastens, in dem `a.b` gezeichnet ist. So ist es in jedem Layout außer `sequence`, wo ein `pin` nichts bewirkt:

```
model {
  shop = system "Shop" {
    web = container "Web app"
  }
}

view main {
  include *
  pin shop at 200, 100
  pin shop.web at 40, 60
}
```

Dieser Code zeichnet `web` 40 rechts von der linken Seite von `shop` und 60 unter dessen Oberkante, bei 240, 160. Verschiebst du `shop`, durch seinen Pin oder durch das Layout, geht `web` mit, und `web` ist auch dann genauso weit von der Ecke von `shop` entfernt, wenn `shop` keinen `pin` hat. Ein Element, das in keinem Kasten liegt, zählt ab der Ecke der Seite, 0, 0.

## Welcher Kasten es ist

Der Kasten ist der Container des Elements, wenn die Ansicht ihn zeichnet. Lässt die Ansicht diesen Container weg, ist das Element in keinem Kasten gezeichnet, egal worin der Container selbst liegt. Ein `group`-Block zählt nicht, ebenso wenig eine Gruppe, zu der das Element über `in` gehört.

| Das Element                                                                                         | Sein Punkt zählt ab                                                 |
| --------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------- |
| Wird von einer Notation außerhalb seines Containers gezeichnet, wie `er:chen` ein Attribut zeichnet | Dem Kasten, in dem es gezeichnet ist, oder der Ecke der Seite       |
| Liegt in einem gedrehten Container                                                                  | Der Stelle, an der die Ecke liegt, bevor der Container gedreht wird |
| Ist ein Port                                                                                        | Der Ecke seines Eigentümers                                         |

In einer Ansicht mit `layout fixed` behält ein [Zusatz](element-style-keys.md#zusätze) seinen Platz an seinem Elternelement, egal was sein `pin` sagt.

Die Knickpunkte eines `route` und das `at X, Y` einer Notiz, eines Textes oder eines Rahmens zählen immer ab der Ecke der Seite.

## Die Ecke des Containers bleibt

Ein `pin … at` in einem Container lässt dessen Ecke, wo sie ist: Der Container wächst nach rechts und nach unten. Ein Punkt links vom oder über dem Innenabstand des Containers bleibt, wie er geschrieben ist, auf dem Rand des Containers oder auf seinem Namen.

Ein `pin db left of web` oder `above web` wird nicht befolgt, wenn `web` einen Punkt hat und innerhalb des Abstands kein Platz für `db` ist; dazu gibt es eine Warnung.

Ein anderer Hinweis kann einen Kasten ohne Punkt trotzdem über die linke Seite oder die Oberkante hinaus setzen. Der Container wächst dann dorthin, und was darin angeheftet ist, geht mit seiner Ecke mit.

## Was in einer festen Ansicht keinen Pin hat

In einer Ansicht mit `layout fixed` kommt alles ohne `pin` in eine Reihe unter dem, was daneben angeheftet ist, in seinem Container oder auf der Seite. Auch ein Container ohne `pin` kommt in diese Reihe, samt seinem Inhalt.
