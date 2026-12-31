# Rysowanie ręczne w widokach o stałym układzie

Większość widoków rozmieszcza się sama: mówisz, co w nich jest, i możesz sterować układem za pomocą wskazówek takich jak `pin db below web`. Widok z `layout fixed` działa odwrotnie. Każdy prostokąt zostaje tam, gdzie go postawisz, w wybranym rozmiarze, a linie zginają się tam, gdzie im każesz.

Używają go diagramy importowane z draw.io i może go użyć każdy widok, który napiszesz:

```diadraw example
model {
  web = container "Web app"
  db = database "Orders"
  writes = web -> db "writes"
}

view checkout {
  include *
  layout fixed
  pin web at 40, 40 size 160, 70
  pin db at 320, 200
  route writes via 380, 90
}
```

| Wiersz                     | Do czego służy                                                                                 |
| -------------------------- | ---------------------------------------------------------------------------------------------- |
| `pin web at 40, 40`        | Umieszcza lewy górny róg prostokąta w tym punkcie                                              |
| `size 160, 70` za nim      | Nadaje prostokątowi szerokość i wysokość. Bez tego ma on rozmiar, którego wymaga jego etykieta |
| `route writes via 380, 90` | Wymienia punkty, w których linia się zgina                                                     |

`route` wskazuje linię po nazwie albo po końcach, jak `route web -> db` (zobacz [Wskazywanie linii po nazwie](relationship-ids.md#wskazywanie-linii-po-nazwie)). Elementy bez `pin` ustawiają się w rzędzie pod przypiętymi.

## Prostokąty wewnątrz kontenera

Punkt prostokąta w kontenerze liczy się od lewego górnego rogu kontenera:

```
view checkout {
  include *
  layout fixed
  pin shop at 200, 100
  pin shop.web at 40, 60
}
```

Tutaj `web` stoi w punkcie 240, 160 strony.

- Kontener bez rozmiaru jest tak duży, jak wymaga tego jego zawartość.
- To, co nie ma `pin`, ustawia się pod przypiętymi prostokątami własnego kontenera. Kontener bez niego ustawia się jak każdy inny prostokąt, razem z zawartością.
- Punkty zgięcia w `route` zawsze liczą się od strony.

## Rysowanie na płótnie

Wszystko to możesz narysować na płótnie:

| Aby                                                   | Zrób to                                           | Co zmienia się w tekście    |
| ----------------------------------------------------- | ------------------------------------------------- | --------------------------- |
| Przesunąć prostokąt                                   | Przeciągnij go                                    | Jego `pin … at`             |
| Zmienić rozmiar prostokąta                            | Przeciągnij jeden z uchwytów w jego rogach        | Jego `pin … at … size`      |
| Zgiąć linię                                           | Przeciągnij uchwyt na linii                       | Jej `route … via`           |
| Wybrać, w którym miejscu linia dochodzi do prostokąta | Przeciągnij koniec linii wzdłuż brzegu prostokąta | Jej `route … from` lub `to` |

Uchwyty widać, gdy zaznaczony jest dokładnie jeden prostokąt lub jedna linia, w aplikacji internetowej i w aplikacji na komputer.

Działają też wewnątrz [obróconego kontenera](resize-and-rotate.md#obracanie-kontenera). Wiersze `pin` i `route` jego zawartości [mówią, gdzie jest przed obrotem](resize-and-rotate.md#wskazówki-w-obróconym-kontenerze).

## Przesuwanie

Przeciągnij prostokąt, a wyląduje tam, gdzie go upuścisz, z Option (Alt) lub bez. Jego wiersz `pin … at` dostaje nową pozycję, a rozmiar, który miał, zostaje. Kontener zabiera ze sobą wszystko, co w nim jest, i zgięcia linii między tymi elementami.

Gdy widać [siatkę](grid.md), prostokąt ląduje w jej punkcie. Strona [Przesuwanie elementów](moving.md) mówi, co robi przeciąganie w innych układach.

## Zmiana rozmiaru

Przeciągnij uchwyt w rogu zaznaczonego prostokąta, [jak w każdym widoku](resize-and-rotate.md#zmiana-rozmiaru). Gdy puścisz, `pin` prostokąta dostaje nową pozycję i rozmiar:

| Przedtem                            | Po                                               |
| ----------------------------------- | ------------------------------------------------ |
| `pin web at 40, 40   // storefront` | `pin web at 40, 40 size 180, 80   // storefront` |

Prostokąt bez `pin` dostaje go w miejscu, w którym był. Aby usunąć rozmiar, zobacz [Dopasowanie prostokąta do zawartości](resize-and-rotate.md#dopasowanie-prostokąta-do-zawartości).

To, co jest przypięte w kontenerze, zostaje na swoim miejscu na stronie: gdy przesuwa się lewy lub górny bok kontenera, wiersze `pin` w środku są przepisywane. Reszta ustawia się od nowego rogu.

Obrócony kontener obraca się wokół swojego środka. Dlatego przesunięcie dowolnego boku jego lub kontenera w nim może przepisać zgięcia linii w środku i zmienić przypięcia o ułamek.

## Zginanie linii

Zaznacz jedną linię, a pojawią się na niej uchwyty:

| Co przeciągasz                               | Do czego służy       |
| -------------------------------------------- | -------------------- |
| Okrągły uchwyt w punkcie zgięcia             | Przesuwa to zgięcie  |
| Mniejszy, jaśniejszy uchwyt pośrodku odcinka | Dodaje w nim zgięcie |
| Zgięcie na prostą między sąsiednimi          | Usuwa to zgięcie     |

Gdy puścisz, `route` linii wymienia po kolei wszystkie jej punkty zgięcia:

```
  route writes via 380, 90 380, 150
```

### Co zostaje w trasie

- `from` lub `to`, które już jest w trasie i mówi, [gdzie linia dochodzi do prostokątów](#gdzie-linia-dochodzi-do-prostokątów), zostaje.
- Trasa bez punktów zgięcia oraz bez `from` i `to` jest usuwana, a linia znów jest prosta.

Tam, gdzie linie biegłyby jedna po drugiej, DiaDraw rysuje je w odstępie kilku pikseli. Uchwyty zostają na zgięciach zapisanych w tekście i tylko one są zapisywane z powrotem.

### Linie, które zachowują kształt

Kształt linii to jej [styl połączenia](line-styles.md). Dwa z nich zachowują go podczas zginania:

| Kształt                                        | Co zachowuje                                                                                      |
| ---------------------------------------------- | ------------------------------------------------------------------------------------------------- |
| Kąty proste (`orthogonalEdgeStyle`)            | Kąty proste: po przesunięciu zgięcia linia dostaje potrzebne narożniki                            |
| Straight+, prostopadłe końce (`perpendicular`) | Krótkie odcinki przy końcach: uchwyty są na zgięciach między nimi, a one przesuwają się z końcami |

### Jakiej nazwy używa trasa

| Wiersz                                                       | Co zapisuje zgięcie                   |
| ------------------------------------------------------------ | ------------------------------------- |
| Ma nazwę                                                     | `route writes via …`                  |
| Nie ma nazwy i jest jedyną linią między swoimi końcami       | `route web -> db via …`               |
| Nie ma nazwy i jest jedną z kilku między tymi samymi końcami | Najpierw jej nazwę, a potem jej trasę |

Płótno bierze nazwę z etykiety linii albo z jej końców: `web -> cache "reads"` staje się `reads = web -> cache "reads"`, razem z `route reads via …`.

Przełączenie linii albo zmiana jej na jedno- lub dwukierunkową może postawić ją obok linii z trasą między tymi samymi końcami. Płótno nadaje wtedy tamtej linii nazwę w ten sam sposób.

Gdy zmienisz końce linii w tekście, trasa zapisana po końcach może przestać działać. Dlatego [nadaj relacji nazwę](relationship-ids.md#kiedy-nadać-relacji-nazwę), gdy kształtujesz jej linię ręcznie: `writes = web -> db`.

## Gdzie linia dochodzi do prostokątów

Linia wychodzi z prostokąta i wchodzi do niego tam, gdzie na niego wskazuje. Aby wybrać to miejsce, zaznacz linię i przeciągnij okrągły uchwyt na jej końcu wzdłuż brzegu prostokąta, na którym jest.

Kreskowana linia i pozycja miejsca pokazują, dokąd trafi. Puść, a koniec zostanie tam **ustalony**:

```
  route writes from 1, 0.25 to 0, 0.5
```

`from` to miejsce, w którym linia opuszcza źródło, a `to`, w którym wchodzi do celu, jako ułamki prostokąta. `0, 0` to jego lewy górny róg, a `1, 1` prawy dolny, więc `1, 0.25` leży na prawym boku, w jednej czwartej wysokości od góry.

Koniec zachowuje miejsce na prostokącie, gdy prostokąt zostaje przesunięty, powiększony lub obrócony, a punkty zgięcia linii zostają na miejscu.

| Gdzie puszczasz koniec                             | Co się dzieje                                                                                             |
| -------------------------------------------------- | --------------------------------------------------------------------------------------------------------- |
| Blisko brzegu prostokąta                           | Zostaje tam ustalony                                                                                      |
| Wyraźnie wewnątrz prostokąta                       | Zostaje zwolniony: linia wskazuje na prostokąt jak wcześniej                                              |
| Tam, skąd go wzięto                                | Nic                                                                                                       |
| Na innym elemencie, porcie lub linii, jak wszędzie | Linia zostaje [przełączona](reconnecting-lines.md#jak-przełączyć-linię), a ustalony koniec jest zwalniany |

Koniec przyciąga się do środka boku oraz do [siatki](grid.md), gdy ją widać. Na rombie, elipsie i okręgu podąża za kształtem i przyciąga się do jego czterech skrajnych punktów.

### Końce, które zachowują swoje miejsce

| Koniec                                                                           | Gdzie zostaje              |
| -------------------------------------------------------------------------------- | -------------------------- |
| Na porcie                                                                        | Przy porcie                |
| Linii od lub do wiersza tabeli                                                   | Przy boku tego wiersza     |
| Wspólny dla linii [zbioru kategorii](../dsl/category-sets-and-exclusive-arcs.md) | Przy okręgu zbioru         |
| Linii, która kończy się na innej linii                                           | Tam, gdzie rysuje go układ |

### Linie pod kątem prostym z ustalonym końcem

Linia bez punktów zgięcia omija inne prostokąty, zaczynając od boku, na którym jest ustalony koniec. Linia z punktami zgięcia dochodzi do tego boku prostopadle: gdy ostatnie zgięcie prowadziłoby ją wzdłuż boku, na przykład po przesunięciu prostokąta, skręca 20 pikseli od boku i wchodzi prosto.

Niektóre zostają tak, jak prowadzi je trasa, i mogą przeciąć prostokąt, więc dodaj im punkty zgięcia:

- linia z końcem ustalonym na obróconym prostokącie;
- linia z końcem ustalonym w rogu kontenera lub w jego wnętrzu, której drugi koniec jest w tym kontenerze;
- w motywie `drawio` linia z własnym wyglądem z draw.io, jaki mają linie importowane, zginana tak, jak robi to draw.io.

## Co dzieje się z tekstem

Każda zmiana to mała edycja pliku i jeden krok cofania, wspólny z edytorem tekstu.

| Zmiana                                | Co zostaje zapisane                                                                                              |
| ------------------------------------- | ---------------------------------------------------------------------------------------------------------------- |
| `pin` lub `route`, które już tam jest | Zmieniane w miejscu. Komentarz za nim zostaje                                                                    |
| To samo w widoku systemu              | Nazwa zostaje taka, jaką wpisano: `pin web`, a nie `pin shop.web`                                                |
| Nowe `pin` lub `route`                | Dodawane za innymi wierszami widoku                                                                              |
| Współrzędne                           | Zaokrąglane do liczb całkowitych, chyba że trzeba utrzymać na miejscu zawartość kontenera o zmienionym rozmiarze |
| Ułamki w `from` lub `to`              | Zaokrąglane do czterech cyfr                                                                                     |

## W innych układach

Uchwyty do zginania widać tylko w widokach o stałym układzie, a przeciągnięcie końca linii w innych tylko ją przełącza. W pozostałych widokach linie pochodzą z układu: dodaj `layout fixed`, aby narysować widok ręcznie, albo steruj układem za pomocą wskazówek ([Układy](layouts.md)).

Zmiana rozmiaru działa w każdym widoku, a obracanie w każdym oprócz diagramu sekwencji: zobacz [Zmiana rozmiaru i obracanie](resize-and-rotate.md).
