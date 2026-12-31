# Adnotacje w widoku

Widok może mieć rzeczy, które należą do niego, a nie do modelu:

| Adnotacja | Czym jest                                              |
| --------- | ------------------------------------------------------ |
| Notatka   | Uwaga obok elementu lub we własnym miejscu             |
| Tekst     | Wiersz tekstu, na przykład tytuł                       |
| Ramka     | Kreskowana ramka wokół kilku elementów                 |
| Legenda   | Lista tego, co rysuje widok                            |
| Strzałka  | Linia od jednej z nich do elementu lub do innej z nich |

Są rysowane tylko w widoku, w którym je zapisano, a elementy i relacje modelu nic o nich nie wiedzą. Wiersze, które zapisują, opisują [Notatki i dekoracje](../dsl/decorations-and-connectors.md) oraz [Strzałki do dekoracji i od nich](../dsl/decoration-arrows.md).

Ramka to uwaga do jednego obrazu. Aby zebrać kształty razem w modelu, z obrysem grupy w każdym widoku, [zgrupuj je](grouping.md).

## Dodawanie

W aplikacji internetowej i w aplikacji na komputer **Add shape** wymienia pierwsze cztery pod **Annotate**, za **Common shapes**. Znajdzie je też wyszukiwanie „note”, „box” i tak dalej. Kliknięcie dodaje adnotację do widoku na płótnie i zaznacza ją, jako jedną zmianę, którą cofa Undo.

| Kliknij, gdy zaznaczono           | Co zapisuje i dokąd trafia adnotacja                                                         |
| --------------------------------- | -------------------------------------------------------------------------------------------- |
| **Note**, jeden element           | `note "Note" right of lint`, obok elementu i połączona z nim kreskowaną linią                |
| **Note**, nic lub kilka           | `note "Note" at 587, 136`, lewym górnym rogiem na środku tego, co pokazuje płótno            |
| **Box**, jeden element lub więcej | `box "Box" around lint unit e2e`, wokół nich                                                 |
| **Box**, nic                      | `box "Box" at 587, 136 size 240, 160`, w tym samym miejscu, o wymiarach 240 na 160 jednostek |
| **Text**                          | `text "Text"`, nad rysunkiem                                                                 |
| **Legend**                        | `legend`, na prawo od rysunku                                                                |

Widok, którego tekst jeszcze nie zapisuje, na przykład `default` w modelu bez bloku `view`, jest przy tym zapisywany razem z nowym wierszem.

## Edycja

Zaznacz na płótnie notatkę, tekst, ramkę, legendę lub strzałkę i otwórz [panel Properties](panels.md#panel-properties). Pokazuje własne pola adnotacji pod **In this view only**:

| Pole                                                | Dla czego                                | Co zapisuje                                                                 |
| --------------------------------------------------- | ---------------------------------------- | --------------------------------------------------------------------------- |
| **Text**                                            | Notatka, tekst i ramka                   | Tekst po słowie, które ją nazywa                                            |
| **Name**                                            | Wszystkie pięć                           | `note memo "Retries twice"`: tak nazywa ją strzałka, która do niej prowadzi |
| **Place**                                           | Notatka, tekst, legenda                  | `below`, `above`, `left of`, `right of`, `at` albo nic                      |
| **Attached to** (**Beside** dla tekstu lub legendy) | Adnotacja umieszczona przy boku elementu | Element, przy którym leży                                                   |
| **Goes around**                                     | Ramka                                    | `around lint unit`                                                          |
| **Appearance**                                      | Wszystkie pięć                           | [Jej wygląd](#wygląd-adnotacji)                                             |

Każda zmiana to jedna zmiana jej wiersza w tekście, którą cofa Undo.

Pusta etykieta ramki znika (`box around lint unit e2e`), bo ramka jej nie potrzebuje. Notatka lub tekst zachowuje swoją treść, gdy zostawisz pole puste.

**Name** obrysowuje nazwę, której nie może przyjąć, i mówi dlaczego:

- ma ją inna adnotacja widoku;
- ma ją element;
- jest to słowo, które mówi, gdzie leży ramka lub legenda, na przykład `around` lub `below`, albo jak duża jest legenda (`size`).

Nowa nazwa trafia też do strzałek, które kończą się na adnotacji. Dopóki takie są, adnotacja nie może stracić nazwy.

### Gdzie leży

| **Place**                       | Gdzie jest adnotacja                                                                                      |
| ------------------------------- | --------------------------------------------------------------------------------------------------------- |
| Where it fits                   | Tekst nad rysunkiem, notatka lub legenda na prawo od niego                                                |
| Below, Above, Left of, Right of | Po tej stronie elementu z pola poniżej, i przesuwa się razem z nim; notatka ma do niego linię             |
| At a place of its own           | Tam, gdzie jest teraz narysowana, dopóki jej nie [przeciągniesz](#przesuwanie-zmiana-rozmiaru-i-usuwanie) |

Strona dotyczy na początku elementu, który jest najbliżej adnotacji, a pole poniżej wybiera dowolny inny z tych, które rysuje widok. Adnotacja wszędzie zachowuje [swój rozmiar](#zmiana-rozmiaru-adnotacji).

**Goes around** wymienia elementy ramki. Wpisz nazwę lub ją wybierz, aby dodać element, i użyj ×, aby go usunąć.

Gdy zniknie ostatni, ramka zostaje na miejscu, jako zapisana z `at 587, 136 size 240, 160`. Dodanie elementu znów ustawia ją wokół niego.

### Wygląd adnotacji

| Pole                                           | Dla czego                 |
| ---------------------------------------------- | ------------------------- |
| Kolor **Line**, **Line width**, **Line style** | Wszystkie pięć            |
| **Opacity**                                    | Wszystkie pięć            |
| **Fill**, **Text colour**, **Size**, **Style** | Wszystkie oprócz strzałki |
| **Rounded**                                    | Tekst, ramka i legenda    |
| **Align**, **Vertical**                        | Notatka i tekst           |
| **Start**, **End**: grot na każdym końcu       | Strzałka                  |

Każdy rodzaj ma pola, które zmieniają jego rysunek. **Style** to pogrubienie, kursywa i podkreślenie: etykieta ramki jest zawsze pogrubiona, a tekst legendy może mieć tylko kursywę.

Ramka i strzałka są kreskowane, a rogi ramki zaokrąglone, chyba że zmienisz to: **Solid** zapisuje `dashed false`. Tekst nie ma obramowania, dopóki nie ma koloru **Fill** lub **Line**, a grubość, styl i rogi dotyczą tego obramowania.

Pole, którego nie ustawiono, pokazuje **Default** i narysowaną wartość. Przycisk obok ustawionego (**↶**) przywraca je, a **Clear style** przywraca wszystkie. To, co ustawisz, jest zapisywane w bloku `{ … }` tego wiersza, tylko w tym widoku:

```
note "Retries twice" right of lint { fill "#ffe0e0" bold true }
box "Checks" around lint unit { dashed false strokeWidth 2 }
```

Notatka powtórzona w kilku widokach to osobny wiersz w każdym z nich i zmiana jednej nie zmienia pozostałych.

## Przesuwanie, zmiana rozmiaru i usuwanie

| Aby                                   | Zrób to                             | Tekst                                                        |
| ------------------------------------- | ----------------------------------- | ------------------------------------------------------------ |
| Przesunąć notatkę, tekst lub legendę  | Przeciągnij                         | Jej wiersz dostaje `at` i miejsce: `legend at 500, 72`       |
| Przesunąć ramkę zapisaną z `at`       | Przeciągnij                         | Zmienia się jej `at`                                         |
| Przyłączyć notatkę, tekst lub legendę | Przeciągnij ją na element           | Jej wiersz dostaje stronę: `legend right of e2e`             |
| Przesunąć ramkę zapisaną z `around`   | Przesuń elementy, a pójdzie za nimi | Zostaje bez zmian                                            |
| Zmienić rozmiar                       | Przeciągnij jeden z jej rogów       | Jej wiersz dostaje rozmiar: `legend at 500, 72 size 240, 90` |
| Usunąć                                | Zaznacz ją i naciśnij Delete        | Traci jej wiersz i strzałki, które się na niej kończą        |

Notatka przeciągnięta na puste miejsce nie jest już przyłączona do elementu: `right of lint` staje się `at` z miejscem, a kreskowana linia znika. To, co przeciągasz, wyrównuje się z [siatką](grid.md) i [prowadnicami](alignment-guides.md), tak jak prostokąt.

### Przyłączanie do elementu

Przeciągnij notatkę, tekst lub legendę tak, aby wskaźnik był nad elementem. Element ma obrys, jeden z jego boków jest zaznaczony, a etykieta mówi, dokąd trafi notatka: **right of Lint**. Puść, a notatka stanie po tej stronie i odtąd będzie się przesuwać z elementem.

| Gdzie jest wskaźnik                                                    | Puszczenie                                       |
| ---------------------------------------------------------------------- | ------------------------------------------------ |
| Nad elementem                                                          | Przyłącza ją do boku, ku któremu jest wskaźnik   |
| Na brzegu elementu, w którym narysowano inne                           | Przyłącza ją do tego boku zewnętrznego elementu  |
| Nad portem                                                             | Przyłącza ją do portu, na zewnątrz jego elementu |
| Głębiej w takim elemencie albo nad pustym miejscem                     | Kładzie ją tam                                   |
| Gdziekolwiek, z klawiszem **⌘** (**Ctrl** w systemach Linux i Windows) | Kładzie ją tam, także na elemencie               |

Aby przenieść notatkę na inną stronę jej elementu, upuść ją na nim jeszcze raz, bliżej tej strony. Jeśli narysowano tam coś innego, notatka staje dalej od elementu.

### Zmiana rozmiaru adnotacji

Zaznaczona notatka, tekst lub legenda, a także ramka we własnym miejscu, ma uchwyt w każdym rogu. Przeciągnij jeden tak, jak przeciąga się [uchwyt prostokąta](resize-and-rotate.md#zmiana-rozmiaru): **Shift** zachowuje proporcje. Gdy widać siatkę, róg trafia na nią, a przy adnotacji obok elementu rozmiar to całe jej kroki.

| Adnotacja                      | Co zapisuje puszczenie                                                                |
| ------------------------------ | ------------------------------------------------------------------------------------- |
| Leży we własnym miejscu        | `note "Retries twice" at 40, 60 size 200, 80`. Przeciwległy róg zostaje               |
| Leży po stronie elementu       | `note "Retries twice" right of lint size 200, 80`. Jest znów ustawiana po tej stronie |
| Leży tam, gdzie się mieści     | `text "Checks" size 300, 40`. Jest tam ustawiana na nowo                              |
| Jest ramką zapisaną z `around` | Nic: nie ma uchwytów, bo jest tak duża, jak wymagają tego jej elementy                |

Tekst notatki zawija się na jej szerokości. Aby notatka, tekst lub legenda znów miała rozmiar swojej treści, kliknij dwukrotnie róg albo wybierz **Size to fit** w menu **Diagram** (⌥⌘= na Macu, Ctrl+Alt+= gdzie indziej). To usuwa rozmiar z jej wiersza.

## Rysowanie strzałki

Zaznaczona notatka, tekst, ramka lub legenda ma po prawej okrągły uchwyt. Przeciągnij go na element albo na inną adnotację, aby narysować do niej strzałkę. Aplikacja nadaje adnotacji nazwę, jeśli jej nie ma, i zapisuje strzałkę w widoku:

```
note note1 "Retries twice" right of lint
note1 -> e2e
```

Przeciągnięcie uchwytu elementu na adnotację rysuje strzałkę w drugą stronę (`e2e -> note1`).

| Aby                          | Zrób to                                                            |
| ---------------------------- | ------------------------------------------------------------------ |
| Zaznaczyć strzałkę           | Kliknij blisko jej linii                                           |
| Przenieść jeden z jej końców | Przeciągnij uchwyt na tym końcu na inny element lub inną adnotację |
| Zmienić jej wygląd           | Ustaw jej [Appearance](#wygląd-adnotacji) w panelu Properties      |
| Usunąć ją                    | Naciśnij Delete                                                    |

## Uwaga w każdym widoku

Uwaga, która należy do modelu i jest widoczna w każdym widoku, który ją obejmuje, to element, a nie notatka: komentarz z notacji, na przykład `uml:comment` lub `bpmn:annotation`.
