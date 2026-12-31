# Co rysuje tylko notacja

Większość kluczy [notacji](notations.md) zmienia wygląd rodzaju. Siedem ma tylko notacja. Sześć z nich zmienia to, które prostokąty i linie rysuje widok albo gdzie je rysuje, a `participation` zmienia to, co pokazuje jeden koniec linii:

| Klucz                 | Widok rysuje                                                        |
| --------------------- | ------------------------------------------------------------------- |
| `attached: true`      | Element poza jego rodzicem, połączony z nim linią                   |
| `node`                | Linię jako prostokąt między jej końcami                             |
| `participation: true` | Podwójną linię lub parę `(min,max)` na jednym końcu linii           |
| `nest: true`          | Źródło linii wewnątrz jej celu, bez linii                           |
| `hidden: true`        | Nic zamiast elementu, a jego dzieci w jego rodzicu                  |
| `keyArea`             | Wiersze tabeli, które podają pewien fakt, jako pierwsze, nad linią  |
| `listed: true`        | Element jako wiersze w elementach, od których biegną do niego linie |

Trzy trafiają do wpisu notacji dla rodzaju relacji: `node`, `nest` i `participation`. Pozostałe cztery trafiają do jej wpisu dla rodzaju.

Własny rysunek biblioteki pokazuje model tak, jak go zapisano. Dlatego `lib build` zgłasza taki klucz jako błąd przy samym rodzaju lub rodzaju relacji:

```text
team-model: error: kinds.attribute.attached: `attached` is a notation's drawing: set it under notations.<name>.kinds.attribute
```

## Owale i romby Chena

Część `chen` z biblioteki `er`:

```json
"chen": {
  "kinds": {
    "attribute": { "base": "ellipse", "attached": true },
    "relationship": { "base": "rhombus" }
  },
  "relationships": {
    "relates": { "node": "relationship" },
    "participates": { "participation": true }
  }
}
```

```diadraw example
import "er"

model {
  student = er:entity "Student" {
    id = er:attribute "id" key true
  }
  course = er:entity "Course"
  enrolment = er:relationship "enrols"
  student -[er:participates]-> enrolment
    target multiplicity "1..*"
  course -[er:participates]-> enrolment
    target multiplicity "0..*"
  student -[er:relates]-> course "tutors"
    source multiplicity "1"
    target multiplicity "0..*"
}

view chen {
  include *
  notation er:chen
}
```

### Element połączony z rodzicem

Z `attached` element tego rodzaju jest rysowany poza swoim rodzicem i połączony z nim zwykłą linią. Dziecko tego elementu, którego rodzaj też jest tak dołączany, jest rysowane obok niego i z nim połączone. Element bez rodzica jest rysowany jak zwykle.

### Linia rysowana jako węzeł

`node` podaje rodzaj z biblioteki. Linia jest rysowana jako element tego rodzaju między swoimi końcami, tak jak notacja rysuje ten rodzaj, z linią od niego do każdego końca:

| Co ma linia                                         | Gdzie rysuje to widok                               |
| --------------------------------------------------- | --------------------------------------------------- |
| Jej etykieta i klasyfikatory                        | Na węźle: etykieta jest jego nazwą, pismem etykiety |
| Jej fakty                                           | Na węźle i na obu liniach                           |
| Liczność i rola końca                               | Na linii do tego końca                              |
| Linia, która się od niej zaczyna lub na niej kończy | Przy węźle                                          |
| Element `on` niej                                   | Na linii do jej źródła                              |
| Blok stylu, który podaje jej nazwę                  | Na obu liniach                                      |

Dlatego romb linii identyfikującej jest podwójny, bo tak `relationship` z notacji Chena rysuje `identifying`. Węzeł trafia do rodzica, którego końce mają wspólnego, jeśli taki jest. Linia, która na jednym z końców ma inną linię, zostaje linią.

`node`, który nie podaje rodzaju z biblioteki, `lib build` zgłasza jako błąd, który wymienia rodzaje. Wygląd węzła zapisuje się we wpisie notacji dla tego rodzaju.

### Udział

Z `participation` linia pokazuje, jak często jej element bierze udział, na końcu, który podaje [`participationEnd`](relationships.md#co-odczytuje-notacja) rodzaju relacji:

| Liczność na tym końcu          | Jest rysowana jako                    |
| ------------------------------ | ------------------------------------- |
| `1..*`                         | Podwójna linia                        |
| `0..*`, `*` albo żadna         | Zwykła linia                          |
| Każda inna, na przykład `0..1` | Para `(min,max)`, na przykład `(0,1)` |

## Podtypy Barkera

```json
"barker": {
  "kinds": { "category": { "hidden": true } },
  "relationships": { "subtype": { "nest": true } }
}
```

```diadraw example
import "er"

model {
  vehicle = er:entity "Vehicle"
  car = er:entity "Car"
  truck = er:entity "Truck"
  byType = er:category "type"
  car -[er:subtype]-> vehicle in byType
  truck -[er:subtype]-> vehicle in byType
}

view barker {
  include *
  notation er:barker
}
```

### Źródło rysowane wewnątrz celu

Z `nest` źródło linii jest rysowane wewnątrz jej celu, a linia nie jest rysowana. Linia zostaje linią w tych przypadkach:

| Linia                                                | Czyli                                                                                                                                        |
| ---------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------- |
| Pokazuje coś własnego                                | Etykietę, klasyfikator, znacznik, styl, klauzulę końca, blok stylu, który podaje jej nazwę, element `on` niej albo linię do niej lub od niej |
| Nie ma jednego prostokąta, do którego mogłaby trafić | Jej końce mają różnych rodziców, jej cel ma dzieci lub leży wewnątrz jej źródła albo jej źródło ma dwie takie linie                          |
| Leży w cyklu                                         | Takie linie prowadzą od jej źródła z powrotem do niego                                                                                       |
| Ma linię na jednym z końców                          | Zaczyna się od linii lub kończy na linii                                                                                                     |
| Należy do ukrytego zbioru, którego coś potrzebuje    | Zbiór ma element `on` nim lub w nim, linię do niego lub od niego albo inna z jego linii nadal jest rysowana                                  |

W `er:barker` nadtyp z atrybutami ma dzieci: zachowuje swoją tabelę, a jego podtypy zachowują linie.

Zbiór to element, który linie podają w `in`, na przykład zbiór kategorii ([Zbiory kategorii i łuki wykluczające](../dsl/category-sets-and-exclusive-arcs.md)). Ukryty zbiór, którego choć jedna linia nadal jest rysowana, jest rysowany ze wszystkimi liniami, więc żaden z jego podtypów nie jest pokazany poza nim.

Zbiór, którego notacja nie ukrywa, nadal jest rysowany, a jego linie są zagnieżdżane pojedynczo.

### Rodzaj, który nie jest rysowany

Z `hidden` element tego rodzaju nie jest rysowany, a jego dzieci trafiają do jego rodzica.

Jest rysowany jak zwykle, gdy potrzebuje go coś, co rysuje widok: linia lub łącznik, który się na nim kończy lub należy do niego, albo element, który jest w nim lub `on` nim. Dzięki temu nic, co pokazuje widok, nie ginie.

## Obszar klucza w IDEF1X

```json
"idef1x": {
  "kinds": { "entity": { "keyArea": "key" } }
}
```

```diadraw example
import "er"

model {
  purchase = er:entity "Order" {
    placed = er:attribute "placed"
    number = er:attribute "number" key true
    total = er:attribute "total"
  }
}

view idef1x {
  include *
  notation er:idef1x
}
```

`keyArea` podaje fakt. W tabeli tego rodzaju wiersze, które podają ten fakt, stoją pierwsze, w swojej kolejności, nad linią przez całą tabelę. `lib build` ostrzega w dwóch przypadkach:

| Wpis                                                             | Ostrzeżenie                                            |
| ---------------------------------------------------------------- | ------------------------------------------------------ |
| Dotyczy rodzaju, który nie jest na kształcie podstawowym `table` | `Only a kind on the base shape table draws a key area` |
| Podaje fakt, którego nie deklaruje żaden rodzaj z biblioteki     | `No kind of this library declares the fact "primary"`  |

## Interfejsy jako listy

Część manifestu biblioteki `uml`:

```json
"relationships": {
  "provides": { "row": "provided" },
  "requires": { "row": "required" }
},
"notations": {
  "interfacelists": { "kinds": { "interface": { "listed": true } } }
}
```

```diadraw example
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
  notation uml:interfacelists
}
```

Z `listed` element tego rodzaju jest rysowany jako wiersz ze swoją nazwą, w każdym elemencie, od którego biegnie do niego linia. Sam element i te linie nie są rysowane.

Rodzaj każdej linii podaje przegródkę przez [`row`](relationships.md#linia-która-jest-też-wierszem). Najpierw stoją wiersze zapisane w tekście, potem wiersze linii w kolejności linii, a każda nazwa jest wymieniona raz.

### Element z listy, który nadal jest rysowany

Element nadal jest rysowany, ze wszystkimi liniami, gdy wiersz nie powiedziałby o nim wszystkiego:

| Co             | Dlaczego element nadal jest rysowany                                                                                                                                                                                   |
| -------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Element        | Nie ma nazwy albo ma przegródkę, klasyfikator, znacznik, własny styl lub kształt, albo jest `on` czymś                                                                                                                 |
| Co go wymienia | Podaje go blok stylu, notatka, ramka lub strzałka z widoku albo coś jest w nim lub `on` nim                                                                                                                            |
| Gdzie leży     | Jego rodzic, element, który podaje w `in`, albo jego blok `group` nie zawierałby żadnego z jego wierszy                                                                                                                |
| Jego linie     | Żadna linia się na nim nie kończy, jakaś linia się od niego zaczyna albo dotyka go łącznik                                                                                                                             |
| Linia do niego | Jej rodzaj nie ma `row` albo ona sama zaczyna się od linii, biegnie w obie strony, należy do zbioru, zastępuje linie, które widok pomija, lub pokazuje coś własnego, [jak przy `nest`](#źródło-rysowane-wewnątrz-celu) |
| Źródło         | Jego rodzaj nie ma takiej przegródki lub ma `hidden` albo nie ma ono miejsca na wiersze, tak jak nie ma go wiersz tabeli                                                                                               |

Opis, fakty i właściwości nie sprawiają, że element nadal jest rysowany. Nie sprawia tego też blok stylu dla jego rodzaju, a jego wyglądu wtedy nie widać. Widok scenariusza niczego nie zamienia w wiersze: jego linie życia są rysowane jak zwykle.

Wskazówka układu, która podaje element z listy, nie ma czego umieścić i zostaje w tekście. `diadraw render` ostrzega, że układ nie mógł jej spełnić.

`lib build` ostrzega w dwóch przypadkach:

| W notacji, która zamienia rodzaj w wiersze             | Ostrzeżenie                                                          |
| ------------------------------------------------------ | -------------------------------------------------------------------- |
| Żaden rodzaj relacji z biblioteki nie ma `row`         | `A kind is listed, but no relationship kind has a row to list it in` |
| Rodzaj relacji z `row` przyjmuje też `node` lub `nest` | `A line is drawn one way: as a row, or by node` albo `by nest`       |

## Fakt, który linia nadaje celowi

[`targetFacts`](relationships.md#co-odczytuje-notacja) rodzaju relacji nadaje celowi linii fakt. W bibliotece `er` cel linii identyfikującej jest `weak`. Notacja rysuje ten fakt, gdy ma dla niego wygląd w `factStyles` rodzaju, tak jak `er:chen` rysuje podwójny prostokąt słabej encji:

```json
"entity": { "base": "rect", "factStyles": { "weak": { "double": "1" } } }
```

Linia nadaje fakt w notacji, która ma taki wygląd, i w notacji, która ustawia `attached`, `hidden`, `listed`, `keyArea`, `node` lub `nest`. Własny rysunek biblioteki nigdy go nie nadaje, a notacja, która ustawia tylko `participation`, też nie.

## Eksport do draw.io

Komórki draw.io to elementy i linie modelu, z ich faktami. Dlatego w dwóch przypadkach eksport zapisuje widok na własnym rysunku biblioteki, tak jakby widok nie miał `notation`:

- Notacja ustawia `attached`, `hidden`, `listed`, `keyArea`, `node` lub `nest`.
- Notacja ma wygląd dla faktu, który linia nadaje swojemu celowi.

Eksport informuje o tym w komunikacie:

```text
chen.draw: note: view "chen" is exported as its library draws it without `notation er:chen`: the file's shapes are the model's elements, lines and facts, which that notation draws otherwise
```

Tak samo robi eksport do BPMN, z takim samym komunikatem. Widok, którego notacja zmienia tylko wygląd lub ustawia `participation`, jest eksportowany w tej notacji.
