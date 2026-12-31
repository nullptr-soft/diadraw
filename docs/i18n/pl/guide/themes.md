# Motywy na płótnie

**Motyw** wybiera tło, czcionki i kolory, od których zaczyna każdy rodzaj. Możesz wybrać wbudowany motyw dla całego dokumentu lub jednego widoku, a z dowolnego z nich zrobić własny. Każdy wybór trafia do tekstu.

```diadraw example
theme blueprint

model {
  customer = person "Customer"
  shop = system "Shop"
  bank = system "Bank" tag "external"
  customer -> shop "orders from"
  shop -> bank "charges cards at"
}
```

O blokach stylu, które zmieniają wygląd rodzaju, znacznika lub jednego elementu, mówi strona [Style i motywy na płótnie](styles-and-themes.md). Wszystkie klucze motywu zawiera [opis języka DSL](../dsl/your-own-themes.md).

## Wybór motywu

Kliknij puste miejsce płótna. Gdy nic nie jest zaznaczone, panel Properties pokazuje dokument.

| Aby                                 | Zrób to                                                                    | W tekście               |
| ----------------------------------- | -------------------------------------------------------------------------- | ----------------------- |
| Ustawić motyw dokumentu             | W sekcji **General** wybierz lub wpisz nazwę w polu **Theme**              | `theme ocean`           |
| Wrócić do motywu `default`          | Wyczyść **Theme**                                                          | Instrukcja znika        |
| Dać temu widokowi własny motyw      | W sekcji **Advanced** wybierz lub wpisz nazwę w polu **This view's theme** | `theme forest` w widoku |
| Przywrócić widokowi motyw dokumentu | Wyczyść **This view's theme**, które pokazuje wtedy **Document default**   | Instrukcja widoku znika |

Oba pola wymieniają motywy wbudowane i zadeklarowane w dokumencie. Motyw z biblioteki wpisz z jej aliasem, na przykład `acme:corporate`.

**View ▸ Appearance…** ma krótszą listę, **Diagram theme**. **Light** usuwa instrukcję `theme` dokumentu, a **Dark** zapisuje `theme dark`. Trzecia pozycja pokazuje inny motyw, gdy dokument go wybiera.

### Notacja tego widoku

**This view's notation**, także w sekcji **Advanced**, rysuje w tym widoku rodzaje biblioteki w inny sposób: wybór `er:chen` zapisuje w widoku `notation er:chen`. Pole wymienia notacje bibliotek, które importuje dokument, a puste pokazuje **Library default**. Zobacz [Notacje](../dsl/notations.md).

## Wbudowane motywy

Każdy motyw ustawia własne tło, więc diagram wygląda tak samo w jasnej i ciemnej aplikacji oraz w eksportowanym pliku. Każdy motyw po `mono` zapewnia każdej etykiecie kontrast co najmniej 4,5:1 z tym, na czym leży.

| Motyw       | Tło    | Wygląd                                                                              |
| ----------- | ------ | ----------------------------------------------------------------------------------- |
| `default`   | jasne  | Stalowa szarość i niebieski; motyw wszystkich widoków, dopóki nie wybierzesz innego |
| `dark`      | ciemne | Kolory domyślne na ciemnej, łupkowej stronie                                        |
| `mono`      | jasne  | Czerń na bieli z szarymi wypełnieniami, do druku                                    |
| `ocean`     | jasne  | Cyjan i morski na bladej, niebieskobiałej stronie                                   |
| `forest`    | jasne  | Szmaragdowe zielenie na delikatnej, zielonobiałej stronie                           |
| `sunset`    | jasne  | Ciepłe pomarańcze i róż na kremowej stronie                                         |
| `lavender`  | jasne  | Fiolety na liliowobiałej stronie                                                    |
| `sand`      | jasne  | Ziemiste brązy i kamienne szarości na ciepłej, beżowej stronie                      |
| `graphite`  | jasne  | Neutralne szarości z błękitnym akcentem, do dokumentów technicznych                 |
| `pastel`    | jasne  | Inny delikatny pastel dla każdego rodzaju, z ciemnym tekstem                        |
| `vivid`     | jasne  | Inny nasycony kolor dla każdego rodzaju, z białym tekstem                           |
| `contrast`  | jasne  | Czerń na bieli z mocnymi wypełnieniami i większym tekstem, dla dostępności          |
| `blueprint` | ciemne | Białe linie na błękicie planów technicznych                                         |
| `midnight`  | ciemne | Fiolet i fuksja na prawie czarnej stronie w odcieniu indygo                         |
| `aurora`    | ciemne | Morski i fiolet na ciemnej, morskiej stronie                                        |
| `ember`     | ciemne | Pomarańcz i czerwień na ciemnobrązowej stronie                                      |
| `terminal`  | ciemne | Fosforyzująca zieleń na czerni                                                      |
| `drawio`    | jasne  | Ustawienia domyślne draw.io, czerń na bieli, Helvetica 12px                         |

Własny motyw może zaczynać od dowolnego z nich: `theme brand extends blueprint { … }`.

### Motyw draw.io

Diagram zaimportowany z draw.io wybiera `drawio`. Bloki, które zapisał import, są pod nim własnym wyglądem każdego elementu, a diagram jest rysowany tak jak w draw.io, w każdym widoku. W widoku `theme drawio` zmienia tylko jego kolory i czcionki; zobacz [Diagramy zaimportowane z draw.io](../dsl/drawio-diagrams.md#motyw-drawio).

## Własny motyw

Wpisz w **Theme** lub **This view's theme** nazwę, która nie jest jeszcze motywem, na przykład `night`. DiaDraw deklaruje go za Ciebie na podstawie motywu, który on zastępuje, i wybiera:

```
theme night extends dark {}

theme night
```

Gdy widok jest rysowany z motywem zadeklarowanym w dokumencie, sekcja **Advanced** pokazuje ten motyw jako **Theme night**, w czterech częściach:

| Część          | Co zmienia                                                 |
| -------------- | ---------------------------------------------------------- |
| **Name**       | Nazwę motywu, jedno słowo, którego nie ma żaden inny motyw |
| **Extends**    | Motyw, od którego zaczyna. Puste pole oznacza `default`    |
| **Theme keys** | Klucze samego motywu: tło, czcionki i kilka innych kolorów |
| **Rules**      | Reguły `style` motywu, dla rodzajów i znaczników           |

Motywów wbudowanych i pochodzących z bibliotek nie można zmieniać wprost, co podaje sekcja **Advanced**. Utwórz własny motyw, który taki rozszerza. Motyw z importowanego pliku przemianowuje się i usuwa w tym pliku.

### Zmiana nazwy i usuwanie motywu

Aby zmienić nazwę motywu, wpisz inne słowo w polu **Name**. Nową nazwę przejmują wszystkie widoki, wszystkie inne motywy i instrukcja `theme` dokumentu, które go wymieniają.

**Remove theme**, pod regułami, usuwa z tekstu deklarację motywu. To, co go używało, bierze w zamian motyw, który on rozszerza, więc diagram zachowuje jak najwięcej swojego wyglądu:

| Usuwany motyw                        | Zastępuje go    |
| ------------------------------------ | --------------- |
| `night extends dark`                 | `dark`          |
| `night`, który niczego nie rozszerza | Motyw `default` |

Panel pokazuje motyw, z którym rysowany jest widok. Aby zmienić nazwę innego albo go usunąć, najpierw wybierz go dla widoku. Jedno **Undo** cofa zmianę nazwy lub usunięcie we wszystkich miejscach, których dotyczyły.

### Klucze motywu

Każdy klucz ma swoją nazwę, na przykład **Font family**, **Small text size** i **Boundary text**. Wskaż nazwę, aby zobaczyć jej klucz w tekście, na przykład `fontFamily`. Co koloruje każdy klucz, mówi [opis języka DSL](../dsl/your-own-themes.md#klucze-motywu).

| Klucz                                 | Jego pole                                                                   |
| ------------------------------------- | --------------------------------------------------------------------------- |
| Kolor, na przykład **Background**     | Przycisk koloru z gotową paletą i z **Custom…** dla dowolnego innego koloru |
| **Font family** i dwa rozmiary tekstu | Pole tekstowe                                                               |

Klucz, którego motyw nie ustawia, pokazuje **Inherited**: pochodzi z motywu, który ten rozszerza. **×** obok przycisku koloru usuwa klucz, więc motyw wraca do tamtej wartości. Klucze, których panel nie wymienia, zostają.

### Reguły

**Rules** to lista taka jak [bloki stylu](styles-and-themes.md#bloki-stylu) dokumentu, z jednym wierszem na każdą regułę motywu. Wybierz lub wpisz selektor wiersza, otwórz wiersz znakiem **▸**, aby zmienić klucze, a usuń go znakiem **−**.

| Reguła może podawać                                   | Reguła nie może                             |
| ----------------------------------------------------- | ------------------------------------------- |
| `*`, rodzaj, znacznik, `relationship`, rodzaj relacji | Wskazywać jednego elementu ani jednej linii |
| Dowolny klucz stylu oprócz `shape`                    | Ustawiać kształtu                           |

`fontColor` osoby koloruje jej etykietę tylko wtedy, gdy `shape` rysuje ją jako wypełniony prostokąt. Etykieta ludzika leży na płótnie, jak każda etykieta poza kształtem (aktora, pod ikoną), i jest rysowana kolorem `labelText`.

## Wygląd płótna

**Appearance** w tym samym panelu oraz okno **View ▸ Appearance…** zmieniają sposób, w jaki płótno pokazuje diagram:

| Ustawienie           | Co robi                                                                       | W tekście                    |
| -------------------- | ----------------------------------------------------------------------------- | ---------------------------- |
| **Canvas workspace** | Rozjaśnia lub przyciemnia płótno wokół diagramu albo dopasowuje je do edytora | Nic: pamięta to aplikacja    |
| **Show kind text**   | Gdy jest odznaczone, żaden element nie podaje rodzaju obok nazwy              | `style * { kindText false }` |
| **Preview export**   | Otwiera okno eksportu                                                         | Nic                          |

Gdy **Show kind text** jest odznaczone, `[Container: Java]` widać jako `[Java]`. Ponowne zaznaczenie usuwa ten blok, a blok stylu dla rodzaju lub elementu nadal może włączyć lub wyłączyć ten tekst tylko dla nich.

Kolory eksportowanego pliku zmieniają tylko motyw i style diagramu. **View ▸ Theme** to jasny lub ciemny wygląd samej aplikacji i nie zmienia żadnego diagramu.

Zmiany w tych polach działają tak, jak mówi strona o stylach w części [Zatwierdzanie zmian](styles-and-themes.md#zatwierdzanie-zmian), a tekst zmienia się tak mało, jak się da: zobacz [Co się dzieje z tekstem](styles-and-themes.md#co-dzieje-się-z-tekstem).
