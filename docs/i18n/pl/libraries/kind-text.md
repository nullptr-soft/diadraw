# Nazwa, etykieta i przegródki rodzaju

Cztery klucze rodzaju mówią, jaki tekst pokazują jego elementy.

| Klucz             | Co robi                                                              |
| ----------------- | -------------------------------------------------------------------- |
| `hideName: true`  | Rysuje elementy bez nazwy, chyba że jakąś zapisano                   |
| `kindLabel: true` | Rysuje `label` rodzaju pod nazwami jego elementów                    |
| `stereotype`      | Opisuje granicę tego rodzaju albo stoi nad nazwą jako słowo kluczowe |
| `compartments`    | Wymienia przegródki, które rysują jego elementy                      |

## Bez nazwy

`hideName: true` rysuje elementy bez nazwy, chyba że jakąś zapisano. Węzeł początkowy z `uml` to `begin = uml:initial`, a `begin = uml:initial "Start"` pokazuje Start.

## Etykieta rodzaju pod nazwą

`kindLabel: true` rysuje `label` rodzaju w wierszu klasyfikatorów pod nazwami jego elementów, przed ich klasyfikatorami. Tak `db = gcp:cloudsql "Orders" classifier "PostgreSQL 15"` rysuje Orders nad `[Cloud SQL: PostgreSQL 15]`.

Element, którego nazwy nie zapisano (`db = gcp:cloudsql`) albo którego nazwa jest taka jak etykieta, rysuje etykietę raz, jako swoją nazwę.

### Która etykieta jest rysowana i kto może ją wyłączyć

| Dla                                     | Etykieta                                                                                      |
| --------------------------------------- | --------------------------------------------------------------------------------------------- |
| Rodzaju z biblioteki zbudowanego na nim | Własna, chyba że ustawia `kindLabel: false`                                                   |
| Rodzaju z dokumentu zbudowanego na nim  | Etykieta rodzaju z biblioteki                                                                 |
| Notacji                                 | Włączona lub wyłączona na jej rysunku, jak mówi notacja                                       |
| Elementów, do których sięga blok stylu  | Włączona lub wyłączona razem z całym tekstem rodzaju: `style gcp:cloudsql { kindText false }` |

`kindText` wyjaśnia sekcja [Tekst rodzaju](../dsl/element-style-keys.md#tekst-rodzaju).

### Co zastępuje etykieta

Etykieta zajmuje miejsce `stereotype` rodzaju obok zapisanej nazwy granicy. Prostokąt z wierszami przegródek nie rysuje etykiety: podaje klasyfikatory tak jak klasa.

`lib build` ostrzega przed rodzajem, który rysuje swoją etykietę, w trzech przypadkach:

- Ma stereotyp, własny albo bezpośredniej podstawy.
- Ma przegródki, własne albo rodzajów, na których jest zbudowany.
- Nie ma własnego `label`, więc narysowany byłby jego identyfikator, z wielkiej litery.

Tak samo ostrzega przed rodzajem, który rysuje swoją etykietę tylko w notacji, gdy ta włącza ją dla niego albo dla rodzaju, na którym jest zbudowany.

## Stereotyp

| Rodzaj                    | Jak rysowany jest jego `stereotype`                                           |
| ------------------------- | ----------------------------------------------------------------------------- |
| Rodzaj z innej biblioteki | Element, który ma dzieci, rysuje się jako granica opisana `Name [stereotype]` |
| Rodzaj z `uml`            | Jako jego słowo kluczowe, `«device»` nad nazwą, z dziećmi lub bez             |

## Przegródki

`compartments` wymienia przegródki, które rysują jego elementy, po kolei. Każda to nazwa (`"slot"`) albo obiekt z tymi kluczami:

| Klucz                 | Co mówi                                                                                 |
| --------------------- | --------------------------------------------------------------------------------------- |
| `name`                | Słowo, którym zapisuje się wiersz przegródki: `slot "id = 42"`                          |
| `title`               | Nagłówek przegródki, kursywą: `"extension points"`                                      |
| `keepEmpty: true`     | Rysuje przegródkę także bez wierszy, jak atrybuty klasy                                 |
| `placement: "corner"` | Rysuje ją w prostokącie z linią kreskowaną w prawym górnym rogu, jak parametry szablonu |

Słowo, dla którego rodzaj nie ma przegródki, to błąd. Nazwa nie może być słowem innej klauzuli (`classifier`, `tag`, `on`, …), faktem końca linii (`composite`, …) ani kluczem stylu (`fill`, …).

Rodzaj ma najwyżej jedną przegródkę w narożniku, licząc też rodzaje, na których jest zbudowany. Narożnik pokazuje same wiersze, więc `lib build` ostrzega przed `title` lub `keepEmpty` w tym miejscu.

Jak zapisuje je dokument, mówi sekcja [Zapisywanie wierszy](../dsl/compartments-and-ends.md#zapisywanie-wierszy) w rozdziale dokumentacji języka o przegródkach.

### Przegródki rodzaju, na którym jest zbudowany

Rodzaj bierze przegródki rodzajów z biblioteki, na których jest zbudowany, i stawia je przed własnymi, tak jak rodzaj zadeklarowany. Może wymienić którąś z nich jeszcze raz, żeby ją zmienić:

- Przegródka zostaje na miejscu, które dała jej podstawa.
- To, co wpis pomija, zostaje bez zmian, narożnik też.
- `"title": ""` usuwa nagłówek.
- `keepEmpty: false` ukrywa przegródkę, gdy jest pusta.

`lib build` ostrzega przed takim wpisem, gdy nie podaje on żadnej opcji.
