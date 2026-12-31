# Importowanie biblioteki

Dokument wymienia każdą bibliotekę, której używa, w wierszu `import`. Potem zapisuje nazwy z tej biblioteki z jej aliasem:

```
import "c4"
import "cloud-icons@^2.1" as icons

style gateway { shape icons:gateway }

model {
  web = c4:browserapp "Web shop"
  gateway = component "Gateway"
  web -> gateway
}
```

## Wiersz import

Import zapisuje się jako `import "<name>[@<range>]" [as <alias>]`. Importy stoją przed modelem: import zapisany niżej też jest czytany, a `diadraw format` przenosi go na górę.

| Część        | Co mówi                                                     |
| ------------ | ----------------------------------------------------------- |
| `<name>`     | Biblioteka, na przykład `c4` lub `@acme/cloud-shapes`       |
| `@<range>`   | Wersje, które pasują, jako [zakres wersji](#zakresy-wersji) |
| `as <alias>` | Nazwa, pod którą dokument zapisuje nazwy z biblioteki       |

Bez `as` aliasem jest ostatni człon nazwy biblioteki. Każdy ciąg znaków, których identyfikator nie może zawierać, staje się jednym `_`, więc `@acme/cloud-shapes` zapisuje się jako `cloud_shapes`.

Aliasów dotyczą dwie reguły:

- Alias oznacza w dokumencie jedną bibliotekę. Drugi `import` z tym samym aliasem to błąd.
- Aliasem nie może być `tag` ani `relationship`. To słowa kluczowe selektora, więc żadna reguła stylu nie mogłaby wskazać rodzajów takiej biblioteki.

To samo słowo kluczowe czyta inny plik modelu. Ciąg, który kończy się na `.draw`, wskazuje plik, a każdy inny bibliotekę: zobacz [Modele w kilku plikach](../dsl/models-in-several-files.md).

Dawny wiersz `use` to błąd, który pokazuje, jaki `import` napisać.

## Nazwy z biblioteki w dokumencie

| Zapis                     | Gdzie                   | Co wskazuje                              |
| ------------------------- | ----------------------- | ---------------------------------------- |
| `shape <alias>:<shape>`   | W bloku stylu           | Kształt lub kształt złożony z biblioteki |
| `<id> = <alias>:<kind>`   | W modelu                | Rodzaj elementu, który dodaje biblioteka |
| `-[<alias>:<kind>]->`     | W linii modelu          | Rodzaj relacji z biblioteki              |
| `theme <alias>:<name>`    | W dokumencie lub widoku | Motyw z biblioteki                       |
| `notation <alias>:<name>` | W widoku                | Notację z biblioteki                     |

Dokumentacja języka ma rozdział o każdym z nich:

- [Rodzaje elementów z bibliotek](../dsl/library-element-kinds.md)
- [Rodzaje relacji](../dsl/relationship-kinds.md)
- [Style i motywy](../dsl/styles-and-themes.md)
- [Notacje](../dsl/notations.md)

Kształt, który mówi, jaki rodzaj rysuje, można zapisać także jako rodzaj: zobacz [Kształt, który jest też rodzajem](../dsl/library-element-kinds.md#kształt-który-jest-też-rodzajem).

### Nazwy, których nie znaleziono

Nazwy nie da się znaleźć, gdy jej biblioteka nie jest zainstalowana albo nie ma takiego kształtu lub rodzaju. Diagram i tak jest rysowany:

| Nie znaleziono | Element jest rysowany jako  |
| -------------- | --------------------------- |
| Kształtu       | Zwykły kształt jego rodzaju |
| Rodzaju        | Prostokąt                   |

Każdy taki przypadek to ostrzeżenie w `diadraw check`, w `diadraw render` i w edytorze.

## Zakresy wersji

Zakres mówi, które wersje biblioteki pasują. Zakresy zapisuje się w semver: `^1`, `~1.2`, `1.x`, `>=1.2 <2`, `1.2 - 1.6`, `^1 || ^2` albo jedna dokładna wersja. Bez zakresu pasuje każda wersja.

| Biblioteka | Co ustala jej wersję                                                                                        |
| ---------- | ----------------------------------------------------------------------------------------------------------- |
| Wbudowana  | Jest dostarczana z aplikacją, więc zapisuje się ją bez zakresu: `import "uml"`                              |
| Na dysku   | Przypina ją plik blokady, który zapisuje [`diadraw lib add`](commands.md), albo zakres, który sam napiszesz |

Aplikacje, uzupełnianie i importy zawsze zapisują bibliotekę wbudowaną bez zakresu. [Wyszukiwanie biblioteki](resolution.md) mówi, którą wersję dostaje import.
