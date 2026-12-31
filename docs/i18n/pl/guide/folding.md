# Zwijanie bloków w tekście

W długim diagramie łatwiej się odnaleźć, gdy część bloków jest zwinięta. Zwinięcie ukrywa wiersze bloku w panelu tekstu i nie zmienia niczego więcej.

## Zwijanie i rozwijanie

Każdy blok z kilku wierszy ma na marginesie, między numerami wierszy a tekstem, małą strzałkę: `⌄`, gdy blok jest otwarty, i `›`, gdy jest zwinięty.

| Aby                      | Zrób to                                                                         |
| ------------------------ | ------------------------------------------------------------------------------- |
| Zwinąć blok              | Kliknij jego `⌄` albo naciśnij Ctrl+Shift+[ z kursorem w jego pierwszym wierszu |
| Rozwinąć go              | Kliknij jego `›` albo `…` po jego `{` lub naciśnij w jego wierszu Ctrl+Shift+]  |
| Zwinąć wszystkie bloki   | Naciśnij Ctrl+Alt+[                                                             |
| Rozwinąć wszystkie bloki | Naciśnij Ctrl+Alt+]                                                             |

Na Macu klawisze dla jednego bloku to ⌘⌥[ i ⌘⌥].

Zwinięty blok zachowuje pierwszy wiersz, z `…` po `{`, a jego `}` podchodzi zaraz pod niego:

```
⌄ model {
›   shop = system "Shop" {…
    }
    customer -> shop "buys"
  }
```

## Co można zwinąć

- blok `model` i każdy `view`;
- element z dziećmi, na przykład system z kontenerami albo grupę;
- scenariusz i każdą ramkę w nim, na przykład `alt` i jej `else`;
- blok `style` lub `theme`.

Blok zapisany w jednym wierszu nie ma strzałki.

## Czego zwijanie nie rusza

Zwijanie zmienia tylko to, co pokazuje panel tekstu. Plik, płótno i cofanie zostają bez zmian, a kopiowanie i zapis obejmują wszystkie wiersze.

| Gdy                                          | Zwinięty blok                                 |
| -------------------------------------------- | --------------------------------------------- |
| Zmieniasz tekst wokół niego                  | Zostaje zwinięty                              |
| Cofasz lub ponawiasz zmianę                  | Zostaje zwinięty                              |
| Zaznaczasz na płótnie jeden z jego elementów | Otwiera się, aby pokazać wiersz tego elementu |

## W innych edytorach

Aplikacja na komputer i edytor makra Confluence zwijają tak samo jak aplikacja internetowa. W VS Code serwer języka DiaDraw przekazuje te same bloki zwijaniu samego edytora.
