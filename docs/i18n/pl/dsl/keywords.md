# Słowa kluczowe

Wszystkie słowa, którym DSL nadaje znaczenie, co robią i który rozdział je objaśnia. Reszta dokumentu to nazwy: identyfikatory, które wybierasz, oraz nazwy określone przez DSL i jego biblioteki, takie jak rodzaje (`container`, `port`, `uml:class`), algorytmy układu, klucze stylu i ich wartości oraz motywy. Do tego dochodzą ciągi w cudzysłowie i liczby.

Słowa kluczowe zależą od kontekstu: słowo jest słowem kluczowym tam, gdzie gramatyka go oczekuje, a gdzie indziej zwykłą nazwą, więc `layout = container "Layout"` jest poprawne (zobacz [Kontekstowe słowa kluczowe](syntax.md#kontekstowe-słowa-kluczowe)).

Na liście nazw każde słowo jest nazwą, z wyjątkiem słowa, które ją kończy, i słowa `tag` tam, gdzie lista wybiera elementy (`include`, `exclude`, `align` oraz `pin … first` lub `last`): zobacz [Co kończy się ze swoim wierszem](line-ends.md).

## Instrukcje najwyższego poziomu

Każde z tych słów zaczyna instrukcję na najwyższym poziomie, chyba że jego wiersz tabeli mówi, gdzie stoi.

| Słowo kluczowe | Co robi                                                                                                                                                                                              |
| -------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `import`       | wprowadza [bibliotekę](library-element-kinds.md) (`import "uml"`) albo [inny plik `.draw`](models-in-several-files.md) (`import "people.draw"`)                                                      |
| `as`           | w `import`: [alias, z którym pisze się rodzaje biblioteki](library-element-kinds.md) (`import "flowchart" as fc`, a potem `fc:decision`)                                                             |
| `model`        | blok, który deklaruje elementy, linie, grupy i scenariusze; może mieć tytuł i `description` ([Semantyka](semantics.md))                                                                              |
| `view`         | [obraz modelu](views-and-scenarios.md#widoki-i-selektory): co obejmuje, jego układ i wskazówki                                                                                                       |
| `style`        | [blok kluczy wyglądu](styles-and-themes.md) dla elementów lub linii, które wybiera jego selektor; także w bloku motywu                                                                               |
| `theme`        | wybiera motyw (`theme dark`), na najwyższym poziomie lub w widoku, albo z blokiem deklaruje [własny motyw](your-own-themes.md)                                                                       |
| `extends`      | w deklaracji `theme`: [motyw, od którego zaczyna deklarowany motyw](your-own-themes.md#co-rozszerza) (`theme brand extends dark { … }`)                                                              |
| `kind`         | deklaruje [własny rodzaj elementu](your-own-kinds.md), z podstawą lub bez (`kind phase = process { … }`)                                                                                             |
| `compartment`  | w bloku `kind`: deklaruje [przegródkę](compartments-and-ends.md#przegródki-twoich-własnych-rodzajów), którą rysują elementy rodzaju, z tytułem i opcjami; jej nazwa staje się słowem dla jej wierszy |

## W modelu

Każde z tych słów to klauzula po deklaracji, chyba że jego wiersz tabeli mówi, gdzie stoi.

| Słowo kluczowe | Co robi                                                                                                                                                              |
| -------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `classifier`   | [krótki wiersz obok etykiety](README.md#klasyfikatory): czym element jest albo z czego jest zbudowany; można powtarzać                                               |
| `tag`          | dowolny znacznik, który wybierają [reguły stylu](styles-and-themes.md) i [selektory](views-and-scenarios.md#widoki-i-selektory); można powtarzać; także w selektorze |
| `description`  | dłuższy tekst o elemencie lub modelu; także po `model`. `description` linii jest pomijane, z ostrzeżeniem ([Semantyka](semantics.md))                                |
| `prop`         | [właściwość](libraries-and-facts.md), nazwa i wartość w cudzysłowie (`prop "owner" "team-a"`); można powtarzać                                                       |
| `group`        | w modelu: [nazwana grupa elementów](containers.md#rodzic-i-dziecko-a-przynależność) (`group "Build" { … }`); w scenariuszu [zwykła ramka](scenarios.md#ramki)        |
| `in`           | [grupy, do których należy element lub linia](belonging-to-groups.md), oprócz elementu nadrzędnego (`in build test`)                                                  |
| `on`           | [element lub linia, do których ten element jest przyłączony](attached-elements.md#on) (zdarzenie brzegowe na swoim zadaniu)                                          |
| `scenario`     | po `name =`: deklaruje [scenariusz](scenarios.md), czyli kroki, które rysuje widok sekwencji (`login = scenario "Log in" { … }`)                                     |

[Wiersze przegródek](compartments-and-ends.md) elementu zaczynają się od nazwy przegródki (`attribute`, `method`, `slot`, …), a [fakty](kind-facts.md) rodzaju z biblioteki od nazwy faktu. To słowa rodzaju, nie języka DSL.

[`port`](ports-and-groups.md) to rodzaj (`http = port` wewnątrz właściciela), a nie słowo kluczowe, a `north`, `south`, `east` i `west` to wartości klucza stylu `side`.

### Słowa kluczowe końca linii

Stoją po `source` lub `target`, w wierszu tego słowa, czyli w wierszu deklaracji linii albo w wierszu pod nią. Wszystkie objaśniają [Końce relacji](relationship-ends.md).

| Słowo kluczowe | Co mówi o tym końcu                                                           |
| -------------- | ----------------------------------------------------------------------------- |
| `source`       | zaczyna fakty o pierwszym końcu linii i nazwę jego roli                       |
| `target`       | to samo dla drugiego końca                                                    |
| `multiplicity` | ile, w cudzysłowie (`multiplicity "0..*"`)                                    |
| `navigable`    | drugi koniec sięga do tego (otwarty grot)                                     |
| `not`          | przed `navigable`: nie sięga (krzyżyk)                                        |
| `composite`    | ten koniec to całość i jest właścicielem części (wypełniony romb)             |
| `shared`       | ten koniec zawiera drugi, który istnieje samodzielnie (pusty romb)            |
| `owned`        | właścicielem końca jest element przy drugim końcu (kropka)                    |
| `qualifier`    | klucz w cudzysłowie, który wybiera element przy drugim końcu; można powtarzać |

`relationship` oznacza każdą linię w selektorze stylu (`style relationship { … }`), a [rodzaje linii](relationship-kinds.md) z biblioteki pisze się między `-[` a `]->` (`a -[uml:realizes]-> b`).

## Instrukcje widoku

Każde z tych słów zaczyna instrukcję w bloku widoku, chyba że jego wiersz tabeli mówi, po czym stoi. Układ i wskazówki, czyli wiersze od `layout` do `order`, objaśnia [Semantyka](semantics.md).

| Słowo kluczowe | Co robi                                                                                                                                                                                                    |
| -------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `of`           | po `view`: [element lub scenariusz, do którego widok jest ograniczony](views-and-scenarios.md#widoki-i-selektory); w `layout of`, `left of`, `right of`                                                    |
| `include`      | [elementy do narysowania](views-and-scenarios.md#widoki-i-selektory): nazwy, `*`, `**` albo rodzaj i `tag`                                                                                                 |
| `exclude`      | [elementy do pominięcia](views-and-scenarios.md#co-usuwa-exclude), wybierane tak samo                                                                                                                      |
| `layout`       | algorytm: `layered` (domyślny), `tree`, `grid`, `radial`, `force`, `fixed` lub `sequence`                                                                                                                  |
| `direction`    | po `layout` lub `layout of`: w którą stronę biegnie układ, `right`, `left`, `down` lub `up`                                                                                                                |
| `spacing`      | po `layout`: odstęp między prostokątami                                                                                                                                                                    |
| `pin`          | umieszcza element obok innego (`pin a below b`), w punkcie (`pin a at 10, 20`) albo w pierwszej lub ostatniej warstwie (`pin a b first`, `pin tag "db" last`); zobacz też [Diagramy swobodne](freeform.md) |
| `at`           | po `pin`, `box` lub dekoracji: pozycja `x, y`; także `time … at` w scenariuszu                                                                                                                             |
| `size`         | szerokość i wysokość elementu w tym widoku (`size a 200, 80`); w wierszu przypięcia lub dekoracji ich własny rozmiar                                                                                       |
| `rotate`       | obraca element, w stopniach zgodnie z ruchem wskazówek zegara                                                                                                                                              |
| `route`        | zgięcia linii (`via`) oraz miejsca, w których wychodzi z prostokątów i do nich wchodzi (`from`, `to`); zobacz też [Trasy](routes.md)                                                                       |
| `via`          | po `route`: zgięcia                                                                                                                                                                                        |
| `from`, `to`   | po `route`: miejsca, w których linia wychodzi z prostokątów i do nich wchodzi; także `duration … from … to` w scenariuszu                                                                                  |
| `align`        | ustawia elementy, albo to, co wybiera `tag "db"`, w jednej warstwie, w poprzek przepływu (bez osi), albo w jednej linii, `horizontally` lub `vertically`                                                   |
| `order`        | kolejność elementów w rzędzie lub warstwie; w widoku sekwencji kolejność linii życia                                                                                                                       |
| `connector`    | rysuje linię jako [parę podpisanych łączników](connectors.md) albo z łącznikiem do innej strony na jednym końcu                                                                                            |
| `notation`     | rysuje widok w [notacji biblioteki](notations.md) (`notation er:chen`)                                                                                                                                     |
| `autonumber`   | w widoku scenariusza: [numeruje komunikaty](scenarios.md#numerowanie-komunikatów)                                                                                                                          |
| `note`         | [notatka w widoku](decorations-and-connectors.md), obok elementu lub w punkcie; w scenariuszu notatka nad liniami życia                                                                                    |
| `text`         | [wolny tekst](decorations-and-connectors.md) w widoku                                                                                                                                                      |
| `box`          | [ramka narysowana wokół elementów z `around`](decorations-and-connectors.md) albo w punkcie                                                                                                                |
| `around`       | po `box`: [elementy, które otacza](decorations-and-connectors.md)                                                                                                                                          |
| `legend`       | [objaśnienie tego, co rysuje widok](decorations-and-connectors.md#legenda)                                                                                                                                 |

Słowa miejsca i kierunku, po `pin`, dekoracji lub `direction`:

| Słowo kluczowe               | Znaczenie                                                                      |
| ---------------------------- | ------------------------------------------------------------------------------ |
| `below`, `above`             | pod elementem podanym po tym słowie albo nad nim                               |
| `left`, `right`              | z `of`: obok niego (`left of b`); po `direction`: w którą stronę biegnie układ |
| `up`, `down`                 | po `direction`: w którą stronę biegnie układ                                   |
| `horizontally`, `vertically` | po `align`: oś                                                                 |
| `first`, `last`              | na końcu wiersza `pin`: pierwsza lub ostatnia warstwa, w widoku `layered`      |

W selektorze `*` oznacza każdy element w zakresie, a `**` dodaje obrys elementu, do którego widok jest ograniczony, i [jego sąsiadów](views-and-scenarios.md#zakres-i-jego-sąsiedzi).

## W scenariuszu

Każdy krok stoi w osobnym wierszu w bloku scenariusza. Wszystkie opisują [Scenariusze](scenarios.md).

| Słowo kluczowe                                                                                                    | Co robi                                                                                    |
| ----------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------ |
| `activate`, `deactivate`                                                                                          | zaczyna lub kończy pasek aktywacji uczestnika                                              |
| `new`                                                                                                             | po strzałce komunikatu: komunikat tworzy swój cel                                          |
| `destroy`                                                                                                         | kończy linię życia uczestnika krzyżykiem                                                   |
| `lost`, `found`                                                                                                   | koniec komunikatu, który jest poza diagramem (komunikat utracony lub znaleziony)           |
| `note … over`, `note … left of`, `right of`                                                                       | notatka nad liniami życia albo obok jednej z nich                                          |
| `over`                                                                                                            | po notatce, `ref`, `continuation`, `invariant` lub `coregion`: linie życia, które obejmuje |
| `divider`                                                                                                         | pozioma linia przez cały diagram, z opcjonalną etykietą                                    |
| `delay`                                                                                                           | przerwa, która oznacza upływ czasu                                                         |
| `ref`                                                                                                             | ramka, która odsyła do innej interakcji                                                    |
| `continuation`                                                                                                    | kontynuacja nad liniami życia                                                              |
| `invariant`                                                                                                       | niezmiennik stanu na jednej linii życia                                                    |
| `coregion`                                                                                                        | komunikaty na jednej linii życia, które mogą przyjść w dowolnej kolejności                 |
| `time … at`                                                                                                       | ograniczenie czasu przy komunikacie                                                        |
| `duration … from … to`                                                                                            | ograniczenie czasu trwania między dwoma komunikatami                                       |
| `before`                                                                                                          | jeden komunikat przychodzi przed drugim (`m1 before m2`)                                   |
| `alt`, `opt`, `loop`, `par`, `critical`, `break`, `group`, `seq`, `strict`, `neg`, `assert`, `ignore`, `consider` | fragmenty złożone (ramki) wokół kroków                                                     |
| `else`                                                                                                            | następna część ramki (`alt`, `par`, …)                                                     |

Komunikat nie może się nazywać jak słowo, które zaczyna krok.

## Usunięte zapisy

Te usunięte słowa kluczowe i klauzule są czytane tylko ze względu na błąd, który pokazuje, co napisać zamiast nich. Inne dawne zapisy, na przykład `note over a b "text"`, mają własne błędy, wymienione w rozdziałach. Dawne klucze właściwości opisuje strona [Usunięte klucze właściwości](removed-property-keys.md).

| Usunięte                                                                               | Napisz zamiast tego                                                                                                                                          |
| -------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `use "uml" as u`                                                                       | [`import "uml" as u`](library-element-kinds.md)                                                                                                              |
| `shape …` lub `style "…"` w deklaracji, `style "…"` w dekoracji albo w strzałce widoku | [blok `style`](styles-and-themes.md), który podaje nazwę lub znacznik elementu, linii albo dekoracji; `shape` pozostaje kluczem rodzaju `kind` i bloku stylu |
| `node phase { … }` w motywie                                                           | `style phase { … }` w [bloku motywu](your-own-themes.md#usunięte-zapisy) (`node default` to `style *`)                                                       |
| `edge`, `edgeText` w motywie                                                           | [`style relationship { stroke … }`](your-own-themes.md#usunięte-zapisy) i jego `fontColor`                                                                   |
| `port http north` w elemencie                                                          | [`http = port`](ports-and-groups.md#usunięta-klauzula) w elemencie oraz `style a.http { side north }`                                                        |

## Wartości

`true` i `false` to wartości klucza stylu lub faktu, który jest włączony albo wyłączony (`style * { kindText false }`). Pozostałe wartości (kolory, liczby, nazwy kształtów i układów) są wymienione przy kluczach, do których należą, na stronie [Style i motywy](styles-and-themes.md).
