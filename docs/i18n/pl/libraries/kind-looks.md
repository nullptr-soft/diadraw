# Jak rysowany jest rodzaj

Klucze rodzaju nadają jego elementom wygląd. Każda sekcja mówi, co dokument może na ten wygląd nałożyć.

| Klucze                        | Co dają                                            |
| ----------------------------- | -------------------------------------------------- |
| `shape`, `base`               | Rysunek z biblioteki albo kształt podstawowy       |
| `fill`, `stroke`, `fontColor` | Kolory rodzaju                                     |
| `style`                       | Klucze stylu elementu, z którymi rysuje się rodzaj |
| `width`, `height`             | Rozmiar jego elementów                             |
| `factStyles`                  | Klucze stylu, które dodaje fakt                    |
| `drawing`                     | Notacja złożona z części biblioteki                |

## Kształt i obrys

| Klucz   | Czym rysuje elementy rodzaju                                                |
| ------- | --------------------------------------------------------------------------- |
| `shape` | Rysunkiem z biblioteki, z rozmiarem i etykietą jak przy odwołaniu `shape`   |
| `base`  | Kształtem podstawowym modułu rysującego, takim jak `hexagon` lub `cylinder` |

Gdy są oba, `base` jest obrysem: układ przycina do niego linie, a eksport go rysuje.

`shape` w bloku stylu ma pierwszeństwo. Kształt podstawowy zastępuje tam i rysunek, i obrys.

Rysunek z biblioteki zastępuje tylko rysunek: obrys zostaje ten z rodzaju. [Kształt, który jest rodzajem](kinds.md#kształty-które-są-rodzajami-i-rodzaje-o-zmienionej-nazwie), wnosi obrys tego rodzaju.

Rodzaj bez żadnego z nich rysuje się jak rodzaj, na którym jest zbudowany: zobacz [Rodzaj zbudowany na innym](kinds.md#rodzaj-zbudowany-na-innym).

## Kolory

`fill`, `stroke` i `fontColor` to własne kolory rodzaju, tak jak u rodzaju zadeklarowanego. Element kolorują trzy rzeczy, a każda rysuje się na poprzedniej:

1. Reguły motywu: jego reguła dla rodzaju, a także reguła dla `tag "external"`.
2. Kolory rodzaju.
3. Bloki stylu dokumentu.

## Klucze stylu

`style` zawiera klucze stylu elementu, z którymi rysuje się rodzaj, pod blokami stylu dokumentu.

| Rodzaj                | Jego `style`    | Co daje           |
| --------------------- | --------------- | ----------------- |
| Interfejs z `uml`     | `fontStyle 0`   | Zwykłą nazwę      |
| Węzeł końcowy z `uml` | `strokeWidth 4` | Jego obwódkę      |
| Pula i tor z `bpmn`   | `horizontal 0`  | Nazwę wzdłuż boku |

Resztę notacji UML i BPMN moduł rysujący i eksport rysują według nazwy rodzaju w jego bibliotece: wypełnione węzły czynności, typy BPMN. Tak samo rysują zygzak linii link z biblioteki flowchart. Nie ma więc znaczenia, jaki alias dokument nadaje bibliotece.

## Rozmiar

`width` i `height`, podane razem, to rozmiar, w jakim rysują się jego elementy, gdy widok żadnego nie ustawia: `size a 40, 40` ma pierwszeństwo. Lizak z biblioteki `uml` ma 24 × 24.

Rozmiar mówi też, jak rysuje się rodzaj zbudowany na `port` (`"kind": "port"`):

| Rodzaj portu                                         | Jego elementy                                |
| ---------------------------------------------------- | -------------------------------------------- |
| Ma rozmiar                                           | Symbol na krawędzi właściciela, z nazwą obok |
| Nie ma rozmiaru, a jego kształt jest inny niż `port` | Kształt z nazwą w środku                     |

Piny z biblioteki `uml` rysują się na pierwszy sposób.

## Wygląd, który dodaje fakt

`factStyles` podaje klucze stylu elementu, które fakt dodaje do wyglądu rodzaju. Działają, gdy element podaje ten fakt i nie jest on `false`, a bloki stylu mają przed nimi pierwszeństwo. `"factStyles": { "key": { "fontStyle": "4" } }` podkreśla nazwę atrybutu klucza.

## Rysunek z części

`drawing` składa notację rodzaju z części biblioteki (`parts`), według faktów, które podają jego elementy.

| Klucz `drawing`   | Co mówi                                                                          |
| ----------------- | -------------------------------------------------------------------------------- |
| `width`, `height` | Pole, w którym rysowane są części                                                |
| `labelPosition`   | `inside` umieszcza nazwę w środku. Bez niego nazwa stoi pod spodem               |
| `row`             | `x`, `y` i `step`: gdzie są środki oznaczeń wzdłuż krawędzi i w jakich odstępach |
| `layers`          | Części do narysowania, po kolei                                                  |

### Warstwa

| Klucz warstwy | Co mówi                                                                                 |
| ------------- | --------------------------------------------------------------------------------------- |
| `part`        | Część do narysowania. Z `{fact}` w nazwie to część dla wartości faktu                   |
| `if`          | Rysuje warstwę tylko dla tych wartości: `{"interrupting": "false"}`, wartość albo lista |
| `unlessStyle` | Nie rysuje jej, gdy styl elementu ma tę wartość: `{"gatewayMarker": "0"}`               |
| `row: true`   | Umieszcza warstwę w rzędzie                                                             |

Z `trigger timer` `marker_{trigger}` to część `marker_timer`. Wartość, która nie ma własnej części, nie rysuje niczego. Nazwa części podaje wartość do następnego `_`, więc `marker_timer_filled` nie pasuje do `marker_{trigger}`.

W `unlessStyle` klucz typu włącz/wyłącz przyjmuje `"1"` albo `"0"`, tak jak w `style` rodzaju.

`lib build` sprawdza, czy fakty wymienione w warstwie należą do tego rodzaju albo do rodzaju, na którym jest zbudowany.

### Element z dziećmi

Element tego rodzaju, który ma dzieci, rysuje się jako granica wokół nich. Rysunek trafia do lewego górnego rogu granicy, w rozmiarze 24 × 24, a za nim stoi nazwa: tak rysuje się flaga `aws:region` i ikona `gcp:gke`. Taka ramka ma kwadratowe narożniki, chyba że jej styl mówi `rounded`.

Element nie jest tak rysowany, gdy zachodzi jedno z poniższych:

- `labelPosition` rysunku to `inside`.
- Blok stylu nadaje elementowi `shape`.
- Element ma wiersze przegródek.
