# Wiersze i instrukcje

DiaDraw czyta tekst wierszami. O tym, gdzie kończy się instrukcja, decydują wiersze i ich wcięcia, nigdy słowa, które następują dalej. Wiersz znaczy więc to samo bez względu na to, co jest wokół niego i czy napisał go człowiek, czy płótno, a błąd zostaje przy wierszu, w którym jest.

Ta strona objaśnia każdą regułę przykładami. Wersja skrócona jest na stronie [Reguły leksykalne i gramatyka](syntax.md#wiersze-i-instrukcje).

Na tej stronie _wiersz_ to zawsze wiersz tekstu. Relację, którą rysuje płótno, dokumentacja nazywa linią.

| Reguła | W skrócie                                                                                                                                                                                   |
| ------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| 1      | [Instrukcja kończy się ze swoim wierszem.](#1-instrukcja-kończy-się-ze-swoim-wierszem) Puste wiersze i wiersze z samymi komentarzami jej nie kończą                                         |
| 2      | [Wiersz wcięty głębiej ciągnie instrukcję dalej.](#2-głębszy-wiersz-ciągnie-instrukcję-dalej) Każdy inny wiersz zaczyna nową instrukcję. Tabulator i spacja liczą się po jednej kolumnie    |
| 3      | [`{` otwiera blok, a każdy wiersz w nim jest osobną instrukcją.](#3-bloki) Wiersz, który zaczyna się od `{`, ciągnie instrukcję powyżej, przy dowolnym wcięciu                              |
| 4      | [Wiersz mieści jedną instrukcję.](#4-jedna-instrukcja-w-wierszu) Wyjątkiem są wpisy `key value` wyglądu                                                                                     |
| 5      | [Ciąg blokowy to jeden ciąg.](#5-ciąg-blokowy-to-jeden-ciąg)                                                                                                                                |
| 6      | [Listy, fakty końca linii i kroki zakończone nazwą kończą się ze swoim wierszem.](#6-co-kończy-się-ze-swoim-wierszem) Każde słowo po `include` lub `exclude` w tym samym wierszu jest nazwą |

## 1. Instrukcja kończy się ze swoim wierszem

Każda instrukcja zaczyna się w osobnym wierszu, a koniec tego wiersza ją kończy:

```
model {
  customer = person "Customer"
  shop = system "Shop"
  customer -> shop "places orders"
}
```

W bloku `model` są trzy instrukcje, po jednej w wierszu. Nic więcej nie trzeba między nimi pisać: ani `;`, ani przecinka, ani słowa kluczowego.

Ponieważ instrukcję kończy wiersz, klauzula napisana w następnym wierszu z tym samym wcięciem do niej nie należy. Jest czytana jako osobna instrukcja, a błąd mówi, jak to poprawić:

```
model {
  api = container "API"
  db = database "Orders"
  api -> db "reads"
  classifier "SQL"          // error: a clause goes on a line indented under its statement
}
```

Pusty wiersz albo wiersz z samym komentarzem nie jest instrukcją i żadnej nie kończy, bez względu na wcięcie komentarza. Instrukcja ciągnie się dalej w następnym wierszu ze słowami, jeśli jest on wcięty głębiej (reguła 2):

```
model {
  api = container "API"
    // what it does

    description "Takes orders"
}
```

## 2. Głębszy wiersz ciągnie instrukcję dalej

Wiersz wcięty głębiej niż ten, w którym zaczyna się instrukcja, jest jej dalszym ciągiem. Tak zapisuje się w kilku wierszach instrukcję z wieloma klauzulami:

```
model {
  web = container "Web app"
    classifier "React"
    description "Serves the shop's pages"
    tag "public"
  db = database "Orders"
}
```

`classifier`, `description` i `tag` są wcięte pod `web = …`, więc są klauzulami `web`. `db = …` wraca do wcięcia instrukcji, więc zaczyna nową.

Głębokość porównuje się z wierszem, w którym instrukcja się _zaczyna_, a nie z wierszem powyżej. Każdy wiersz dalszego ciągu musi być tylko głębszy niż pierwszy, więc można je wyrównać dowolnie:

```
import "uml"

model {
  order = uml:class "Order"
     attribute "id: UUID"
       attribute "total: Money"
    method "pay()"
}
```

Druga strona tej reguły: wiersz wcięty pod instrukcją zawsze jest jej dalszym ciągiem. Wiersz, który miał być osobną instrukcją, a został wcięty przypadkiem, jest czytany jako część instrukcji powyżej. Powstaje wtedy błąd, który mówi, żeby napisać go z wcięciem tej instrukcji:

```
model {
  api = container "API"
    db = database "Orders"  // error: a line indented under a statement goes on with it
}
```

### Tabulatory i spacje

Tabulator liczy się jako jedna kolumna, tak samo jak spacja. Edytor może rysować tabulator tak szeroko jak cztery spacje, ale reguły i tak liczą za niego jedną kolumnę.

W poniższym tekście pierwszy wiersz w bloku jest wcięty jednym tabulatorem, a drugi dwiema spacjami, więc to drugi jest głębszy. `→` oznacza tabulator, a `·` spację:

```
model {
→api = container "API"
··db = database "Orders"  // error: … goes on with it … (a tab counts as one column, as a space does)
}
```

Rób wcięcia tabulatorami albo spacjami, nie jednym i drugim. Gdy wiersze porównywane przez błąd je mieszają, błąd to mówi: „a tab counts as one column, as a space does”. [Format source](../guide/formatting.md) daje wszystkim wierszom jednakowe wcięcia.

## 3. Bloki

`{` otwiera blok, który ciągnie się do pasującego `}`. Każdy wiersz w bloku jest osobną instrukcją, bez względu na jego wcięcie względem wiersza z `{`:

```
model {
  shop = system "Shop" {
    web = container "Web app"
    db = database "Orders"
  }
}
```

`web` i `db` są wcięte pod `shop = …`, ale stoją wewnątrz jego bloku, więc są osobnymi instrukcjami, a nie klauzulami `shop`.

Bloki można zagnieżdżać najwyżej na 500 poziomów, licząc blok `model`.

Wewnątrz bloku znów działają reguły 1 i 2. Każda instrukcja może tam zajmować kilka wierszy wciętych głębiej niż jej pierwszy wiersz:

```
model {
  shop = system "Shop" {
    web = container "Web app"
      classifier "React"
    db = database "Orders"
  }
}
```

`classifier "React"` jest klauzulą `web`, a `db` zaczyna następną instrukcję w bloku.

### Klauzule stoją przed blokiem

Klauzule instrukcji stoją przed jej `{`. Mogą zająć kilka wierszy wciętych pod instrukcją, a `{` może wtedy zacząć osobny wiersz:

```
model {
  shop = system "Shop"
    description "Sells things"
  {
    web = container "Web app"
  }
}
```

Po `}` bloku instrukcja jest skończona: wiersz wcięty pod nią to błąd.

### `{` w osobnym wierszu

`{` stoi zwykle na końcu wiersza swojej instrukcji. Może też zacząć osobny wiersz, który przy dowolnym wcięciu ciągnie instrukcję powyżej. Płótno zapisuje blok w ten sposób, gdy wiersz instrukcji kończy się komentarzem:

```
model {
  shop = system "Shop"   // the store
  {
    web = container "Web app"
  }
}
```

Wiersz, który zaczyna się od `{`, to jedyny wiersz, który ciągnie instrukcję dalej, choć nie jest wcięty głębiej.

### Instrukcja w wierszu z `{`

Krótki blok można zapisać w jednym wierszu. Instrukcja po `{` kończy się z tym wierszem:

```
model {
  shop = system "Shop" { web = container "Web app" }
}
```

Jeśli następny wiersz nie zaczyna się od `{` (które otwiera blok tej instrukcji), wiersz wcięty pod nią jest osobną instrukcją w tym samym bloku, a nie jej klauzulą. Żeby dać instrukcji klauzule w kolejnych wierszach, zacznij ją w osobnym wierszu. Klauzula pod nią to błąd:

```
model {
  shop = system "Shop" { web = container "Web app"
    description "Serves pages" }   // error: a statement after a { on its line ends with that line
}
```

## 4. Jedna instrukcja w wierszu

Wiersz mieści jedną instrukcję. Druga instrukcja w tym samym wierszu to błąd:

```
model {
  api = container "API" db = database "Orders"   // error: a line holds one statement
}
```

Jedynym wyjątkiem jest wygląd: blok `style`, blok `kind`, `{ … }` dekoracji i wpisy bloku `theme`. Ich wpisy to pary `key value`, a nie instrukcje, więc kilka może stać w jednym wierszu:

```
style tag "draft" { fill "#ffffff" dashed true }
```

Reguły `style` motywu są jednak instrukcjami, więc każda zajmuje w motywie osobny wiersz:

```
theme paper {
  background "#fdfdf8"
  style * { fill "#ffffff" stroke "#333333" }
  style tag "external" { fill "#eeeeee" }
}
```

Reguła `style` po wpisie motywu albo po innej regule stylu w tym samym wierszu to błąd: „a style rule goes on a line of its own”.

## 5. Ciąg blokowy to jeden ciąg

Ciąg blokowy, między `"""` a `"""`, to jeden ciąg. Jego wiersze są częścią ciągu, a nie wierszami instrukcji, więc ich wcięcie nie ma znaczenia dla reguł wierszy. Instrukcja ciągnie się dalej po zamykającym `"""`:

```
model {
  api = container "API" description """
Takes orders
  and payments
"""
    tag "core"
}
```

`tag "core"` jest wcięte pod `api = …`, więc jest klauzulą `api`.

Wcięcie wspólne dla wierszy ciągu znika z tekstu, a reszta zostaje: zobacz [Ciągi blokowe](syntax.md#ciągi-blokowe). Ciąg blokowy bez zamykającego `"""` to błąd: `Unclosed block string: end it with """`.

## 6. Co kończy się ze swoim wierszem

Wewnątrz instrukcji ze swoim wierszem kończą się: lista nazw, fakty końca linii, krok zakończony nazwą i nazwa po `on`.

[Co kończy się ze swoim wierszem](line-ends.md) omawia każde z nich, z przykładami i błędami. Jest tam też reguła o [słowach po `include` lub `exclude`](line-ends.md#każde-słowo-po-include-lub-exclude-jest-nazwą).

## Formatowanie

[Format source](../guide/formatting.md), w VS Code Format Document, przestrzega tych reguł i nigdy nie przenosi wiersza z jednej instrukcji do innej. Jak wcina wiersz, który ciągnie instrukcję dalej, wiersz zaczynający się od `{` i komentarz, mówi [Formatowanie](syntax.md#formatowanie).

Formatowany jest też tekst z błędami. Tam, gdzie wcięcie zmieniłoby jego znaczenie, każdy wiersz zachowuje swoje dotychczasowe wcięcie.

## Błędy w skrócie

| Co napisano                                                                | Co mówi błąd                                          |
| -------------------------------------------------------------------------- | ----------------------------------------------------- |
| Klauzulę z wcięciem instrukcji                                             | a clause goes on a line indented under its statement  |
| Instrukcję wciętą pod inną albo wiersz wcięty pod `}` bloku                | a line indented under a statement goes on with it     |
| Dwie instrukcje w jednym wierszu                                           | a line holds one statement                            |
| Regułę `style` po wpisie motywu lub innej regule stylu w tym samym wierszu | a style rule goes on a line of its own                |
| Klauzulę pod instrukcją napisaną po `{` w tym samym wierszu                | a statement after a { on its line ends with that line |
| Blok zagnieżdżony głębiej niż na 500 poziomów                              | Blocks can be nested at most 500 levels deep          |
| Ciąg blokowy bez zamykającego `"""`                                        | Unclosed block string: end it with """                |
| Wcięcie, które miesza tabulatory i spacje (razem z jednym z powyższych)    | a tab counts as one column, as a space does           |

Błędy reguły 6 są na stronie [Co kończy się ze swoim wierszem](line-ends.md#błędy-w-skrócie).

Więcej o komunikatach mówi strona [Komunikaty](diagnostics.md).
