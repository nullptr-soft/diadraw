# Samouczek na płótnie

W tym samouczku narysujesz myszą mały sklep internetowy: kto go używa, z czego się składa i jak jego części ze sobą rozmawiają. Wpisujesz tylko etykiety. Obok płótna DiaDraw zapisuje diagram jako tekst.

Otwórz [aplikację internetową](https://nullptr-soft.github.io/diadraw/app/) albo aplikację na komputer i wybierz **File ▸ New**, aby zacząć od pustego diagramu.

## 1. Dodaj dwa prostokąty

1. Kliknij **Add shape** i wybierz **person**.
2. Kliknij dwukrotnie postać, wpisz `Customer` i naciśnij Enter.
3. Tak samo dodaj **system** i nazwij go `Shop`.

![Customer i Shop obok siebie na płótnie oraz dwa wiersze tekstu, które je deklarują](images/tutorial-shapes.png)

Każdy kształt to jeden wiersz tekstu. `person1` to nazwa, którą płótno nadało postaci, aby reszta tekstu mogła jej używać, a `"Customer"` to wpisana przez Ciebie etykieta:

```
  person1 = person "Customer"
```

## 2. Połącz je

1. Kliknij `Customer`. Przy prawym boku pojawi się okrągły uchwyt.
2. Przeciągnij ten uchwyt (1) na `Shop` (2) i puść.

![Zaznaczony Customer, z numerem 1 przy okrągłym uchwycie i 2 obok Shop](images/tutorial-connect.png)

`Shop` przesuwa się pod `Customer`: układ podąża za strzałkami, a Ty nie musisz niczego ustawiać. W tekście też jest linia, jako `person1 -> system1`.

## 3. Powiedz, co znaczy linia

Kliknij dwukrotnie linię, wpisz `buys from` i naciśnij Enter.

![Etykieta "buys from" wpisywana na linii między Customer i Shop](images/tutorial-label.png)

## 4. Zajrzyj do środka sklepu

1. Kliknij `Shop` i wybierz **Diagram ▸ Open inside**. Płótno jest puste, a wiersz stanu ostrzega o tym, dopóki sklep nie ma żadnej części.
2. Dodaj **container** i nazwij go `Web app`.
3. Dodaj kolejny i nazwij go `API`.
4. Dodaj **database** i nazwij ją `Orders DB`.

![Wnętrze sklepu: Web app, API i Orders DB w rzędzie, w widoku system1](images/tutorial-inside.png)

Masz teraz dwa widoki jednego modelu. Lista nad płótnem, po prawej, mówi, który z nich widzisz. Wybierz na niej `default`, aby zobaczyć cały diagram z częściami wewnątrz sklepu, i `system1`, aby wrócić.

Połącz części jak w kroku 2: `Web app` z `API`, a `API` z `Orders DB`.

## 5. Przesuń prostokąt

Przeciągnij `Orders DB` na prawo od `API`. Czerwona linia pokazuje, kiedy oba są na tej samej wysokości.

![Orders DB w drodze na prawo od API, z czerwoną linią przez środek obu](images/tutorial-move.png)

Po puszczeniu przycisku w tym widoku zapisuje się położenie prostokąta (u Ciebie liczby będą inne):

```
  pin system1.database1 at 200, 89
```

Przytrzymaj podczas przeciągania Option (Alt w systemach Windows i Linux), a zamiast liczb zapisze się reguła: tutaj `align system1.container2 system1.database1`, która trzyma oba na jednej wysokości. Pozostałe reguły wymienia strona [Przesuwanie elementów](moving.md#ustawianie-względem-sąsiadów).

## 6. Nadaj mu kolor

1. Kliknij `Orders DB` i otwórz **Properties** przyciskiem na prawym końcu paska nad płótnem.
2. W części **Appearance** kliknij kolor obok **Fill** i wybierz **Orange**.

![Zaznaczony Orders DB i kolory, które Fill podsuwa w panelu Properties](images/tutorial-colour.png)

Kolor trafia do bloku `style` na początku tekstu, więc obowiązuje w każdym widoku.

## Co udało Ci się narysować

To cały dokument, tak jak pokazuje go widok `default`:

```diadraw example
style system1.database1 {
  fill "#f97316"
}

model {
  person1 = person "Customer"
  system1 = system "Shop" {
    container1 = container "Web app"
    container2 = container "API"
    database1 = database "Orders DB"
  }
  person1 -> system1 "buys from"
  system1.container1 -> system1.container2
  system1.container2 -> system1.database1
}

view default {
  include *
}

view system1 of system1 {
  include *
  pin system1.database1 at 200, 89
}
```

Zapisz go poleceniem **File ▸ Save** albo zrób z niego obraz poleceniem [**File ▸ Export**](exporting.md).

## Dokąd dalej

| Aby                                          | Przeczytaj                                                                                                                |
| -------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------- |
| Zbudować ten sam sklep, pisząc               | [Samouczek](https://nullptr-soft.github.io/diadraw/pl/learn/tutorial/), który prowadzi dalej, do diagramu sekwencji       |
| Poznawać po jednej funkcji w samej aplikacji | [Samouczki w aplikacji](tutorials.md), w menu **Help ▸ Tutorials**                                                        |
| Nadać `person1` i pozostałym własne nazwy    | [Zmiana nazwy elementu](renaming.md)                                                                                      |
| Narysować diagram innego typu                | [Schematy blokowe](flowcharts.md), [UML](uml.md), [diagramy sekwencji](sequence-diagrams.md) lub [BPMN](bpmn-diagrams.md) |
