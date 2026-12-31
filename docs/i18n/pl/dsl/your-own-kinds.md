# Własne rodzaje

Dokument deklaruje rodzaj z podstawą, kształtem i wyglądem, a jego elementy tak jak elementy każdego innego rodzaju:

```
kind phase = process {
  shape ellipse
  fill "#fef3c7"
  strokeWidth 2
}

model {
  draft = phase "Draft"
  review = phase "In review"
}
```

| Zapis              | Co mówi                                                                                               |
| ------------------ | ----------------------------------------------------------------------------------------------------- |
| `= base`           | Rodzaj, którego jest odmianą: wbudowany, z biblioteki (`acme:service`) albo inny zadeklarowany rodzaj |
| `shape`            | Jaki kształt rysują jego elementy, gdy nie ustawiają własnego `shape`                                 |
| `compartment name` | [Przegródka](#przegródki), którą rysują jego elementy                                                 |
| Każdy inny klucz   | Klucz bloku stylu, dla [jego wyglądu](#wygląd)                                                        |

Rodzaj relacji deklaruje się tak samo, na `relationship` albo na innym rodzaju relacji: zobacz [Rodzaje relacji](relationship-kinds.md#własne-rodzaje).

## Podstawa

Jego elementy rysują się jak elementy podstawy, w jej kolorach z motywu, dopóki deklaracja nie powie inaczej. Bez podstawy rodzaj rysuje się jako prostokąt w domyślnych kolorach motywu.

Rodzaj jest zbudowany na swojej podstawie, więc blok stylu lub selektor dla rodzaju wybiera także rodzaje zbudowane na nim: `style process { … }` i `include process` obejmują też elementy phase. Z dwóch bloków dla rodzajów z jednego łańcucha wygrywa ten dla bliższego rodzaju: `style phase` przed `style process`.

## Kształt

`shape` przyjmuje kształt podstawowy albo `alias:shape` z biblioteki. Element ustawia własny kształt w [bloku `style`](styles-and-themes.md#shape), a `shape` z dowolnego bloku wygrywa z tym z rodzaju.

## Wygląd

Pozostałe klucze to klucze bloku stylu.

- Rysują się na wierzchu motywu, także jego `style phase { … }`.
- Na nich rysują się bloki stylu dokumentu.
- Klucze rodzaju wygrywają z kluczami jego podstawy.

Całą kolejność podaje strona [Który styl wygrywa](which-style-wins.md).

## Przegródki

`compartment name` deklaruje przegródkę, którą rysują elementy rodzaju, w kolejności zapisu, po przegródkach podstawy (zobacz [przegródki](compartments-and-ends.md)). Elementy dodają do niej wiersze jej nazwą: `compartment risk` pozwala napisać `req = requirement "Login" risk "high"`.

Może mieć tytuł w cudzysłowie i blok opcji, jak w `compartment risk "risks" { keepEmpty true }`: zobacz [tytuł i opcje przegródki](compartments-and-ends.md#tytuł-i-opcje-przegródki).

Element z wierszami przegródek podaje klasyfikatory nad nazwą, tak jak klasa. Dlatego przy rodzaju z biblioteki, który rysuje swoją etykietę pod nazwą, ta etykieta przestaje się rysować ([`kindLabel`](../libraries/kind-text.md#co-zastępuje-etykieta)).

Rodzaj rysowany jako `table` lub `row` nie przyjmuje wierszy przegródek, bo jego wierszami są elementy w środku. Przegródka w takim rodzaju daje ostrzeżenie, a jej wiersz błąd.

## Co jest zgłaszane

| Zapis                                    | Co się dzieje |
| ---------------------------------------- | ------------- |
| Nazwa wbudowanego rodzaju                | Błąd          |
| Nazwa zadeklarowana dwa razy             | Błąd          |
| Podstawa, która nie jest rodzajem        | Ostrzeżenie   |
| Rodzaj, który jest odmianą samego siebie | Błąd          |

`print` zapisuje deklaracje po motywach, a przed blokami stylu. W aplikacji edytuje się je we [właściwościach diagramu](../guide/styles-and-themes.md#własne-rodzaje).
