# Układy

Wiersz `layout` widoku wybiera algorytm, który rozmieszcza elementy i prowadzi linie. W układach automatycznych nigdy nie podajesz współrzędnych: wybierasz algorytm pasujący do obrazu, nadajesz mu kierunek i poprawiasz go wskazówkami, gdy źle zgadnie.

```
view checkout of shop {
  include *
  layout tree direction right spacing 40
}
```

`direction` (`down`, `right`, `up`, `left`) i `spacing` (piksele między prostokątami) są opcjonalne, tak jak algorytm: `layout direction right` to widok warstwowy biegnący w prawo. Bez wiersza `layout` widok używa `layered` i biegnie w dół (widok scenariusza używa `sequence`). Gdy DiaDraw zmienia plik, nie zapisuje żadnej z tych wartości domyślnych.

## Ustawianie układu z płótna

Kliknij pustą część płótna. Panel Properties zaczyna się od **View**, czyli od widoku, na który patrzysz. Pod tym, [co widok pokazuje](what-a-view-shows.md#wybór-tego-co-pokazuje), są części jego wiersza `layout`:

| Pole          | Co ustawia                                                                      | Jest dla                                                 |
| ------------- | ------------------------------------------------------------------------------- | -------------------------------------------------------- |
| **Layout**    | Algorytm, z jednym zdaniem o tym, co robi                                       | Każdego widoku. **Sequence** jest dla widoku scenariusza |
| **Direction** | W którą stronę biegnie widok                                                    | Layered, Tree i Grid                                     |
| **Spacing**   | Piksele między prostokątami. Puste pole to **Automatic**: własne odstępy układu | Każdego układu oprócz Fixed i Sequence                   |

Gdy próbujesz innego układu, kierunek i odstępy przechodzą na następny, z wyjątkiem sekwencji, która nie przyjmuje żadnego z nich.

**Fixed** umieszcza tylko to, co ma `pin … at`: prostokąty bez niego ustawiają się w rzędzie. Wybierz go dla widoku, który chcesz [narysować ręcznie](fixed-views.md). Undo przywraca poprzedni układ.

Kierunek samego kontenera jest w jego właściwościach: zobacz [Kontenery](#kontenery).

## Wybór algorytmu

| Algorytm   | Jak rozmieszcza elementy                                     | Linie                          | Dobry do                                                       |
| ---------- | ------------------------------------------------------------ | ------------------------------ | -------------------------------------------------------------- |
| `layered`  | w warstwach zgodnie z kierunkiem, z małą liczbą przecięć     | kąty proste                    | architektury, schematów blokowych, wszystkiego, co ma kierunek |
| `tree`     | jako uporządkowane drzewo, rodzice pośrodku nad dziećmi      | jak w schemacie organizacyjnym | schematów organizacyjnych, hierarchii, drzew decyzyjnych, menu |
| `grid`     | w rzędach lub kolumnach, w kolejności z modelu               | kąty proste                    | katalogów, spisów, stron „wszystkie nasze usługi”              |
| `radial`   | na pierścieniach wokół elementu z największą liczbą połączeń | proste                         | układu piasta i szprychy, systemu i jego sąsiadów              |
| `force`    | tak, że połączone elementy się przyciągają, a inne odpychają | proste                         | sieci i map bez głównego kierunku                              |
| `fixed`    | dokładnie tam, gdzie umieszcza je `pin … at`                 | tak, jak poprowadzono          | diagramów rysowanych ręcznie i importowanych                   |
| `sequence` | jako linie życia, z krokami scenariusza                      | komunikaty                     | interakcji w czasie (zobacz dokumentację DSL)                  |

W razie wątpliwości zacznij od `layered`: radzi sobie z każdym grafem i trzyma się kierunku strzałek. Zmień go, gdy obraz, o który Ci chodzi, ma własny kształt.

### layered

Układ domyślny. Elementy leżą w warstwach tak, aby większość linii szła w kierunku widoku, a kolejność w każdej warstwie jest dobrana tak, by unikać przecięć. Linie omijają prostokąty, zginając się pod kątem prostym.

Warstwa to rząd, gdy widok biegnie w dół lub w górę, a kolumna, gdy biegnie w prawo lub w lewo. O warstwach decydują linie, a element dzieli warstwę tylko z innymi ze swojego kontenera.

#### Sterowanie warstwami

Steruje nimi kilka wierszy w widoku:

```
view orders {
  layout layered direction down
  pin start first                 // in the top row
  pin done failed last            // both in the bottom row
  align review approve reject     // one row, whichever way the view flows
  order approve review reject     // their order within it
  pin archive below done          // a later row than done's
}
```

| Wiersz                     | Do czego służy                                                                                        |
| -------------------------- | ----------------------------------------------------------------------------------------------------- |
| `pin a b first`            | Umieszcza je w pierwszej warstwie. Mogą w niej być też inne elementy                                  |
| `pin a b last`             | Umieszcza je w ostatniej warstwie                                                                     |
| `align a b c`              | Umieszcza je w jednej warstwie: w rzędzie w tym widoku, a w kolumnie, gdyby biegł w prawo             |
| `align a b c horizontally` | Ustawia je obok siebie, w którąkolwiek stronę biegnie widok. `vertically` ustawia je jeden nad drugim |
| `order a b c`              | Ich kolejność w warstwie                                                                              |

- Linia do elementu pierwszego lub od ostatniego biegnie pod prąd.
- Wewnątrz kontenera pierwsza i ostatnia warstwa to warstwy kontenera. W siatce torów to warstwy rzędu, w którym jest element.
- Wyrównane elementy z dwóch kontenerów stają w jednej linii, ale każdy jest rozmieszczany ze swoim kontenerem.
- **Diagram › Layer** zapisuje te wiersze dla zaznaczonych prostokątów i je cofa: zobacz [Wybór warstwy z menu](moving.md#wybór-warstwy-z-menu).

Numeru warstwy nie da się podać. Warstwy są wyznaczane na nowo, gdy linie się zmieniają, więc po niezwiązanej zmianie numer wskazywałby inny rząd. Te wiersze zachowują sens.

#### Sterowanie wszystkimi elementami ze znacznikiem

`tag "db"` w `align` albo w `pin … first` lub `last` oznacza każdy narysowany element z tym znacznikiem. `database tag "db"` oznacza bazy danych, które go mają. Dlatego `pin tag "db" last` trzyma je wszystkie w ostatniej warstwie, także te, które dodasz później. Przeciągnięcie jednego z nich zapisuje zamiast znacznika nazwy pozostałych.

### tree

Każdy element wisi pod tym, którego linia dochodzi do niego pierwsza, więc `a -> b` czyni `b` dzieckiem `a`. Elementy, na które nic nie wskazuje, to korzenie, obok siebie w kolejności, w jakiej deklaruje je model. Dzieci idą w kolejności swoich linii.

Linia, która nie należy do drzewa, na przykład od drugiego rodzica albo z powrotem w górę, też jest rysowana i omija prostokąty.

Linie drzewa idą od rodzica do poprzeczki tuż za jego rzędem, wzdłuż niej i dalej do dziecka, jak w schemacie organizacyjnym. Etykieta linii leży na jej ostatnim odcinku, obok dziecka, a odstęp między rzędami rośnie, żeby ją zmieścić. `direction right` kładzie drzewo na boku; `up` i `left` je odwracają.

### grid

Elementy wypełniają siatkę w kolejności, w jakiej deklaruje je model, a rzędów jest mniej więcej tyle co kolumn. Dziewięć elementów daje trzy rzędy po trzy; dziesięć daje rzędy po cztery, cztery i dwa. Aby ustawić jeden przed drugim, [przesuń go w górę lub w dół](moving.md#zmiana-kolejności-w-tekście) w tekście.

Każda kolumna jest tak szeroka jak jej najszerszy prostokąt, a każdy rząd tak wysoki jak jego najwyższy. Prostokąty stoją pośrodku komórek.

| `direction`      | Jak wypełnia się siatka                 |
| ---------------- | --------------------------------------- |
| `down`, domyślny | Rząd po rzędzie, z góry na dół          |
| `right`          | Kolumna po kolumnie, od lewej do prawej |
| `up`, `left`     | Te same dwa, od drugiej strony          |

Linie biegną między komórkami, więc siatka pasuje do widoków z niewieloma liniami. Gdy linii jest dużo, wybierz `layered`.

### radial

Element z największą liczbą linii trafia na środek. Elementy, z którymi się łączy, leżą na pierścieniu wokół niego, ich sąsiedzi na następnym i tak dalej.

- Każda gałąź dostaje wycinek koła proporcjonalny do liczby elementów, które na niej wiszą.
- Odstępy między pierścieniami są takie, by zmieściły się prostokąty i etykiety.
- Części widoku, które nie są ze sobą połączone, leżą obok siebie.
- Kierunek nie ma znaczenia.

### force

Każda para elementów się odpycha, a każda linia przyciąga swoje końce, aż ruch ustanie. Mocno połączone elementy lądują blisko siebie, co pokazuje skupiska, których w widoku warstwowym można nie zauważyć. Kierunek nie ma znaczenia.

Ten sam widok zawsze daje ten sam wynik, ale dodanie lub usunięcie jednego elementu może wyraźnie przesunąć pozostałe. Jeśli obraz ma się nie zmieniać, użyj wskazówek albo przejdź na `fixed`, gdy już Ci się podoba.

## Kontenery

Wszystkie algorytmy automatyczne najpierw rozmieszczają wnętrze każdego [kontenera](../dsl/containers.md) (kontenery systemu, elementy grupy), tym samym algorytmem, a potem ustawiają kontener jak jeden prostokąt wśród sąsiadów. Linie między elementami z różnych kontenerów omijają prostokąty, które leżą po drodze.

W widoku `layered` kontener może biec w swoją stronę: `layout of` wymienia go i podaje jego kierunek, a kontenery w nim biegną tak samo, o ile nie mówią inaczej.

```
view pipeline {
  layout of build direction right     // build's steps in a row, the rest of the view top to bottom
}
```

Na płótnie zaznacz kontener i wybierz **Direction** w sekcji **Layout** jego właściwości. **Inherited** usuwa ten wiersz i podaje kierunek, w którym kontener wtedy biegnie: kierunek kontenera wokół niego, a jeśli go nie ma, widoku.

`layout of` przyjmuje tylko `direction`: algorytm i odstępy należą do widoku. `direction` w `subgraph` z Mermaid importuje się jako ten wiersz. W tych przypadkach daje ostrzeżenie:

- W widoku z innym algorytmem, bo czyta go tylko `layered`.
- Dla zakresu samego widoku. Jego dzieci są najwyższym poziomem widoku, więc ustaw `direction` widoku.
- Dla elementu, którego widok nie rysuje albo którego żadnego dziecka nie rysuje.

## Wskazówki nadal działają

Wiersze, które ustawiają prostokąt, działają w każdym układzie automatycznym, z jednym wyjątkiem:

| Wskazówka                   | W układach automatycznych                                                                  |
| --------------------------- | ------------------------------------------------------------------------------------------ |
| `pin a below b`             | Działa we wszystkich                                                                       |
| `order a b c`               | Działa we wszystkich                                                                       |
| `align a b`, bez osi        | Ustawia je w poprzek kierunku widoku. W `radial` i `force`, które go nie mają, w rzędzie   |
| `pin a at X, Y`             | Umieszcza prostokąt w tym punkcie                                                          |
| `pin a first`, `pin a last` | Działa tylko w `layered`, bo potrzebuje warstw. Inne pokazują ostrzeżenie przy tym wierszu |

Tam, gdzie rozmieszczenie algorytmu nie spełnia wskazówki, DiaDraw przesuwa potem elementy i na nowo prowadzi linie, których to dotyczy. `diadraw render` ostrzega o każdej wskazówce, której i tak nie dało się spełnić.

Punkt w `pin … at` liczy się od lewego górnego rogu kontenera elementu. Dlatego `pin shop.web at 40, 60` trzyma `web` w tym miejscu `shop`, gdziekolwiek układ umieści `shop`: zobacz [Przypięcia wewnątrz kontenera](../dsl/pins-inside-a-container.md).

Przeciągnięcie elementu na płótnie zapisuje `pin … at`. Z klawiszem Option lub Alt zapisuje jeden z pozostałych: zobacz [Przesuwanie elementów](moving.md).

## Nazwy, których DiaDraw nie zna

Błędna lub nieobsługiwana nazwa, na przykład `layout circular` lub `layout layred`, rysuje widok jako `layered` i pokazuje przy wierszu `layout` ostrzeżenie z listą znanych nazw. Nazwa zostaje w pliku, więc nic nie zginie, jeśli doda ją późniejsza wersja.
