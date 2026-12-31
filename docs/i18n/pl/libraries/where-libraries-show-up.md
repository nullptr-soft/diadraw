# Gdzie widać biblioteki

Biblioteki dokumentu są używane wszędzie tam, gdzie czytany jest dokument.

| Gdzie              | Co robią tam biblioteki                                                            |
| ------------------ | ---------------------------------------------------------------------------------- |
| CLI                | `render` i `check` znajdują biblioteki dokumentu; `render` je rysuje               |
| Serwer języka      | Uzupełnia nazwy z biblioteki i ostrzega przed nazwą, której ona nie ma             |
| Edytor internetowy | **Add shape** pokazuje rodzaje, kształty i fragmenty bibliotek wbudowanych         |
| Widok              | `notation alias:name` rysuje rodzaje z biblioteki w inny sposób                    |
| Dokument lub widok | `theme alias:name` wybiera motyw z biblioteki                                      |
| Moduł rysujący     | Rysuje kształty, rodzaje i rodzaje relacji z biblioteki, które podaje mu aplikacja |

## Serwer języka

Uzupełnianie proponuje to, co mają biblioteki dokumentu:

| Po                            | Co proponuje                                                      |
| ----------------------------- | ----------------------------------------------------------------- |
| `import "`                    | Nazwy bibliotek                                                   |
| `shape`                       | Kształty z bibliotek                                              |
| Aliasie i dwukropku           | Nazwy z tej biblioteki                                            |
| `=`                           | Rodzaje z bibliotek                                               |
| `-[`                          | Rodzaje relacji z bibliotek                                       |
| Nowym wierszu w `model { … }` | Fragmenty do wstawienia, z parametrami jako polami do wypełnienia |
| `notation`                    | Notacje z bibliotek                                               |
| `theme`                       | Motywy z bibliotek                                                |

Miejsce, w którym byłoby ponad 400 propozycji, pokazuje zamiast nich alias każdej biblioteki z dwukropkiem. Nazwy pojawiają się, gdy zaczniesz pisać.

Brakująca biblioteka, nieznany kształt i nieznany rodzaj to ostrzeżenia. Tak samo notacja i motyw, których biblioteka nie ma; zgłaszają je też `diadraw check` i `diadraw render`.

## Edytor internetowy

**Add shape** otwiera listę wbudowanych rodzajów oraz rodzajów, kształtów, kształtów złożonych i fragmentów każdej biblioteki wbudowanej. Pole wyszukiwania przeszukuje je wszystkie, według nazwy i słowa kluczowego. Listę pokazuje rozdział [Dodawanie symbolu](../guide/flowcharts.md#dodawanie-symbolu).

| Co klikniesz | Co zapisuje                                       |
| ------------ | ------------------------------------------------- |
| Kształt      | Element i blok stylu, który nadaje mu ten kształt |
| Rodzaj       | Element tego rodzaju                              |
| Fragment     | Tekst fragmentu, na końcu modelu                  |

Pierwsza rzecz z biblioteki zapisuje także jej `import`. Cofnięcie usuwa tę rzecz w jednym kroku, a `import` w drugim.

### Kolejność na liście biblioteki

**Add shape** pokazuje zawartość biblioteki według kategorii. Kolejność zależy od pozycji, które nie są rodzajami: kształtów, kształtów złożonych i fragmentów.

| Pozycje, które nie są rodzajami                 | Kolejność                                                                         |
| ----------------------------------------------- | --------------------------------------------------------------------------------- |
| Każda jest w kategorii, w której są też rodzaje | Kategorie w kolejności, w jakiej po raz pierwszy wymienia je `kinds` w manifeście |
| Jakaś jest w kategorii bez rodzajów             | Kolejność silnika: najpierw kształty, potem rodzaje                               |

W pierwszym przypadku każda kategoria pokazuje swoje rodzaje w kolejności z manifestu, a potem pozostałe pozycje.

## Notacje i motywy

Widok wybiera notację z biblioteki przez `notation alias:name`. Dokument lub widok wybiera motyw z biblioteki przez `theme alias:name`. Aplikacja internetowa, aplikacja na komputer i rozszerzenie VS Code proponują notacje w panelu motywu i stylów, pod **This view's notation**.

## W programie

[Kod DiaDraw](../guide/code.md#biblioteki-w-c) wymienia, o co program wywołujący silnik pyta bibliotekę.
