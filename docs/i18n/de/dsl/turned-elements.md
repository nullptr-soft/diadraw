# Gedrehte Elemente

Das `rotate` einer Ansicht dreht ein Element mit allem, was darin gezeichnet ist, als ein Stück um die Mitte seines Kastens:

```
model {
  shop = system "Shop" {
    web = container "Web app"
    orders = database "Orders"
    web -> orders
  }
}

view main {
  include *
  rotate shop 30
}
```

- Die Kinder behalten darin ihren Platz, und das eigene `rotate` jedes Kindes kommt zu dem des Elements hinzu.
- Auch die Linien zwischen ihnen drehen sich mit. Eine Linie zu etwas außerhalb führt dorthin, wo das Kind am Ende liegt.
- Der Text an den Linien und die Notizen, Texte und Rahmen der Ansicht bleiben aufrecht.

## Aufrecht angeordnet, dann gedreht

Das Element wird angeordnet, als stünde es aufrecht, und dann gedreht.

| Geschrieben                                                                   | Gibt an                            |
| ----------------------------------------------------------------------------- | ---------------------------------- |
| Ein `pin` von etwas darin                                                     | Wo es vor der Drehung liegt        |
| In einer festen Ansicht das `via` einer Linie, deren Enden beide darin liegen | Wo die Linie vor der Drehung liegt |
| Das `via` einer Linie nach außen                                              | Wo die Linie gezeichnet ist        |

## Was als ignoriert gemeldet wird

| Hinweis                             | Wann                                                                                                                                           |
| ----------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------- |
| `align`, `order`, `pin a.b below c` | Er bindet ein Element im Inneren an eines außerhalb oder an das gedrehte Element selbst                                                        |
| `rotate`                            | In einer Sequenzansicht                                                                                                                        |
| `rotate`                            | An einer Zeile oder einem Port: Sie drehen sich nur mit ihrem Eigentümer                                                                       |
| `rotate`                            | An einer Gruppe, die um das gezeichnet ist, was über `in` zu ihr gehört (einer Lane), oder an einem Bogen, der quer über Linien gezeichnet ist |
| `rotate`                            | An einem Element, in dem andere liegen, wenn es schon in acht gedrehten liegt                                                                  |
