# Kształty i kształty złożone

Kształt to rysunek z identyfikatorem, zapisany pod `shapes` w [manifeście](manifest.md):

```json
"shapes": {
  "gateway": {
    "label": "API gateway",
    "category": "Edge",
    "kind": "component",
    "svg": "shapes/gateway.svg",
    "keywords": ["api", "ingress"]
  },
  "queue": { "label": "Queue", "svg": "shapes/queue.svg", "kind": "queue" },
  "store": { "label": "Store", "base": "cylinder", "kind": "database" }
}
```

Kształt nadaje elementowi blok stylu:

```
style gw { shape team:gateway }
```

Kształt, którego biblioteka nie ma, to ostrzeżenie. Z `team:gatway` w tym bloku:

```text
style gw: no shape "team:gatway" in its library
```

## Klucze kształtu

| Klucz                  | Co mówi                                                                                                                                                       |
| ---------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `svg`                  | Rysunek: [Pole svg kształtu](#pole-svg-kształtu)                                                                                                              |
| `base`                 | [Kształt podstawowy](../dsl/base-shapes.md) do narysowania, gdy kształt nie ma własnego rysunku                                                               |
| `viewBox`              | Współrzędne rysunku, dla znaczników `svg` bez elementu `<svg>`                                                                                                |
| `width`, `height`      | Rozmiar rysunku. Bez nich jest to rozmiar podany w SVG                                                                                                        |
| `labelPosition`        | `inside` rysuje nazwę elementu na rysunku. Każda inna wartość, albo jej brak, umieszcza ją pod spodem. To nie jest klucz stylu o tej samej nazwie             |
| `label`                | Jego nazwa na liście kształtów. Bez niej identyfikator zapisany jak tytuł, wielkimi literami na początku słów                                                 |
| `category`, `keywords` | Grupa, w której jest na liście, i dodatkowe słowa do wyszukiwania: [Edytor internetowy](where-libraries-show-up.md#edytor-internetowy)                        |
| `kind`                 | Rodzaj elementu, który rysuje, przez co kształt jest też rodzajem: [Rodzaje w manifeście](kinds.md#kształty-które-są-rodzajami-i-rodzaje-o-zmienionej-nazwie) |
| `facts`                | Fakty tego rodzaju: [Fakty w manifeście](facts.md#gdzie-deklaruje-się-fakty)                                                                                  |

Kształt bez `svg` i bez `base` rysuje się jako prostokąt, a `lib build` przed nim ostrzega. Nie zgłasza za to klucza, którego kształt, kształt złożony ani część nie mają.

`kind` kształtu wskazuje własny rodzaj biblioteki, jeśli ma ona rodzaj o tej nazwie. W innym razie wskazuje rodzaj wbudowany. To samo dotyczy kształtu złożonego.

## Pole svg kształtu

| Co zawiera `svg`                     | Jak jest odczytywane                                                      |
| ------------------------------------ | ------------------------------------------------------------------------- |
| Tekst z elementem `<svg`             | Jako sam rysunek                                                          |
| Inny tekst, który zaczyna się od `<` | Jako znaczniki, włożone w `<svg>` z `viewBox` kształtu albo z `0 0 48 48` |
| Każdy inny tekst                     | Jako ścieżka pliku SVG w folderze biblioteki                              |

`lib build` odczytuje rysunek, oczyszcza go i wkłada do paczki ([Paczki i oczyszczanie](bundles.md)). Zatrzymuje się na rysunku, którego nie może użyć:

```text
team-shapes: error: shapes.gateway.svg: Cannot read shapes/gatway.svg
team-shapes: error: shapes.gateway.svg: Not an SVG with a viewBox or size
```

## Biblioteka otwarta

Niektóre zestawy ikon mają więcej nazw, niż da się wymienić w manifeście. `open` przyjmuje każdą nazwę kształtu i każdy taki kształt rysuje jako jeden kształt podstawowy:

```json
"open": { "base": "image" }
```

Bez `base` tym kształtem jest `image`. Kształt, który biblioteka wymienia, i tak rysuje się według własnego wpisu.

Biblioteki `plantuml-` dostarczane z DiaDraw są otwarte: każda przyjmuje nazwy z jednego z zestawów ikon PlantUML. Zapisują też pod `open` klucz `kind`, którego dziś nic nie czyta.

Nazwa z biblioteki otwartej to kształt, a nie rodzaj. `x = icons:anything "X"` to ostrzeżenie, które każe zapisać rodzaj i blok stylu.

## Kształty złożone

Kształt złożony to kształt narysowany z innych kształtów. Dokument podaje jego nazwę tak samo jak nazwę kształtu.

```json
"composites": {
  "gateway_with_queue": {
    "width": 120,
    "height": 48,
    "parts": [
      { "shape": "gateway", "x": 0, "y": 0, "width": 48, "height": 48 },
      { "shape": "queue", "x": 72, "y": 0, "width": 48, "height": 48 }
    ]
  }
}
```

| Klucz                           | Co mówi                                                                                             |
| ------------------------------- | --------------------------------------------------------------------------------------------------- |
| `width`, `height`               | Wymiary kształtu złożonego. Potrzebne są oba                                                        |
| `parts`                         | Kształty, z których jest narysowany, każdy z `shape`, `x`, `y`, `width` i `height` w tych wymiarach |
| `kind`                          | Rodzaj elementu, który dodaje dla niego lista kształtów                                             |
| `label`, `category`, `keywords` | Jak u kształtu                                                                                      |

`shape` części to kształt tej biblioteki albo `dep:shape` z [zależności](manifest.md#zależności). Nie może to być kształt złożony. Kształt złożony nie może też mieć identyfikatora, który ma już kształt.

Część potrzebuje kształtu z `svg`. Część, której kształt ma tylko `base`, jak `store` z przykładu, nie trafia na rysunek i nic o tym nie informuje.
