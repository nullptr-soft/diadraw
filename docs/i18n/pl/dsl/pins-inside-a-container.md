# Przypięcia wewnątrz kontenera

Punkt w `pin a.b at X, Y` liczy się od lewego górnego rogu prostokąta, w którym narysowany jest `a.b`. Tak jest w każdym układzie oprócz `sequence`, gdzie `pin` nic nie robi:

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

Ten kod rysuje `web` 40 w prawo od lewego boku `shop` i 60 poniżej jego górnej krawędzi, w punkcie 240, 160. Przesunięcie `shop`, przez jego przypięcie lub przez układ, zabiera ze sobą `web`, a `web` jest tak samo daleko od rogu `shop` także wtedy, gdy `shop` nie ma `pin`. Element, który nie leży w żadnym prostokącie, liczy się od rogu strony, 0, 0.

## Który to prostokąt

Tym prostokątem jest kontener elementu, jeśli widok go rysuje. Gdy widok pomija ten kontener, element nie jest rysowany w żadnym prostokącie, bez względu na to, w czym leży sam kontener. Blok `group` się nie liczy, podobnie jak grupa, do której element należy przez `in`.

| Element                                                                             | Jego punkt liczy się od                               |
| ----------------------------------------------------------------------------------- | ----------------------------------------------------- |
| Jest rysowany przez notację poza swoim kontenerem, tak jak `er:chen` rysuje atrybut | Prostokąta, w którym jest rysowany, albo rogu strony  |
| Leży w obróconym kontenerze                                                         | Miejsca, w którym róg kontenera jest przed obróceniem |
| Jest portem                                                                         | Rogu swojego właściciela                              |

W widoku `layout fixed` [dodatek](element-style-keys.md#dodatki) zachowuje swoje miejsce na rodzicu, bez względu na to, co mówi jego `pin`.

Punkty zgięcia w `route` oraz `at X, Y` notatki, tekstu lub ramki zawsze liczą się od rogu strony.

## Róg kontenera zostaje na miejscu

`pin … at` wewnątrz kontenera zostawia róg kontenera tam, gdzie jest: kontener rośnie w prawo i w dół. Punkt na lewo od własnego odstępu kontenera lub nad nim zostaje taki, jak go zapisano, na krawędzi kontenera lub na jego nazwie.

`pin db left of web` lub `above web`, gdy `web` ma punkt, a wewnątrz odstępu nie ma miejsca na `db`, nie jest spełniane i wywołuje ostrzeżenie.

Inna wskazówka nadal może umieścić prostokąt bez punktu za lewym bokiem lub nad górną krawędzią. Kontener rośnie wtedy w tę stronę, a to, co jest w nim przypięte, idzie za jego rogiem.

## Co nie ma przypięcia w widoku o stałym układzie

W widoku `layout fixed` to, co nie ma `pin`, staje w rzędzie pod tym, co jest przypięte obok niego, w swoim kontenerze lub na stronie. Kontener bez `pin` też staje w tym rzędzie, razem ze swoją zawartością.
