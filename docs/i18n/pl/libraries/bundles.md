# Paczki i oczyszczanie

Paczka to cała biblioteka w jednym pliku JSON: manifest, do którego włożono każdy rysunek i fragment. Paczkę zapisuje `diadraw lib build`, a plik `.ddlib`, który zapisuje `diadraw lib pack`, to ta sama paczka skompresowana gzipem. Oba polecenia opisują [Polecenia diadraw lib](commands.md).

## Co robi lib build

1. Sprawdza manifest i zatrzymuje się na błędzie ([Manifest](manifest.md)).
2. Czyta SVG każdego kształtu i każdej części, oczyszcza go i wkłada do paczki.
3. Wkłada do paczki tekst każdego fragmentu i sprawdza, czy fragment da się odczytać.
4. Sprawdza licencję ([Licencje](licences.md)).

Paczka zaczyna się od `"format": "diadraw-library"` i `"formatVersion": 1`. Dalej idą klucze samego manifestu.

## Co zostaje po oczyszczeniu

Plik SVG może zawierać skrypty i odnośniki do innych stron. Dlatego oczyszczanie czyta każdy rysunek według listy dozwolonych elementów i atrybutów i zapisuje go na nowo w jednej, zabezpieczonej postaci. Wszystko, czego nie ma na liście, znika.

| W rysunku                                                                                             | Co się z nim dzieje                        |
| ----------------------------------------------------------------------------------------------------- | ------------------------------------------ |
| Kształty, grupy, gradienty, desenie, ścieżki przycinania, maski, znaczniki, tekst i prymitywy filtrów | Zostają                                    |
| Skrypty, elementy `<style>`, `foreignObject` i animacje                                               | Usuwane razem z zawartością                |
| Procedury obsługi zdarzeń, na przykład `onclick`                                                      | Usunięte                                   |
| Atrybut `style`                                                                                       | Zostają tylko właściwości prezentacyjne    |
| Ciąg CSS w cudzysłowie                                                                                | Zostaje tylko w nazwie rodziny fontów      |
| Odwołanie wewnątrz rysunku: `#id` lub `url(#id)`                                                      | Zostaje                                    |
| Obraz PNG, JPEG, GIF lub WebP osadzony w `<image>`                                                    | Zostaje                                    |
| Każdy inny URL                                                                                        | Usunięty                                   |
| Odnośnik `<a>`                                                                                        | Odnośnik znika, a to, co obejmuje, zostaje |

## Identyfikatory

`lib build` dopisuje nazwę biblioteki i identyfikator kształtu przed każdym identyfikatorem w rysunku kształtu. Identyfikatory części dostają nazwę biblioteki, `part` i identyfikator części. Dzięki temu dwie ikony na jednej stronie nie kolidują.

## Oczyszczanie przy każdym rysowaniu

Paczka może pochodzić od kogokolwiek, więc DiaDraw nie ufa, że została oczyszczona. Oczyszcza każdy rysunek ponownie, gdy go rysuje, na każdej platformie.

| Co                     | Gdy rysunek jest rysowany                                               |
| ---------------------- | ----------------------------------------------------------------------- |
| Identyfikatory rysunku | Dostają drugi przedrostek, `lib-<alias>-<shape>-`                       |
| `colors` biblioteki    | Zostają tylko zwykłe kolory: od `#rgb` do `#rrggbbaa` albo nazwa koloru |

`colors` zawiera dwie listy, `fill` i `stroke`: kolory w rysunkach biblioteki, które oznaczają wypełnienie elementu i jego obrys.
