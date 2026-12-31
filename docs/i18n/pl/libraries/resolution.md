# Wyszukiwanie biblioteki

Dla każdego `import` DiaDraw musi znaleźć bibliotekę, którą on wskazuje. Szuka w trzech miejscach, w tej kolejności, i bierze pierwsze, które ma pasującą wersję:

| Kolejność | Gdzie szuka          | Jaką wersję bierze                                                     |
| --------- | -------------------- | ---------------------------------------------------------------------- |
| 1         | Plik blokady         | Tę, którą `diadraw-lock.json` przypina dokładnie dla tego `name@range` |
| 2         | Pamięć podręczna     | Najwyższą, która mieści się w zakresie                                 |
| 3         | Biblioteki wbudowane | Najwyższą, która mieści się w zakresie                                 |

Nic tutaj nie korzysta z sieci.

## Plik blokady

Plik blokady to najbliższy `diadraw-lock.json`: w folderze dokumentu albo w folderze powyżej. Zapisuje go [`diadraw lib add`](commands.md).

Przypięcie dotyczy `name@range` w takiej postaci, w jakiej zapisuje je dokument, i działa tylko wtedy, gdy pamięć podręczna lub biblioteki wbudowane mają przypiętą wersję. Weźmy plik blokady, który przypina `team-shapes@^0.1.0` do 0.1.0, i pamięć podręczną, która ma też 0.1.1:

| Dokument importuje   | Dostaje | Ponieważ                                                         |
| -------------------- | ------- | ---------------------------------------------------------------- |
| `team-shapes@^0.1.0` | 0.1.0   | Plik blokady przypina to `name@range`                            |
| `team-shapes@^0.1`   | 0.1.1   | Nie ma dla niego przypięcia, więc najwyższa z pamięci podręcznej |

## Pamięć podręczna

Pamięć podręczna to folder, który zawiera po jednej paczce JSON na wersję biblioteki. Jest nim `$DIADRAW_CACHE`, a jeśli go nie ustawiono, `$XDG_CACHE_HOME/diadraw/libraries`, a w ostateczności `~/.cache/diadraw/libraries`.

Wypełniają ją `diadraw lib add` i `diadraw lib install`, a `diadraw lib list` pokazuje, co zawiera: zobacz [Polecenia diadraw lib](commands.md).

## Biblioteka, której nie znaleziono

Biblioteka, której nie ma w żadnym z trzech miejsc, nie jest pobierana, tak samo jak ta, której pliku nie da się tam odczytać. Dokument dostaje ostrzeżenie, które mówi, co uruchomić:

| Przypadek                                                       | Ostrzeżenie                                                                                                                                       |
| --------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------- |
| Nie ma tam żadnej wersji biblioteki                             | Library nope is not installed; run `diadraw lib add nope@^1`                                                                                      |
| Są tam wersje, ale żadna nie mieści się w zakresie              | No installed version of c4 matches ^2 (have 1.0.0); run `diadraw lib add`                                                                         |
| Wersja mieści się w zakresie, ale jej pliku nie da się odczytać | Version 0.1.0 of team-shapes is installed, but DiaDraw cannot read its file; add the library again from its folder or file with `diadraw lib add` |

Reszta dokumentu jest rysowana tak, jak mówi rozdział [Nazwy, których nie znaleziono](importing.md#nazwy-których-nie-znaleziono).

## Które aplikacje czytają plik blokady i pamięć podręczną

| Aplikacja                                          | Jakie ma biblioteki                               |
| -------------------------------------------------- | ------------------------------------------------- |
| CLI                                                | Z pliku blokady, z pamięci podręcznej i wbudowane |
| Rozszerzenie VS Code, jego podgląd i serwer języka | Te same                                           |
| Aplikacja internetowa i aplikacja na komputer      | Wbudowane                                         |
