# Przegródki

Przegródki elementu zawierają wiersze tekstu w jego prostokącie, tak jak klasa wymienia swoje atrybuty i metody. Wiersz zapisuje się po deklaracji: nazwa przegródki, a potem tekst.

```
import "uml"

model {
  order = uml:class "Order" classifier "entity"
    attribute "id: UUID"
    attribute "total: Money"
    method "place()"
    method "cancel()"
  first = uml:object "first: Order"
    slot "id = 42"
  paid = uml:state "Paid"
    behavior "entry / notify()"
}
```

Wiersze w przegródkach elementu, to, co linia mówi o swoich końcach, i to, do czego element jest przyłączony, są klauzulami języka, więc edytor je sprawdza, uzupełnia i zmienia nazwy tego, co wymieniają:

| Klauzula               | Co mówi                                                                                                                          |
| ---------------------- | -------------------------------------------------------------------------------------------------------------------------------- |
| `<compartment> "…"`    | przy elemencie: jeden wiersz przegródki, którą nazywa to słowo; można powtarzać                                                  |
| `source …`, `target …` | przy linii: [ten koniec](relationship-ends.md), jego rola i fakty o nim                                                          |
| `on <element>`         | przy elemencie: [element lub linia, do których jest przyłączony](attached-elements.md), na przykład zadanie zdarzenia brzegowego |
| `in <group> …`         | przy obu: [grupy, do których należy](belonging-to-groups.md), bez rysowania w ich wnętrzu                                        |

## Przegródki, które ma rodzaj

Rodzaj deklaruje w kolejności przegródki, które rysują jego elementy, a słowem, które dodaje wiersz do każdej z nich, jest jej nazwa. Rodzaje biblioteki `uml` deklarują takie przegródki:

| Rodzaj            | Przegródki, w kolejności rysowania                                                                             |
| ----------------- | -------------------------------------------------------------------------------------------------------------- |
| `uml:class`       | `parameter` (parametry szablonu, w prostokącie z linią kreskowaną w prawym górnym rogu), `attribute`, `method` |
| `uml:object`      | `slot`                                                                                                         |
| `uml:interface`   | `attribute`, `method`                                                                                          |
| `uml:datatype`    | `attribute`, `method`                                                                                          |
| `uml:enumeration` | `literal`, `attribute`, `method`                                                                               |
| `uml:signal`      | `attribute`                                                                                                    |
| `uml:stereotype`  | `attribute`                                                                                                    |
| `uml:state`       | `behavior` (przejścia entry, do, exit i wewnętrzne)                                                            |
| `uml:usecase`     | `extension`, z nagłówkiem „extension points”                                                                   |
| `uml:component`   | `provided`, z nagłówkiem „provided interfaces”, i `required`, z nagłówkiem „required interfaces”               |

### Interfejsy komponentu

Komponent wymienia z nazwy interfejsy, które udostępnia i których wymaga:

```
import "uml"

model {
  shop = uml:component "Shop"
    provided "IOrders"
    provided "ICart"
    required "IPayment"
}
```

Te nazwy to tekst, krótki sposób na naszkicowanie komponentu. Aby pokazać, kto jest z kim połączony, zapisz interfejsy jako elementy i połącz je liniami [`uml:provides` i `uml:requires`](provided-and-required-interfaces.md). Są rysowane jako kule i gniazda, a w widoku z [`notation uml:interfacelists`](provided-and-required-interfaces.md#interfejsy-jako-listy) jako takie listy.

Nazwa na liście to interfejs o tej nazwie, więc komponent, który ma i nazwę, i linię, [pokazuje go raz](provided-and-required-interfaces.md#nazwa-która-jest-też-zapisana).

### Przegródki Twoich własnych rodzajów

Rodzaj dokumentu deklaruje własne przegródki przez `compartment name`, po przegródkach rodzaju, na którym jest zbudowany (zobacz [własne rodzaje](your-own-kinds.md)):

```
kind requirement = process {
  compartment risk
  compartment verify
}

model {
  login = requirement "Log in" risk "high" verify "by test"
}
```

Rodzaj z biblioteki deklaruje je przez `compartments` w manifeście (zobacz [Nazwa, etykieta i przegródki rodzaju](../libraries/kind-text.md#przegródki)).

### Tytuł i opcje przegródki

Rodzaj może powiedzieć, jak rysowana jest każda z jego przegródek, za pomocą tytułu i bloku opcji:

```
kind requirement = process {
  compartment risk "risks"
  compartment verify "verified by"
}

kind record = process {
  compartment field { keepEmpty true }
}

kind template = process {
  compartment input { placement corner }
  compartment step
}
```

| Zapis                  | Co rysuje                                                                                                                                                               |
| ---------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `"risks"` po nazwie    | Nagłówek nad wierszami, mały, kursywą i wyśrodkowany, tak jak go zapisano                                                                                               |
| `{ keepEmpty true }`   | Przegródkę nawet wtedy, gdy element nie ma w niej żadnego wiersza, więc element jest zawsze prostokątem, z wyjątkiem [elementu z dziećmi w widoku](#z-dziećmi-w-widoku) |
| `{ placement corner }` | Wiersze w prostokącie z linią kreskowaną w prawym górnym rogu, jak parametry szablonu klasy                                                                             |

Rodzaj może wymienić przegródkę rodzaju, na którym jest zbudowany, aby ją zmienić. Przegródka zachowuje swoje miejsce, a to, o czym rodzaj nie mówi, zostaje, jak było. `""` usuwa tytuł, a `keepEmpty false` ukrywa przegródkę, gdy jest pusta:

```
import "uml"

kind entity = uml:class {
  compartment attribute "columns" { keepEmpty false }
  compartment method "triggers"
}
```

W rogu może być najwyżej jedna przegródka rodzaju, licząc też te z rodzajów, na których jest zbudowany. Przegródka, która w podstawie jest w rogu, tam zostaje.

Te zapisy dają ostrzeżenie lub błąd w miejscu deklaracji rodzaju:

| Zapis                                                         | Co się dzieje                          |
| ------------------------------------------------------------- | -------------------------------------- |
| Druga przegródka w rogu                                       | Błąd                                   |
| Tytuł lub `keepEmpty true` w rogu, zapisane lub odziedziczone | Ostrzeżenie: róg pokazuje same wiersze |
| `title "risks"`                                               | Błąd, który pokazuje miejsce tytułu    |
| `keepEmpty` lub `placement` poza blokiem                      | Błąd, który pokazuje blok              |
| Przegródka zapisana dwa razy w jednym rodzaju                 | Ostrzeżenie, a wygrywa ostatni zapis   |
| Przegródka podstawy wymieniona ponownie bez opcji             | Ostrzeżenie                            |

## Zapisywanie wierszy

- Wiersze przegródki to dowolny tekst, który DiaDraw rysuje, ale go nie odczytuje.
- Inna relacja nie może wskazywać wiersza: część lub stan zagnieżdżony, z którym łączą się inne rzeczy, to element potomny.
- Klauzule mogą stać w osobnych wierszach, wciętych pod nagłówkiem deklaracji, jak w pierwszym przykładzie.
- Wiersze każdej przegródki zachowują kolejność, w jakiej je zapisano, a o kolejności przegródek na rysunku decyduje rodzaj.

## Jak rysowany jest element

Element jest rysowany jako prostokąt z przegródkami, gdy ma wiersz w jednej z nich albo gdy jego rodzaj rysuje którąś nawet pustą:

| Rodzaj                                                      | Zawsze pokazuje            |
| ----------------------------------------------------------- | -------------------------- |
| `uml:class`, `uml:datatype`, `uml:signal`, `uml:stereotype` | swoją przegródkę atrybutów |
| `uml:enumeration`                                           | swoje literały             |
| `uml:object`                                                | swoje sloty                |

- Rodzaj dokumentu rysuje pustą przegródkę dzięki [`keepEmpty true`](#tytuł-i-opcje-przegródki).
- [Notacja](provided-and-required-interfaces.md#interfejsy-jako-listy) widoku też może dodawać wiersze.
- `uml:state` zachowuje zaokrąglone rogi.
- `uml:interface` z operacjami to prostokąt, a bez nich lizak.

### Z dziećmi w widoku

Gdy w widoku są także dzieci, element, który ma wiersz w przegródce, jest ramką o własnym wyglądzie: nazwa, przegródki, a pod nimi dzieci. Klasa pokazuje swoje składowe nad klasami zagnieżdżonymi, a stan swoje zachowanie nad podstanami.

- Ramka jest tak szeroka jak jej najdłuższy wiersz, a za dziećmi ma kolor `bodyFill`.
- Tak jak w prostokącie z przegródkami, klasyfikatory są nad nazwą (`«Go»`).
- Nie pokazuje typu (`[Container]`) ani ikony swojego rodzaju, z wyjątkiem ikony `uml:component`.
- Dziecko przypięte nad przegródkami zasłania je. Jego `pin` liczy się od rogu ramki.
- Rodzaj z UML, który ma własny rysunek kontenera (pakiet, węzeł, stan), zachowuje go, z pozostałymi przegródkami pod nazwą.
- Przegródka w rogu zostaje tam, nad nazwą. W pakiecie jest w rogu jego korpusu, pod zakładką.
- Kształt bez prostokątnego rogu, jak elipsa `uml:collaboration`, ma tę przegródkę pod nazwą.

Element z dziećmi, bez własnych wierszy, jest rysowany jako granica, bez swoich pustych przegródek.

Gdy element ma dzieci, nie pokazuje przegródek, jeśli jest rysowany:

- jako `frame`, `swimlane`, `lifeline`, `looplimit` lub `table`;
- jako `octagon` lub `folder`, który nadaje mu rodzaj spoza UML;
- z własnym wyglądem w motywie `drawio`.

## Błędy

| Zapis                                                | Co się dzieje                                                                                                                                                |
| ---------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Słowo, dla którego rodzaj elementu nie ma przegródki | Błąd, który mówi, jakie przegródki ma rodzaj albo o którą klauzulę chodziło (`tech "Go"` przy kontenerze: czy chodziło o classifier?). Wiersz jest odrzucany |
| Wiersz przegródki przy nieznanym rodzaju             | Wiersze zostają, po ostrzeżeniu o nieznanym rodzaju                                                                                                          |
| Słowo przegródki przy linii między elementami        | Błąd: linia nie ma przegródek                                                                                                                                |
| `compartment` z nazwą z tabeli poniżej               | Błąd                                                                                                                                                         |

Tytuł i opcje przegródki mają [własne ostrzeżenia i błędy](#tytuł-i-opcje-przegródki).

Silnik zna wbudowane rodzaje, rodzaje zadeklarowane w dokumencie i rodzaje z wbudowanych bibliotek. Bibliotekę z dysku sprawdzają aplikacje i `diadraw check`, które także zgłaszają wiersze jej rodzajów jako błędy.

### Nazwy, których przegródka mieć nie może

Każde z tych słów znaczy samo siebie, gdy stoi w osobnym wierszu, więc żadne nie może być nazwą przegródki:

| Rodzaj słowa                    | Słowa                                                                                                                                                                    |
| ------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Inna klauzula                   | `classifier`, `shape`, `tag`, `description`, `style`, `prop`, `multiplicity`, `on`, `in`, `source`, `target`                                                             |
| Fakt o końcu linii              | `navigable`, `not`, `composite`, `shared`, `owned`, `qualifier`                                                                                                          |
| Słowo, które zaczyna instrukcję | `group`, `use`, `import`, `model`, `view`, `theme`, `kind`                                                                                                               |
| Słowo samego bloku rodzaju      | `compartment`                                                                                                                                                            |
| Klucz stylu elementu            | `fill`, …, klucze ze strony [Klucze stylu elementów](element-style-keys.md) oraz `abstract`, `interface`, `aspect`, `horizontal`, `whiteSpace`, `iconBackground`, `side` |

## Co zapisują importy i eksporty

| Import lub eksport | Co zapisuje                                                                                                                                                                   |
| ------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Import z PlantUML  | Składowe klasy jako wiersze `attribute` i `method`, składowe obiektu jako `slot`, a wartości wyliczenia jako `literal`                                                        |
| Import z PlantUML  | Liczności jako fakty o [końcach](relationship-ends.md), a stereotypy jako klasyfikatory                                                                                       |
| Import z draw.io   | Tak samo wiersze prostokąta klasy. Prostokąt klasy to lista stosowa draw.io ze składową UML, separatorem lub nagłówkiem «keyword»                                             |
| Eksport do draw.io | Wiersze przegródek z powrotem jako wiersze prostokąta                                                                                                                         |
| Eksport do draw.io | Nazwy z `provided` i `required` komponentu jako prostokąt klasy z nagłówkiem «component», każdą listę pod wierszem z jej nagłówkiem. Import odczytuje je z takiego prostokąta |

Składowe rodzaju, który nie ma dla nich przegródek, są pomijane, a import o tym informuje. Tak jest z `class Dev <<device>> { … }` i z rodzajem, którego jedyne przegródki mają nagłówek, jak u przypadku użycia.

Eksport do draw.io ma ograniczenia:

- Komponent, który zawiera inne elementy, jest eksportowany bez list interfejsów, a eksport o tym informuje.
- Komponent zaimportowany z innego kształtu draw.io też staje się prostokątem klasy, gdy wymienia interfejsy. Z jego `drawio.style` eksport zachowuje wtedy tylko kolory.
- Prostokąt klasy w draw.io ma dwie sekcje, więc eksport pomija inne przegródki rodzaju: `parameter` klasy, `attribute` wyliczenia, `behavior` stanu.
