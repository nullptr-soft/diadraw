# Przesuwanie elementów

Aby przesunąć prostokąt, przeciągnij go. Zostaje tam, gdzie go puścisz, w każdym widoku, niezależnie od jego układu. Puszczenie zapisuje w widoku jeden wiersz:

```
view main {
  include *
  pin db at 262, 246
}
```

Wiersz należy tylko do tego widoku, tak jak `size` czy `rotate`, więc ten sam element może leżeć w różnych widokach w różnych miejscach. Przeciągnij prostokąt jeszcze raz, a jego wiersz się zmieni.

To, co zapisuje przeciągnięcie, zależy od tego, co i dokąd przeciągasz:

| Przeciągasz                                              | Zapisuje się                                                                                |
| -------------------------------------------------------- | ------------------------------------------------------------------------------------------- |
| Prostokąt                                                | `pin … at`, tam gdzie go puścisz                                                            |
| Prostokąt, trzymając Option (Alt)                        | `order`, `align` lub `pin`, [względem sąsiadów](#ustawianie-względem-sąsiadów)              |
| Kilka zaznaczonych prostokątów                           | `pin … at` [dla każdego z nich](#zaznaczanie-i-przesuwanie-kilku-prostokątów)               |
| Prostokąt na inny prostokąt albo poza ten, w którym jest | Nic w widoku: prostokąt [zmienia kontener](#przenoszenie-prostokąta-do-kontenera) w `model` |

Podczas przeciągania etykieta nad prostokątem mówi, co zapisałoby się po puszczeniu, na przykład `at 262, 246`. Prostokąt przyciąga się też do linii sąsiednich prostokątów, a [prowadnice](alignment-guides.md) pokazują, z czym się wyrównuje.

W układzie automatycznym algorytm nadal rozmieszcza pozostałe prostokąty. Każdy, na który trafi przesunięty, zostaje odsunięty, a linie, które go dotykają, są prowadzone na nowo. Prostokąt z własnym `pin … at` nigdy nie jest odsuwany, więc dwa przypięte mogą na siebie zachodzić.

W kontenerze punkt liczy się od jego lewego górnego rogu:

```
view main {
  include *
  pin shop at 200, 100
  pin shop.web at 40, 60
}
```

Tutaj `web` leży 40 na prawo od lewego boku `shop` i 60 poniżej jego góry. Przesunięcie `shop` zabiera `web` ze sobą i zmienia tylko wiersz `shop`.

Także wewnątrz [obróconego kontenera](resize-and-rotate.md#obracanie-kontenera) prostokąt podąża za wskaźnikiem. Jego `pin` mówi, gdzie jest przed obrotem.

## Ustawianie względem sąsiadów

Przytrzymaj podczas przeciągania Option (Alt w systemach Windows i Linux), aby ustawić prostokąt względem innych. O wierszu decyduje miejsce, w którym wyląduje:

| Gdzie ląduje prostokąt                                                                                   | Jaki wiersz zapisuje                                                                     | Etykieta podczas przeciągania       |
| -------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------- | ----------------------------------- |
| W innym miejscu własnego rzędu                                                                           | `order` z prostokątami, które minął, i z tym, obok którego teraz leży                    | `order API, Cache, Orders, Web app` |
| Za wszystkimi prostokątami swojego kontenera, zgodnie z kierunkiem, w widoku `layered`                   | `pin db first` lub `pin db last`                                                         | `first layer`, `last layer`         |
| W jednej linii z innym prostokątem, z dokładnością do 14 pikseli, w swoim rzędzie i kontenerze           | `align api db`                                                                           | `align with layer of API`           |
| W jednej linii z innym prostokątem, z dokładnością do 14 pikseli, wzdłuż kierunku lub w innym kontenerze | `align api db horizontally` lub `vertically`                                             | `align with row of API`             |
| Gdziekolwiek indziej                                                                                     | `pin db right of api` albo `left of`, `above`, `below`, względem najbliższego prostokąta | `right of API`                      |

Przeciągnięcie `cache` z rzędu `api db web cache` między `api` i `db` zapisuje `order api cache db web`.

Upuszczenie `db` nad górnym rzędem widoku, który biegnie w dół, zapisuje `pin db first`. Późniejsze przeciągnięcie, które ustawia go inaczej, usuwa go z tego wiersza, a pozostałe wymienione w nim prostokąty zostają przypięte.

Gdy wiersz wybiera prostokąt po znaczniku (`pin tag "db" last`), przeciągnięcie zapisuje zamiast znacznika nazwy pozostałych.

Te wiersze zachowują sens, gdy układ się zmienia, więc pasują do diagramów, które wciąż rosną. Jeśli wiersz jest już spełniony, na przykład dwa prostokąty mają już wspólny rząd, prostokąt zostaje tam, gdzie umieścił go układ.

W [widoku `layout fixed`](fixed-views.md) upuszczenie zawsze zapisuje `pin … at`, z Option lub bez.

### Co liczy się jako rząd

- Rząd to pas, który prostokąt zajmował przed przeciągnięciem. W widoku, który biegnie w bok, jest to kolumna.
- Należą do niego te prostokąty, które układ rozmieszcza razem z nim: w tym samym kontenerze lub grupie i na tych samych torach.
- Układy radial i force nie mają rzędów, więc tam przeciągnięcie zapisuje `align` lub `pin`.

### Co przeciągnięcie `order` robi z innymi wierszami

Przeciągnięcie `order` zachowuje wiersze, które nadal są spełnione, i usuwa prostokąt z tych, które mówiły, gdzie był:

| Wiersz, który wymienia prostokąt                  | Po przeciągnięciu |
| ------------------------------------------------- | ----------------- |
| `pin` nad lub pod (obok, gdy widok biegnie w bok) | Zostaje           |
| `align` wzdłuż rzędu                              | Zostaje           |
| `align` w poprzek rzędu                           | Traci prostokąt   |
| `order` zapisany wcześniej                        | Traci prostokąt   |

Wiersz, w którym zostałaby tylko jedna nazwa, znika.

Prostokąt wraca do ostatniego z tych wierszy `order`, zamiast trafić do nowego, jeśli jego nowi sąsiedzi nadal stoją tam obok siebie. Przeciągnięcie `db` między `api` i `web` zmienia `order api web cache db` w `order api db web cache`.

Etykieta widoczna podczas przeciągania to sam ten wiersz, zanim trafi do innego.

### Gdy przesunięcie jest sprzeczne z innym wierszem

Każde inne przesunięcie, na które starszy `align`, `order` lub `pin` obok prostokąta nie pozwala, usuwa prostokąt z tego wiersza w tej samej zmianie. Przeciągnięcie `b` daleko poza pozostałe zmienia `order a b c` w `order a c`. Starszy wiersz, który nadal może być spełniony, zostaje bez zmian.

## Wybór warstwy z menu

W widoku [`layered`](layouts.md#layered) **Diagram › Layer** mówi, gdzie mają trafić zaznaczone prostokąty, bez przeciągania. To samo menu jest pod prawym przyciskiem na prostokącie, a w VS Code nazywa się **Layer…**.

| Polecenie                            | Jaki wiersz zapisuje    | Do czego służy                                                                         |
| ------------------------------------ | ----------------------- | -------------------------------------------------------------------------------------- |
| **First layer**                      | `pin a b first`         | Umieszcza prostokąty w pierwszym rzędzie lub pierwszej kolumnie ich kontenera          |
| **Last layer**                       | `pin a b last`          | Umieszcza je w ostatnim                                                                |
| **Same layer**                       | `align a b`             | Umieszcza dwa lub więcej prostokątów w jednym rzędzie lub jednej kolumnie              |
| **Every “db” in the first layer**, … | `pin tag "db" first`, … | To samo dla każdego prostokąta ze znacznikiem, który mają wspólny wszystkie zaznaczone |

- Znak wyboru pokazuje, co widok już mówi. Ponowne wybranie cofa to.
- Starszy wiersz, który mówi co innego, na przykład `pin … at` albo drugi koniec, traci te prostokąty w tej samej zmianie, a jedno Undo go przywraca.
- Gdy układ nie może tego zrobić przy wierszach, które zostają, polecenie mówi o tym i niczego nie zmienia.
- Prostokąty w różnych kontenerach nie mają wspólnej warstwy, więc **Same layer** jest dla nich wyłączone.

**Diagram › Let the layout place it** robi coś odwrotnego: usuwa zaznaczone prostokąty z każdego `pin`, `align` i `order` widoku, tak aby układ umieścił je tam, gdzie uzna za najlepsze. Działa w każdym układzie oprócz `fixed` i `sequence`. Prostokąty przypięte obok jednego z nich zostają obok niego.

## Zaznaczanie i przesuwanie kilku prostokątów

| Aby                                                             | Zrób to                                                                  |
| --------------------------------------------------------------- | ------------------------------------------------------------------------ |
| Zaznaczyć prostokąt                                             | Kliknij go                                                               |
| Dodać prostokąt lub linię do zaznaczenia albo je z niego usunąć | Kliknij z klawiszem Shift lub Command (Ctrl w systemach Windows i Linux) |
| Zaznaczyć obszar                                                | Naciśnij na pustej części płótna i przeciągnij ramkę zaznaczenia         |
| Dodać obszar do zaznaczenia                                     | Trzymaj Shift lub Command (Ctrl) podczas przeciągania ramki              |
| Zaznaczyć wszystko w widoku                                     | Command-A (Ctrl-A w systemach Windows i Linux), na płótnie               |
| Usunąć zaznaczenie                                              | Escape lub kliknięcie pustego płótna                                     |
| Zaznaczyć tylko jeden z kilku zaznaczonych prostokątów          | Kliknij go bez przeciągania                                              |

Ramka zaznacza wszystko, co leży w niej w całości, prostokąty i linie. Naciśnięcie wewnątrz kontenera zaznacza kontener, zamiast zaczynać ramkę, więc zacznij ją na zewnątrz albo zaznacz jego prostokąty kliknięciami z Shift.

Przeciągnij dowolny z zaznaczonych prostokątów, a przesuną się wszystkie. Obrys każdego pokazuje, gdzie wyląduje.

Puszczenie zapisuje wiersz `pin … at` dla każdego prostokąta jako jedną zmianę, więc jedno Undo przywraca wszystkie na miejsce. Prostokąt wewnątrz innego zaznaczonego jedzie razem z nim i nie potrzebuje wiersza:

```
view main {
  include *
  pin api at 262, 120
  pin db at 262, 246
}
```

- Kilka prostokątów zawsze ląduje tam, gdzie je puścisz: Option (Alt) nie ustawia ich względem sąsiadów.
- W widoku `layout fixed` linia, której oba końce się przesuwają, zachowuje kształt, bo jej punkty zgięcia przesuwają się razem z nią.
- Delete (lub Backspace) usuwa wszystko, co zaznaczone, z pliku. [**Remove from this view**](what-a-view-shows.md#usuwanie-kształtu-z-jednego-widoku) pomija to tylko w tym widoku.
- ⌘G (Ctrl+G w systemach Windows i Linux) [łączy je w grupę](grouping.md).

## Przenoszenie prostokąta do kontenera

Przeciągnij prostokąt nad inny i puść, gdy wskaźnik jest w jego środku: prostokąt do niego trafia. Ten drugi może już mieścić inne prostokąty albo jeszcze żadnego, a wtedy staje się kontenerem.

Przeciągnij prostokąt poza kontener, w którym jest narysowany, na puste płótno, a wyjdzie do kontenera wokół tamtego albo na najwyższy poziom. Ramka [grupy](grouping.md#przenoszenie-kształtu-do-grupy-i-z-grupy) działa tak samo.

Podczas przeciągania prostokąt, do którego trafiłby przeciągany, ma obrys, a etykieta mówi `into Shop` lub `out of Shop`. Gdy prostokąty są jeden w drugim, liczy się najmniejszy pod wskaźnikiem.

### Co zmienia się w tekście

Deklaracja przenosi się w tekście na koniec nowego kontenera. Razem z nią idą komentarz na końcu jej wiersza, komentarze tuż nad nią i to, co prostokąt zawiera. Wszystko, co go wymienia, używa odtąd nowego identyfikatora:

```diadraw example
model {
  shop = system "Shop" {
    db = database "Orders"
  }
  edge = system "Edge" {
    cdn = container "CDN"
    web = container "Web app"  // the storefront
  }
  edge.web -> shop.db "writes"
}
```

Tutaj `web` został przeciągnięty z `shop` do `edge`. `shop.web` stało się `edge.web` w linii, w `route` każdego widoku i w każdym innym odwołaniu. Undo cofa to.

Nazwa prostokąta może przesłonić inny element w linii zapisanej w nowym kontenerze: `web` oznaczało tam `web` z najwyższego poziomu. Ta linia wymienia wtedy tamten od najwyższego poziomu, jako `.web`.

### Gdzie trafia prostokąt

W nowym kontenerze prostokąt umieszcza układ, z Option (Alt) lub bez, więc żaden `pin` nie powstaje. To, co ustawiało go wcześniej, znika w każdym widoku, który rysował prostokąt tam, gdzie był:

- jego własny `pin`; w widoku `layout fixed` rozmiar, który miał `pin`, zostaje jako `size`
- `pin` między nim, lub czymś w nim, a prostokątem, który zostawił
- jego nazwa w `align` lub `order`
- w widoku `layout fixed` punkty zgięcia linii między tym, co jest w nim

Jego `size` i `rotate` zostają, podobnie jak przypięcia tego, co jest w nim, bo liczą się od jego własnego rogu. Aby ustawić go w kontenerze, przeciągnij go tam jeszcze raz.

Widok sekwencji zachowuje kolejność swoich linii życia. Widok `layout fixed`, w którym upuszczasz prostokąt, przypina go tam, gdzie go puścisz.

### Co niczego nie przyjmuje

| Puszczasz nad                                                                                                                | Co się dzieje                                     |
| ---------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------- |
| Osobą, decyzją, aktorem UML lub innym elementem, [który nie może zawierać innych](../dsl/what-can-contain-other-elements.md) | Prostokąt trafia do kontenera wokół tego elementu |
| Portem, tabelą lub jej wierszem, dodatkiem albo prostokątem narysowanym na krawędzi innego                                   | Nic do nich nie trafia                            |

Na ramce grupy prostokąt trafia [do tej grupy](grouping.md#przenoszenie-kształtu-do-grupy-i-z-grupy).

### Kiedy prostokąt zostaje w swoim kontenerze

| Przeciągasz                                                                                    | Co się dzieje                                                         |
| ---------------------------------------------------------------------------------------------- | --------------------------------------------------------------------- |
| Prostokąt do niego samego lub do prostokąta, który jest w nim                                  | Niemożliwe                                                            |
| Prostokąt do kontenera, w którym jest już prostokąt, nazwana linia lub scenariusz o tej nazwie | Odmowa: najpierw zmień jego identyfikator                             |
| Prostokąt ze scenariuszem, który wymienia jakiś widok                                          | Odmowa, bo tekstu nie da się zmienić w miejscu. Przenieś go w tekście |
| Port, wiersz tabeli, dodatek lub prostokąt narysowany na krawędzi innego                       | Tylko się przesuwa                                                    |
| Kilka zaznaczonych prostokątów                                                                 | Przesuwają się razem i zostają w swoich kontenerach                   |
| Dowolny prostokąt w widoku sekwencji                                                           | Nie zmienia kontenera                                                 |

Gdy przeniesienie jest niemożliwe, wiersz stanu mówi dlaczego.

## Zmiana kolejności w tekście

Tam, gdzie wskazówki widoku i linie zostawiają wybór, układ umieszcza kształty w kolejności, w jakiej deklaruje je tekst. To samo dotyczy wierszy tabeli, torów puli i portów po jednej stronie kształtu.

Aby zmienić tę kolejność, zaznacz jeden element i zrób jedno z tych:

- Wybierz **Move up** lub **Move down** w **Edit › Order** albo w menu płótna.
- Naciśnij Alt+↑ lub Alt+↓ (⌥↑ i ⌥↓ na Macu).

Wiersze elementu przechodzą przed wiersze poprzedniego albo za wiersze następnego, razem z komentarzami i wszystkim, co mieści jego `{ … }`:

```
model {
  // Takes the orders.
  api = container "API"
  db = database "Orders"
}
```

Po przesunięciu `db` w górę:

```
model {
  db = database "Orders"
  // Takes the orders.
  api = container "API"
}
```

Element mija najbliższy z tych, które ten widok rysuje obok niego: w tym samym kontenerze, grupie i torze, a w przypadku portu po tej samej stronie. Reszta tekstu zostaje na miejscu.

Wiersze samego widoku, takie jak `pin`, `align` i `order`, zostają i mówią, gdzie jest kształt, bez względu na kolejność. Tylko w widoku `fixed` mogą się z nią kłócić, bo kształty bez `pin` stoją tam w rzędzie w kolejności z tekstu. Wiersz sprzeczny z nową kolejnością jest wtedy usuwany.

Undo przywraca wszystko.

To, co widzisz, zależy od widoku:

| Gdzie             | Jak widać nową kolejność                                                                      |
| ----------------- | --------------------------------------------------------------------------------------------- |
| Widok `layered`   | Jako miejsce w warstwie, o ile nie dodaje to przecięć                                         |
| `tree`            | Jako kolejność korzeni. Dzieci idą w kolejności swoich linii                                  |
| `grid`            | Jako następną komórkę                                                                         |
| Widok `fixed`     | Po tym, który z dwóch zachodzących na siebie kształtów jest na wierzchu: późniejszy w tekście |
| Tabela, pula      | Jako kolejność wierszy i torów                                                                |
| Diagram sekwencji | Wcale, więc polecenia są wyłączone. Linie życia układają się według kroków                    |

Gdy kształt nadal jest rysowany tam, gdzie był, mówi o tym komunikat. Kolejność w tekście i tak się zmieniła, także dla innych widoków.

Atrybut tabeli może też trafić [do wiersza nad nim](er-diagrams.md#atrybuty-złożone).

## Przywracanie prostokąta na miejsce

Usuń z widoku jego wiersz `pin`, `align` lub `order`, a układ umieści go na nowo.
