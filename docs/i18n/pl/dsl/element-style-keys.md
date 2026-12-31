# Klucze stylu elementów

Klucze bloku ustawiają wygląd, po jednym `key value` w wierszu:

```
style api {
  fill "#dae8fc"
  stroke "#6c8ebf"
  strokeWidth 2
  dashed true
  dashPattern "4 2"
  italic true
}

model {
  api = process "API"
}
```

| Część wyglądu                            | Klucze                                                                                                                                         |
| ---------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------- |
| Wypełnienie i obrys                      | `fill`, `stroke`, `strokeWidth`, `dashed`, `dashPattern`, `rounded`, `double`, `opacity`                                                       |
| Tekst                                    | `fontColor`, `fontSize`, `fontStyle`, `bold`, `italic`, `lineFontStyles`, `fontRuns`, `fontFamily`                                             |
| Miejsce etykiety                         | `align`, `verticalAlign`, `labelPosition`, `verticalLabelPosition`, `spacingTop`, `spacingLeft`, `spacingRight`, `spacingBottom`, `boundedLbl` |
| Kształty z draw.io                       | `size`, `direction`, `tabWidth`, `tabHeight`, `tabPosition`, `jettyWidth`, `jettyHeight`                                                       |
| Porty, ramki, linie życia, pasy i bramki | `side`, `labelAt`, `bodyFill`, `participant`, `lifelineDashed`, `horizontal`, `gatewayMarker`                                                  |
| Tekst rodzaju                            | `kindText`                                                                                                                                     |
| Dodatki                                  | `anchor`, `anchorOffset`                                                                                                                       |

Klucze linii wymienia strona [Klucze stylu linii](line-style-keys.md), a to, co przyjmuje `shape`, strona [Kształty podstawowe](base-shapes.md).

## Jak zapisuje się wartość

`labelAt`, `labelOffset`, `anchor`, `anchorOffset` i `lineFontStyles` przyjmują kilka liczb tak jak przypięcia widoku: `labelOffset 0, 10`. W cudzysłowie (`"0,10"`) są błędem, który pokazuje ten zapis, i nie są odczytywane.

Klucz typu włącz/wyłącz zapisuje się w bloku jako `true` lub `false`. `1` lub `0` to ostrzeżenie, które pokazuje, co wpisać: `dashed 1` ostrzega, żeby napisać `dashed true`.

Nieznane klucze są zachowywane, więc style z draw.io przechodzą bez zmian. Ostrzeżenie wywołują:

- Klucz, który różni się od znanego jedną lub dwiema literami: `fontcolor`, `colour`.
- Słowo tam, gdzie klucz przyjmuje liczbę: `fontStyle bold`, `dashed yes`.

## Wypełnienie i obrys

| Klucz         | Co przyjmuje                                     |
| ------------- | ------------------------------------------------ |
| `dashPattern` | Przy `dashed true` kreski w cudzysłowie: `"4 2"` |
| `double`      | Drugi obrys wewnątrz pierwszego                  |
| `opacity`     | 0–100                                            |

## Tekst

| Klucz            | Co przyjmuje                                                                                                                    |
| ---------------- | ------------------------------------------------------------------------------------------------------------------------------- |
| `fontStyle`      | Pogrubienie 1, kursywa 2, podkreślenie 4, przekreślenie 8                                                                       |
| `bold`, `italic` | `true` lub `false`                                                                                                              |
| `lineFontStyles` | Po jednym `fontStyle` na wiersz etykiety, na przykład `0, 1`, gdy pierwszy wiersz jest zwykły, a drugi pogrubiony               |
| `fontRuns`       | Odcinki znaków etykiety (punktów kodowych), razem z podziałami wierszy, każdy jako `count:fontStyle`, a wszystkie w cudzysłowie |
| `fontFamily`     | Czcionka etykiety elementu lub linii: `"Courier New"` albo lista, na przykład `"Permanent Marker, cursive"`                     |

`fontRuns "5:0,4:8,5:0"` to zwykłe „Text ”, przekreślone „Text” i zwykłe „ Text”. Klucz jest pomijany, gdy liczby nie sumują się do długości etykiety, na przykład po jej zmianie. Gdy działa `fontRuns`, `fontStyle` i `lineFontStyles` nie działają.

Komputer bez czcionki z `fontFamily` używa czcionki motywu, a dla zaimportowanych elementów i linii czcionki Helvetica i Arial.

## Miejsce etykiety

Klucze odstępów zostawiają wolne miejsce wokół etykiety w kształcie albo przy jego rogu.

- Gdy `labelPosition` ma wartość `left` lub `right`, a `verticalLabelPosition` wartość `top` lub `bottom`, etykieta stoi przy tym rogu, wyrównana w polu o wielkości kształtu.
- Ujemny odstęp, do -10000, przesuwa to pole z powrotem w stronę kształtu. Nigdzie indziej ujemne odstępy się nie liczą.
- Etykieta z jednego boku nie przyjmuje odstępu.

`boundedLbl true` nie wpuszcza etykiety na głębokość sześcianu, zagięcie notatki ani zakładkę teczki.

Samo `labelPosition` z wartością `left` lub `right` stawia etykietę obok kształtu, bez względu na to, co niższe warstwy mówią o miejscu nad i pod. Nazwa zdarzenia czasowego UML stoi pod nim, a z `labelPosition right` obok niego.

Liczą się przy tym razem bloki stylu dokumentu, potem kolejno każdy rodzaj, od własnego rodzaju elementu do podstawy, a na końcu bloki motywu.

## Klucze kształtów z draw.io

| Klucz                                   | Co ustawia                                                                                                                |
| --------------------------------------- | ------------------------------------------------------------------------------------------------------------------------- |
| `size`                                  | Głębokość sześcianu, zagięty róg notatki, jak mocno ścięte są rogi ośmiokąta                                              |
| `direction` sześcianu                   | Gdzie jest głębokość: `east` w lewym górnym rogu, `south` w prawym górnym, `west` w prawym dolnym, `north` w lewym dolnym |
| `tabWidth`, `tabHeight` i `tabPosition` | Prostokątną zakładkę teczki. `tabPosition` to `left` lub `right`                                                          |
| `jettyWidth` i `jettyHeight`            | Dwie wypustki modułu                                                                                                      |

Teczka z prostokątną zakładką, która zawiera elementy, pisze swoją nazwę w zakładce.

## Porty

| Klucz     | Co ustawia                                                                                            |
| --------- | ----------------------------------------------------------------------------------------------------- |
| `side`    | Bok właściciela, na którym stoi port: `north`, `south`, `east` lub `west`                             |
| `labelAt` | Czy nazwa portu jest rysowana wewnątrz właściciela, czy na zewnątrz: `inside` albo domyślne `outside` |

Zobacz [Porty](ports-and-groups.md#gdzie-leży-port).

## Ramki

| Klucz                   | Co ustawia dla `frame`                                                               |
| ----------------------- | ------------------------------------------------------------------------------------ |
| `tabWidth`, `tabHeight` | Jej zakładkę z nazwą, co najmniej 10 × 15. Bez nich zakładka dopasowuje się do nazwy |
| `fill`                  | Kolor zakładki                                                                       |
| `bodyFill`              | Kolor reszty ramki, która bez niego nie ma wypełnienia                               |

Wypełnione wnętrze jest rysowane pod liniami życia, kontenerami, prostokątami, grupami i mniejszymi ramkami, które obejmuje, a nad tymi, które obejmują je. Ramka rysowana w motywie `drawio` zostaje na swoim miejscu, tak jak w draw.io.

Zakładka ustawiona przez `tabWidth` lub `tabHeight` nigdy nie jest większa niż ramka. Wiersz `size f W, H` w widoku robi miejsce na szerszą, bez względu na to, czy ramka ma dzieci:

- Ramka z dziećmi jest tak szeroka, jak one tego wymagają, albo tak, jak mówi jej `size`, gdy to więcej.
- Nad dziećmi dostaje zwykłe miejsce, bez względu na wysokość zakładki.

## Linie życia

`lifeline` rysuje swoją etykietę w główce o wysokości `size` (domyślnie 40) i kreskowaną linię przez środek.

| Klucz                  | Do czego służy           |
| ---------------------- | ------------------------ |
| `participant umlActor` | Zmienia główkę w ludzika |
| `lifelineDashed false` | Zmienia linię w ciągłą   |

## Pasy (swimlane)

| Klucz              | Co ustawia dla `swimlane`                                                                            |
| ------------------ | ---------------------------------------------------------------------------------------------------- |
| `size`             | Wysokość nagłówka, 26, gdy jej nie ma                                                                |
| `fill`             | Kolor nagłówka                                                                                       |
| `bodyFill`         | Kolor wnętrza. Bez niego wnętrze też przyjmuje `fill`, a `bodyFill none` zostawia je bez wypełnienia |
| `horizontal false` | Nagłówek po lewej stronie, szeroki na `size`, z nazwą obróconą pionowo pośrodku                      |

`size` i `bodyFill` to startSize i swimlaneFillColor z draw.io. Domyślny brak wypełnienia w swimlaneFillColor import zapisuje jako `bodyFill none`. Wnętrze ramki, przeciwnie, bez `bodyFill` nie ma wypełnienia.

Przy ustawionym `size` nazwa stoi w nagłówku tam, gdzie stawiają ją `verticalAlign` i klucze odstępów. Układ automatyczny zostawia nad dziećmi kontenera zwykłe miejsce, więc wyższy nagłówek jest dla widoku `layout fixed`, w którym dzieci są przypięte.

Rodzaj UML rysowany jako kontener też przyjmuje `bodyFill` (zobacz [Rodzaje UML, które zawierają inne](library-drawings.md#rodzaje-uml-które-zawierają-inne)). Tak samo element, który ma wiersze przegródek i dzieci (zobacz [Przegródki](compartments-and-ends.md)).

## Bramki

`gatewayMarker false` rysuje bramkę `bpmn:exclusive` bez jej X, tak jak `isMarkerVisible="false"` w BPMN.

## Tekst rodzaju

`kindText false` pomija tekst rodzaju obok nazwy elementu:

| Tekst rodzaju                                  | Na przykład                                                                                |
| ---------------------------------------------- | ------------------------------------------------------------------------------------------ |
| Typ C4                                         | `[Container: Java]` staje się `[Java]`                                                     |
| Etykieta rodzaju z biblioteki, który ją rysuje | `[Cloud SQL]` (zobacz [`kindLabel`](../libraries/kind-text.md#etykieta-rodzaju-pod-nazwą)) |
| Stereotyp rodzaju                              | «dataType» typu danych UML, `[Software System]` obok nazwy granicy                         |

Własne klasyfikatory elementu zostają. Element, którego nazwy nie zapisano, nadal nosi etykietę swojego rodzaju, a prostokąt dostaje rozmiar bez tego wiersza.

| Zapis                                              | Do czego służy                                                                                         |
| -------------------------------------------------- | ------------------------------------------------------------------------------------------------------ |
| `style * { kindText false }`                       | Wyłącza go w całym dokumencie                                                                          |
| `kindText true` w bardziej szczegółowym bloku      | Włącza go z powrotem                                                                                   |
| `kindText` w treści zadeklarowanego rodzaju        | Ustawia go dla jego elementów tam, gdzie nie robi tego żaden blok, bo bloki stoją nad wyglądem rodzaju |
| Pole **Kind text** w panelu Properties, odznaczone | Zapisuje `kindText false` w bloku elementu                                                             |

To ustawienie należy do dokumentu. Reguła motywu wywołuje ostrzeżenie i jest pomijana, bo ukrywałaby tekst, na który układ zrobił już miejsce. Tak samo blok dla linii i treść rodzaju relacji: słowo przy linii, na przykład «include», mówi, co ta linia znaczy.

Biblioteka mówi, czy jej rodzaj rysuje swoją etykietę, przez `kindLabel` w manifeście.

## Dodatki

`anchor X, Y` robi z elementu w kontenerze (a nie w `group`) jego dodatek, tak jak geometria względna w draw.io.

W widoku `layout fixed` dodatek stoi w tym ułamku prostokąta rodzica, przesunięty o `anchorOffset DX, DY` pikseli: `1, 0` to prawy górny róg. Zostaje tam, gdy rodzic jest przesuwany lub zmienia rozmiar.

- Jego rozmiar pochodzi z `size`. `pin … at` go nie przesuwa.
- Przeciąganie zmienia jego `anchorOffset`.
- Dodatek jest liściem: nie wpływa na rozmiar rodzica i nie obejmuje własnych dzieci.
