# Gotowe style

Każdy wbudowany motyw nadaje wygląd znacznikom kolorów `grey`, `red`, `orange`, `yellow`, `green`, `teal`, `blue`, `purple` i `pink`, więc elementowi lub linii wystarczy znacznik, aby przyjąć jeden z nich:

```
model {
  api = container "API" tag "blue"
  db  = database "Orders DB" tag "green"
  api -> db "writes" tag "red"
}
```

## Co przyjmuje element, a co linia

| Pozycja | Co przyjmuje                                  |
| ------- | --------------------------------------------- |
| Element | Wypełnienie, linię i kolor tekstu tego koloru |
| Linia   | Kolor linii i etykiety tego koloru            |

Odcienie pochodzą z motywu:

| Motyw                      | Odcienie                            |
| -------------------------- | ----------------------------------- |
| Wbudowany, na jasnym tle   | Jasne wypełnienia z ciemnym tekstem |
| Wbudowany, na ciemnym tle  | Ciemne wypełnienia z jasnym tekstem |
| Zadeklarowany przez Ciebie | Odcienie motywu, który rozszerza    |

`external` mówi, czym element jest (systemem zewnętrznym), więc nie jest proponowany jako styl.

## Które miejsce zajmują w kolejności

Gotowe style to reguły znaczników w motywie, zapisane bez rodzaju: `style tag "blue" { … }` i `style relationship tag "blue" { … }`.

Działają na etapie znaczników w kolejności dokumentu: nad wyglądem rodzaju i nad blokami `*` oraz blokami rodzajów dokumentu, a pod jego blokami znaczników i blokami, które podają nazwę. Całą zasadę opisują [Reguły znaczników motywu](which-style-wins.md#reguły-znaczników-motywu).

Dlatego `style container { fill … }` nie zasłania niebieskiego kontenera, a własny `style tag "blue"` dokumentu zmienia jego styl.

## Etykiety poza kształtem

Kolor tekstu stylu jest dla tekstu na jego wypełnieniu. Etykieta narysowana na płótnie, na przykład nazwa osoby pod ludzikiem lub nazwa ikony, przyjmuje inny kolor:

| Dokument                                                                                       | Kolor etykiety     |
| ---------------------------------------------------------------------------------------------- | ------------------ |
| Nadaje elementowi lub linii `fontColor` bez gotowego stylu, w bloku `*`, rodzaju lub znacznika | Ten `fontColor`    |
| Nie nadaje żadnego                                                                             | `labelText` motywu |

## Własne gotowe style

[Własny motyw](your-own-themes.md) dodaje swoje gotowe style, z dowolnymi kluczami, a wbudowany zmienia, zapisując go na nowo:

```
theme brand extends default {
  style tag "critical" { fill "#fee2e2" strokeWidth 3 }
}

theme brand
```

## Na płótnie

Panel Properties pokazuje gotowe style motywu widoku jako próbki, na początku sekcji **Advanced**. Style elementów pokazuje, gdy zaznaczony jest element, a style linii, gdy zaznaczona jest linia.

| Klikasz                                                                                   | Co się dzieje                                                            |
| ----------------------------------------------------------------------------------------- | ------------------------------------------------------------------------ |
| Próbkę                                                                                    | Zaznaczenie dostaje znacznik tego stylu                                  |
| Próbkę stylu, który zaznaczenie już ma                                                    | Styl zostaje zdjęty                                                      |
| Próbkę, gdy zaznaczenie ma styl, który mówi coś więcej niż kolor i ustawia te same kolory | Kliknięcie jest odrzucane z komunikatem, żeby najpierw zdjąć tamten styl |

Nowy styl zastępuje inne style, które ustawiają tylko kolory i mają z nim wspólny klucz. Kolor zastępuje kolor, a styl, który tylko kreskuje linię, zostaje.

- Styl, który mówi coś więcej niż kolor, na przykład `critical` z szerokim obrysem, nigdy nie jest zdejmowany przez inny.
- Pozostałe znaczniki zostają.
- Element lub linia z własnym wyglądem z importu draw.io, czyli z blokami, które zapisał dla nich import, nie pokazuje próbek.

Uzupełnianie po `tag "` też proponuje te style, w deklaracji i w `style … tag`, a style linii przy linii. W przewodniku próbki pokazuje strona [Gotowe style](../guide/styles-and-themes.md#gotowe-style).
