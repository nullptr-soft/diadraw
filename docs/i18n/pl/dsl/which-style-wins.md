# Który styl wygrywa

Na wygląd elementu lub linii składa się kilka rzeczy: motyw, rodzaj i każdy blok `style`, który ich dotyczy. Każda ustawia tylko własne klucze. Gdy dwie ustawiają ten sam klucz, wygrywa ta, która w poniższej kolejności jest dalej, a w obrębie jednego kroku wygrywa późniejszy blok.

## Element

| Krok | Co działa                                                                                                                               |
| ---- | --------------------------------------------------------------------------------------------------------------------------------------- |
| 1    | Motyw                                                                                                                                   |
| 2    | Wygląd [zadeklarowanego rodzaju](your-own-kinds.md)                                                                                     |
| 3    | Bloki `*`                                                                                                                               |
| 4    | Bloki rodzaju, a pod nimi bloki rodzaju, na którym jest zbudowany                                                                       |
| 5    | Reguły znaczników motywu oprócz reguły `external`, w kolejności samego motywu. Należą do nich jego [gotowe style](predefined-styles.md) |
| 6    | Bloki znacznika                                                                                                                         |
| 7    | Bloki rodzaju ze znacznikiem                                                                                                            |
| 8    | Bloki z identyfikatorem elementu                                                                                                        |
| 9    | Bloki z identyfikatorem elementu i znacznikiem                                                                                          |

```
style * { fontColor "#334155" }          // step 3
style container { fill "#438dd5" }       // step 4
style tag "legacy" { fill "#999999" }    // step 6: a legacy container is grey
style shop.db { fill "#fee2e2" }         // step 8: shop.db is pink, legacy or not

model {
  shop = system "Shop" {
    db = container "Orders" tag "legacy"
    api = container "API" tag "legacy"
  }
}
```

`notation` w widoku zmienia w nim wygląd rodzaju z biblioteki na kroku 2, czyli tam, gdzie działa własny wygląd rodzaju: nad motywem, a pod każdym blokiem stylu.

`c4:instance` rysowana jako inny element dostaje styl tego elementu, a potem działają jej własne bloki, od kroku 4. Rodzaj zadeklarowany na podstawie instancji jest pierwszy, czyli stoi nad blokami `*`.

## Relacja

| Krok | Co działa                                                                                                                  |
| ---- | -------------------------------------------------------------------------------------------------------------------------- |
| 1    | Motyw                                                                                                                      |
| 2    | Bloki `relationship`                                                                                                       |
| 3    | Rysunek jej [rodzaju relacji](relationship-kinds.md), w notacji widoku, jeśli ją ma                                        |
| 4    | Wygląd interfejsu, na którym się kończy (zobacz [Interfejsy udostępniane i wymagane](provided-and-required-interfaces.md)) |
| 5    | Własne klucze zadeklarowanego rodzaju                                                                                      |
| 6    | Bloki rodzaju                                                                                                              |
| 7    | Reguły znaczników motywu                                                                                                   |
| 8    | Bloki znacznika                                                                                                            |
| 9    | Bloki rodzaju ze znacznikiem                                                                                               |
| 10   | Bloki z nazwą linii                                                                                                        |

Krok 3 stoi nad krokiem 2, więc blok dla wszystkich linii nie rusza trójkąta dziedziczenia.

## Gdzie działają reguły motywu

Motyw to najniższa warstwa wyglądu rysunku. Leży pod wyglądem rodzaju, także zadeklarowanego, pod kolorami rodzaju z biblioteki i pod blokami `style` samego dokumentu. Wyżej stoją tylko jego reguły znaczników, oprócz reguły `external`.

- Wewnątrz motywu reguły działają w kolejności dokumentu: `*`, rodzaj, znacznik, rodzaj ze znacznikiem, a bliższy rodzaj wygrywa.
- Reguły motywu idą po regułach motywu, który on rozszerza, więc spośród dwóch równie szczegółowych wygrywa jego własna.
- `fill`, `stroke` i `fontColor` motywu to kolory elementu, które zastępuje każdy blok `style` i wygląd rodzaju. Nie dotyczy to jego reguł znaczników.
- Etykieta narysowana poza kształtem, na płótnie, ma kolor `labelText`, chyba że dokument ustawia `fontColor`. Taka jest etykieta ludzika, aktora i etykieta pod ikoną.

### Reguły znaczników motywu

Reguły znaczników motywu, oprócz reguły `external`, działają na etapie znaczników w kolejności dokumentu: na kroku 5 dla elementu i na kroku 7 dla linii.

| Stoją | Czym                                                                                                          |
| ----- | ------------------------------------------------------------------------------------------------------------- |
| Nad   | Wyglądem rodzaju, także własnymi kolorami rodzaju z biblioteki, oraz blokami `*` i blokami rodzajów dokumentu |
| Pod   | Blokami znaczników dokumentu i blokami, które podają ten element lub tę linię                                 |

Dlatego `style container { fill … }` nie zasłania niebieskiego kontenera, a własny `style tag "blue"` dokumentu zmienia jego styl.

- Reguły motywu dla rodzaju ze znacznikiem, na przykład `style process tag "blue"`, też działają na tym etapie.
- Między sobą zachowują kolejność motywu, więc wewnątrz motywu nadal wygrywa bardziej szczegółowa.
- Wszystkie działają przed blokami znaczników dokumentu.
- Pozostałe reguły motywu, w tym reguła `external`, zostają w warstwie motywu, pod każdym blokiem dokumentu.

## W motywie `drawio`

W dokumencie z motywem `drawio` kroki od bloków znaczników do końca tabeli są własnym stylem draw.io danego elementu lub linii:

| Element lub linia                              | Jak wygląda rysunek                                                                                          |
| ---------------------------------------------- | ------------------------------------------------------------------------------------------------------------ |
| Z blokiem znacznika lub rodzaju ze znacznikiem | Tak jak w draw.io, z białym wypełnieniem i czarnym obrysem, tam gdzie te bloki i bloki z nazwą nic nie mówią |
| Bez takiego bloku                              | Z wyglądem motywu, bez względu na to, co zmienia blok z nazwą                                                |

Chodzi o motyw dokumentu: `theme drawio` w widoku zmienia tylko kolory i czcionki tego widoku.
