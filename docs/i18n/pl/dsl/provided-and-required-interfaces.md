# Interfejsy udostępniane i wymagane

UML rysuje interfejs, który udostępnia element lub port, jako kulę (lizak) na linii od niego, a interfejs wymagany jako gniazdo (półokrąg). Tam, gdzie jeden element dostaje interfejs od drugiego, rysuje kulę w gnieździe. DiaDraw rysuje je na podstawie linii do `uml:interface`:

```
import "uml"

model {
  shop = component "Shop" {
    pay = port
  }
  billing = component "Billing" {
    api = port
  }
  ipayment = uml:interface "IPayment"
  billing.api -[uml:provides]-> ipayment   // a ball on Billing's port
  shop.pay -[uml:requires]-> ipayment      // a socket on Shop's port, round that ball
}
```

Aby tylko wymienić ich nazwy w prostokącie komponentu, użyj [`provided` i `required`](compartments-and-ends.md#interfejsy-komponentu). Aby rysować takie listy na podstawie linii, wybierz dla widoku [notację](#interfejsy-jako-listy).

## Co jest rysowane

| Linie, które kończą się na interfejsie | Jest rysowany jako |
| -------------------------------------- | ------------------ |
| Tylko linie `uml:provides`             | Kula               |
| Tylko linie `uml:requires`             | Gniazdo            |
| Jedne i drugie                         | Kula w gnieździe   |

Interfejs to w widoku jeden symbol, więc spotykają się przy nim wszyscy, którzy go udostępniają i którzy go wymagają, tak jak na wspólnym rysunku kuli i gniazda w UML. Obie linie są zwykłe, a linia wymagająca kończy się na gnieździe.

- Gniazdo otwiera się w stronę przeciwną do linii, która wymaga interfejsu.
- Linie, które dochodzą z jednej strony, mają wspólne gniazdo. Linie z innej strony mają tam własne.
- Nazwa pozostaje zwykłym tekstem pod symbolem, a gdy linia dochodzi od dołu, nad nim lub obok niego.
- Układy automatyczne prowadzą linię wymagającą od interfejsu. Kula w gnieździe wypada więc między elementem, który ją udostępnia, a tym, który jej wymaga.

### Nazwa, która jest też zapisana

Komponent może też [wymienić nazwę](compartments-and-ends.md#interfejsy-komponentu) interfejsu, z którym łączy go linia. To ten sam interfejs, więc jest rysowany raz:

```
import "uml"

model {
  shop = uml:component "Shop"
    provided "IOrders"    // drawn as the ball below
    provided "IAdmin"     // a row in Shop's box
  orders = uml:interface "IOrders"
  shop -[uml:provides]-> orders
}
```

| W widoku, który rysuje                     | Nazwa to               |
| ------------------------------------------ | ---------------------- |
| Interfejs i linię                          | Interfejs, bez wiersza |
| Linię jako wiersz (`uml:interfacelists`)   | Jeden wiersz           |
| Ani jedno, ani drugie, bo pomija interfejs | Wiersz                 |

- Linia z portu komponentu liczy się jako linia tego komponentu. Linia z innego komponentu w jego wnętrzu się nie liczy.
- `provided` odpowiada tylko liniom `uml:provides`, a `required` tylko liniom `uml:requires`.

#### Nazwy bez linii

| Nazwa na liście                                           | Co się dzieje                                                               |
| --------------------------------------------------------- | --------------------------------------------------------------------------- |
| Nie ma jej żaden interfejs                                | Jest tylko tekstem                                                          |
| Ma ją interfejs, a żadna linia tego rodzaju ich nie łączy | Ostrzeżenie, które pokazuje linię do zapisania                              |
| Ma ją kilka interfejsów                                   | Nie ma ostrzeżenia, gdy choć jeden z nich jest połączony linią tego rodzaju |

Lista w [importowanym pliku](models-in-several-files.md) jest porównywana z interfejsami, które ten plik ma lub importuje.

#### Zmiana nazwy interfejsu

Lista idzie za liniami swojego rodzaju: `provided` za `uml:provides`, `required` za `uml:requires`.

| Gdzie zmieniasz nazwę | Listy, które ją zawierają                                                                                  |
| --------------------- | ---------------------------------------------------------------------------------------------------------- |
| W aplikacji           | Zmieniają się też listy komponentów, które łączy z nim taka linia. Jedno cofnięcie przywraca nazwę i listy |
| W tekście             | Zmień je samodzielnie: żadne ostrzeżenie nie znajdzie nazwy, której nie ma już żaden interfejs             |

Lista w importowanym pliku zostaje bez zmian, gdy nazwę zmienia interfejs z pliku, który go importuje. Zmień ją w tamtym pliku.

### Interfejs rysowany jako prostokąt

Interfejs z atrybutami lub operacjami jest zamiast tego prostokątem, który je zawiera. Interfejs z innym `shape` jest rysowany jako ten kształt. Linie do jednego i drugiego są rysowane tak, jak UML rysuje je do prostokąta:

| Linia                | Jak jest rysowana                          |
| -------------------- | ------------------------------------------ |
| Linia udostępniająca | Realizacja: kreskowana, z pustym trójkątem |
| Linia wymagająca     | Zależność: kreskowana, z otwartym grotem   |

### Zmiana wyglądu

Te wyglądy są ważniejsze od rodzajów linii z biblioteki uml, a mniej ważne niż klucze zadeklarowanego rodzaju i bloki stylu. Dlatego `kind uses = uml:requires { dashed true }`, `style relationship uml:requires { … }` i własny blok linii nadal je zmieniają.

### Linia, która kończy się gdzie indziej

Linia `uml:provides` lub `uml:requires`, która kończy się na czymś innym niż interfejs, daje ostrzeżenie: nie ma kuli ani gniazda, na którym mogłaby się skończyć. Interfejs to rodzaj z biblioteki lub rodzaj na nim zadeklarowany, a linia nim nie jest.

### W pliku SVG

Kula należy do interfejsu, tak samo jak samodzielne gniazdo. Gniazdo wokół kuli należy do linii wymagającej (klasa `dd-socket`, w grupie linii), więc jego kliknięcie wybiera linię.

## Interfejsy jako listy

UML rysuje też interfejsy komponentu jako dwie listy w jego prostokącie. `notation uml:interfacelists` rysuje tak widok, na podstawie tych samych linii:

```
import "uml"

model {
  shop = uml:component "Shop"
  billing = uml:component "Billing"
  ipayment = uml:interface "IPayment"
  billing -[uml:provides]-> ipayment
  shop -[uml:requires]-> ipayment
}

view lists {
  include *
  notation uml:interfacelists   // Billing lists IPayment as provided, Shop as required
}
```

Interfejs i jego linie nie są rysowane. Każdy komponent ma wiersz z nazwą interfejsu, pod nagłówkiem „provided interfaces” lub „required interfaces”. Nazwy [zapisane w komponencie](compartments-and-ends.md#interfejsy-komponentu) idą pierwsze, a każda nazwa pojawia się raz.

### Interfejs, który nadal jest rysowany

Interfejs zachowuje kulę lub gniazdo, ze wszystkimi liniami, gdy wiersz by coś pominął:

| Co                  | Zachowuje kulę lub gniazdo, gdy                                                                                                                                                                          |
| ------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Interfejs           | Ma atrybuty, operacje, klasyfikator, znacznik lub własny blok stylu albo odnosi się do niego notatka, ramka lub strzałka w widoku                                                                        |
| Gdzie leży          | Leży w pakiecie lub grupie w widoku, w której nie ma żadnego wymieniającego go komponentu                                                                                                                |
| Co łączą jego linie | Udostępnia go lub wymaga coś innego niż `uml:component` (lub rodzaj na nim zbudowany), na przykład port lub klasa, albo kończy się na nim lub zaczyna inna linia                                         |
| Linia do niego      | Linia ma etykietę, klasyfikator, znacznik, styl, klauzulę końca lub przyłączoną notatkę, jest rysowana jako łącznik albo zastępuje linię czegoś, co leży wewnątrz komponentu, a czego widok nie pokazuje |
| Komponent           | Zawiera inne elementy i jest rysowany w kształcie, w którym [nie ma miejsca na listy](compartments-and-ends.md#z-dziećmi-w-widoku), na przykład `frame`                                                  |

Interfejs, na którym nie kończy się żadna linia, jest rysowany jako kula, jak w każdym widoku.

### Praca w takim widoku

- Wskazówka, która wymienia interfejs z listy (`pin ipayment at 200, 0`), nie ma czego ustawiać. Zostaje w tekście na czas, gdy notacja zniknie.
- **Add provided interface** i **Add required interface** przy komponencie dodają wiersz. Nowy interfejs pojawia się we właściwościach, aby można było nadać mu nazwę.
- Eksport do draw.io zapisuje widok z kulami i gniazdami i informuje o tym w komunikacie.

## Na płótnie

| Linia narysowana między interfejsem a                                                                       | Jest zapisywana jako                 |
| ----------------------------------------------------------------------------------------------------------- | ------------------------------------ |
| Portem albo klasą, komponentem, częścią, węzłem, urządzeniem, środowiskiem wykonawczym lub artefaktem z uml | `-[uml:provides]->` od tego elementu |
| Czymkolwiek innym                                                                                           | Zwykła linia                         |

**Diagram ▸ Add provided interface** i **Add required interface** zapisują interfejs i jego linię, a **Switch interface** przełącza linię między tymi dwoma rodzajami. W VS Code to polecenia **DiaDraw: Add Provided Interface**, **DiaDraw: Add Required Interface** i **DiaDraw: Switch Provided / Required**.

### Upuszczanie jednego interfejsu na drugi

Interfejs rysowany jako kula lub gniazdo, przeciągnięty na inny, łączy się z nim w jednej zmianie:

1. Linie, które udostępniają przeciągany interfejs lub go wymagają, przechodzą do drugiego. Dotyczy to też linii zadeklarowanego rodzaju, takiego jak `kind uses = uml:requires`.
2. Komponent, który wymienia też nazwę przeciąganego interfejsu, wymienia zamiast niej nazwę drugiego.
3. Linia, która słowo w słowo powtarza linię już tam istniejącą, nie ma nazwy i nic do niej nie przyłączono, znika.
4. Przeciągany interfejs też znika, chyba że coś nadal go wymienia albo mówi on więcej niż jego nazwa.

Zostaje na przykład wtedy, gdy ma opis, znaczniki, blok stylu, notatkę lub wskazówkę obok, linię innego rodzaju albo gdy inny widok dołącza go z nazwy.

- Przeciąganiem nie da się ich już rozdzielić.
- Dwa interfejsy, które widok rysuje jako kule (oba tylko udostępniane) lub jako gniazda (oba tylko wymagane), nie łączą się, bo niczego by to nie połączyło. Upuszczenie po prostu przesuwa interfejs.
- Kilka elementów może nadal udostępniać jeden interfejs lub go wymagać, gdy zapiszesz to w tekście albo przeciągniesz koniec linii.

## draw.io

### Co odczytuje import

Import z draw.io odczytuje kulę (`lollipop`), gniazdo (`requiredInterface`) i kulę w gnieździe (`providedRequiredInterface`) z draw.io jako `uml:interface`.

| Na drugim końcu zwykłej linii od elementu | Linia jest odczytywana jako                                                                                                                       |
| ----------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------- |
| Kula                                      | `uml:provides`                                                                                                                                    |
| Gniazdo                                   | `uml:requires`                                                                                                                                    |
| Kula w gnieździe                          | `uml:provides` od strony kuli, a `uml:requires` od strony gniazda lub na wprost, zależnie od tego, jak obracają je `direction` i odbicia kształtu |

Linia z grotami, kreskowana lub ze słowem «keyword» mówi, czym jest, właśnie przez nie. W obu przypadkach linia biegnie od elementu. Samo gniazdo, narysowane w połowie prostokąta wokół kuli, do której należy, jest przypinane jako cały ten prostokąt.

Znak może też należeć do samej linii: gniazdo (`halfCircle`) lub pusta kula (`oval`) na jej końcu:

| Linia kończy się na                            | Jak odczytywany jest znak                                                                                             |
| ---------------------------------------------- | --------------------------------------------------------------------------------------------------------------------- |
| Interfejsie                                    | `uml:requires` lub `uml:provides`. Przy kształcie kuli lub gniazda znak mówi tylko to i nie zostaje w wyglądzie linii |
| Czymkolwiek innym, na przykład zwykłej elipsie | Nijak: znak pozostaje wyglądem linii                                                                                  |

Na stronie UML z komponentem mały okrąg (najwyżej 20 × 20) może być interfejsem narysowanym ręcznie, tak jak rysują go szablony komponentów z draw.io. Jest nim, gdy kończy się na nim linia z takim znakiem albo gdy ma kolor i kończy się na nim zwykła ciągła linia.

Taki okrąg to też `uml:interface`, a zwykła linia do niego to `uml:provides`.

### Co zapisuje eksport

| Interfejs rysowany jako | Wraca jako                  |
| ----------------------- | --------------------------- |
| Kula                    | `lollipop`, bez patyczka    |
| Gniazdo                 | `requiredInterface`         |
| Kula w gnieździe        | `providedRequiredInterface` |

Gniazdo i kula w gnieździe są obracane w stronę, którą podaje większość ich linii, bo gniazda w draw.io otwierają się tylko w jedną stronę.

Linie interfejsu są zwykłe, z wyjątkiem linii, której sam kształt nie pozwoliłby odczytać z powrotem jako jej rodzaju: ze słowem «keyword» albo do kuli w gnieździe od strony odczytywanej jako drugi rodzaj. Taka linia kończy się gniazdem (`halfCircle`) lub pustą kulą (`oval`) z draw.io, które to mówią.

Interfejs odczytany z ręcznie narysowanego okręgu, z zachowanymi właściwościami draw.io, wraca jako ten okrąg, a jego linie z końcami, które rysują tam kulę i gniazdo.

## Mermaid i PlantUML

| W pliku Mermaid lub PlantUML                                       | Czym się staje                      |
| ------------------------------------------------------------------ | ----------------------------------- |
| Lizak klasy: `Pay ()-- Shop` lub `Shop --() Pay`                   | Interfejsem, który klasa udostępnia |
| Półokrąg PlantUML przy klasie: `Pay ))-- Shop` lub `Shop --(( Pay` | Interfejsem, którego klasa wymaga   |

PlantUML rysuje każdy lizak jako osobny symbol. Tutaj jedna nazwa to jeden interfejs, a klasa zadeklarowana jako `interface`, którą wymienia lizak, jest właśnie tym interfejsem.

Na diagramie komponentów PlantUML interfejs to `() Pay` lub `interface Pay`, rysowane tak samo. Linia między elementem a interfejsem jest odczytywana tak:

| Linia                                                   | Czym się staje               |
| ------------------------------------------------------- | ---------------------------- |
| Zwykła                                                  | Element udostępnia interfejs |
| Kończy się gniazdem przy interfejsie, `[Shop] -( Pay`   | Element go wymaga            |
| Kreskowane użycie w stronę interfejsu, `[Shop] ..> Pay` | Element go wymaga            |

Linia biegnie od elementu, a komponent `[Shop]` jest wtedy `uml:component`. Gniazdo na każdej innej linii lub na linii z licznościami jest zgłaszane i pomijane.
