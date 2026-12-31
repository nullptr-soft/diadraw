# Samouczki w aplikacji

**Help ▸ Tutorials** zawiera listę samouczków. Każdy uczy jednej rzeczy w kilku małych zmianach, w około dwie minuty, na własnym diagramie do ćwiczeń. Pasek na dole okna podaje po jednym zadaniu i mówi, kiedy jest wykonane.

| Samouczek                 | Temat                                                                                                      |
| ------------------------- | ---------------------------------------------------------------------------------------------------------- |
| **Take the tour**         | Tekst i płótno zmieniają jeden model. Zacznij tutaj                                                        |
| **One model, many views** | Dodawanie widoku, wybieranie, co pokazuje, usuwanie prostokąta tylko z jednego widoku                      |
| **Steer the layout**      | Zmiana kierunku układu, umieszczanie prostokąta względem sąsiadów, wybór kolejności w warstwie             |
| **Lines that say more**   | Nadawanie linii etykiety, zmiana jej strzałki i wyglądu, przenoszenie końca                                |
| **Make it yours**         | Kolorowanie rodzaju, styl według znacznika, wybór motywu                                                   |
| **Tell a story**          | Otwieranie diagramu sekwencji, dodawanie komunikatu, ustawianie kroków w kolejności, obejmowanie ich ramką |

Samouczki są częścią aplikacji, więc nie potrzebują połączenia z internetem. W VS Code ich nie ma. Znak zaznaczenia w menu wskazuje te, które są ukończone.

## Wykonywanie kroku

Samouczek otwiera swój diagram do ćwiczeń w miejsce otwartego diagramu, a najpierw pyta o zgodę, jeśli ten ma niezapisane zmiany.

Obwódka wskazuje to, czego dotyczy krok, na przykład słowo w tekście, prostokąt na płótnie lub pole panelu Properties.

Krok jest wykonany, gdy diagram pokazuje jego wynik, więc liczy się i wpisanie, i narysowanie. Pasek mówi wtedy, co się stało, i przytacza zapisany tekst. Przy każdym samouczku poniżej podano, co jeszcze uznają jego kroki.

## Przegląd

**Help ▸ Tutorials ▸ Take the tour** uczy DiaDraw w czterech małych zmianach. Jego diagram do ćwiczeń to klient, sklep i system płatności.

| Krok              | Co robisz                                           | Co pokazuje                                          |
| ----------------- | --------------------------------------------------- | ---------------------------------------------------- |
| Napisz            | Zmień nazwę w tekście                               | Tekst jest diagramem                                 |
| Narysuj           | Przeciągnij linię od jednego prostokąta do drugiego | Płótno pisze tekst za Ciebie                         |
| Pokieruj          | Przeciągnij prostokąt tam, gdzie ma stać            | Układ przyjmuje Twoją wskazówkę jako wiersz w widoku |
| Zajrzyj do środka | Wybierz inny widok na liście widoków                | Jeden model może mieć wiele widoków                  |

Ostatni krok przeglądu kończy się trzema możliwościami: **Keep drawing** na diagramie do ćwiczeń, otwarcie jednego z [przykładów](examples.md) lub import diagramu z innego narzędzia. Link pod nimi zaczyna następny samouczek.

### Propozycja przy pierwszej wizycie

Gdy otwierasz DiaDraw po raz pierwszy, ten sam pasek proponuje przegląd. Nic nie zaczyna się samo.

| Trafiasz                                                                                | Pasek pokazuje                                                           |
| --------------------------------------------------------------------------------------- | ------------------------------------------------------------------------ |
| Na diagram powitalny                                                                    | Zdanie, **Start the tour**, **Not now** i przycisk zamykania             |
| Przez link do udostępnionego diagramu albo przez otwarcie pliku w aplikacji na komputer | Jeden wiersz pod Twoim diagramem, **Take the tour** i przycisk zamykania |

**Not now** i przycisk zamykania zamykają propozycję, a ona nie wraca. I tak pojawia się tylko raz: przy następnej wizycie już jej nie ma, a **Help ▸ Tutorials ▸ Take the tour** jest dostępne zawsze.

Jeśli trafiasz przez link do udostępnionego diagramu, **Take the tour** pyta, zanim diagram do ćwiczeń zajmie miejsce tamtego. Link otwiera go ponownie.

## Jeden model, wiele widoków

Ten samouczek dotyczy tego, [co pokazuje widok](what-a-view-shows.md). Jego diagram do ćwiczeń to sklep z trzech części i jeden widok, który rysuje sklep jako pojedynczy prostokąt.

| Krok                            | Co robisz                                                                   | Co pokazuje                                               |
| ------------------------------- | --------------------------------------------------------------------------- | --------------------------------------------------------- |
| Dodaj widok                     | Wpisz widok sklepu i wybierz go na liście widoków                           | Drugi obraz tego samego modelu                            |
| Wybierz, co pokazuje            | Zmień w widoku `include **` na `include *`                                  | `include` mówi, co rysuje widok                           |
| Usuń prostokąt z jednego widoku | Kliknij **Payments** prawym przyciskiem i wybierz **Remove from this view** | Prostokąt może zniknąć z jednego widoku i zostać w modelu |

### Co jeszcze się liczy w One model, many views

| Krok                            | Można też tak                                                      |
| ------------------------------- | ------------------------------------------------------------------ |
| Dodaj widok                     | **Diagram ▸ Open inside**                                          |
| Wybierz, co pokazuje            | Sekcja **View** panelu Properties, która zapisuje wiersz `include` |
| Usuń prostokąt z jednego widoku | Usunięcie `payments` z tego wiersza                                |

## Kierowanie układem

Ten samouczek dotyczy [układów](layouts.md) i [umieszczania prostokąta względem sąsiadów](moving.md#ustawianie-względem-sąsiadów). Jego diagram do ćwiczeń to płaski sklep: sześć prostokątów w jednym widoku, które rozmieszcza DiaDraw.

| Krok                               | Co robisz                                                                            | Co pokazuje                                                                                        |
| ---------------------------------- | ------------------------------------------------------------------------------------ | -------------------------------------------------------------------------------------------------- |
| Zmień kierunek                     | Dodaj do widoku wiersz `layout direction right`                                      | Widok mówi, w którą stronę biegnie, a DiaDraw rozmieszcza wszystkie prostokąty                     |
| Umieść prostokąt względem sąsiadów | Przytrzymaj Option (Alt w Windows i Linuksie) i przeciągnij **Payments** pod **API** | Wiersz, który wymienia prostokąty, obowiązuje także wtedy, gdy diagram rośnie lub zmienia kierunek |
| Wybierz kolejność                  | Przytrzymaj ten sam klawisz i przeciągnij **Cache** za **Orders**                    | `order` mówi, jak następują po sobie prostokąty jednej warstwy                                     |

### Co jeszcze się liczy w Steer the layout

| Krok                               | Można też tak                                                                                                   | Tak się nie liczy                                                        |
| ---------------------------------- | --------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------ |
| Zmień kierunek                     | **Direction** w sekcji **View** panelu Properties. Dowolny kierunek oprócz `down`                               | Układ bez kierunku                                                       |
| Umieść prostokąt względem sąsiadów | Wpisanie `align api payments` albo dowolnego `align`, `order` lub `pin` obok prostokąta bądź na końcu przepływu | Przeciągnięcie bez klawisza: zapisuje ono `pin … at`, które podaje punkt |
| Wybierz kolejność                  | Wpisanie `order cache db`. Krok jest wykonany od razu, jeśli drugi krok zapisał `order`                         |                                                                          |

**Show me** wykonuje każde przeciągnięcie tak, jak opisuje je zadanie. Tam, gdzie takie upuszczenie zapisałoby inny wiersz, niż dotyczy krok, na przykład w widoku `layout fixed`, nie zapisuje nic, a wiersz stanu o tym mówi.

## Linie, które mówią więcej

Ten samouczek dotyczy [relacji](relationships.md), czyli linii między prostokątami. Jego diagram do ćwiczeń to sklep, który przechodzi ze starego API na nowe, z etykietą na każdej linii.

| Krok                    | Co robisz                                                              | Co pokazuje                                                    |
| ----------------------- | ---------------------------------------------------------------------- | -------------------------------------------------------------- |
| Powiedz, co robi        | Kliknij dwukrotnie etykietę `uses` i wpisz lepszą                      | Etykieta jest częścią linii w tekście                          |
| Zmień jej strzałkę      | Zmień w tekście `->` linii `api -> mailer` na `->>`                    | Strzałka mówi, co znaczy linia                                 |
| Nadaj jej własny wygląd | Zaznacz linię **writes**, wybierz **Style**, a potem **Dotted**        | Jej wygląd przechowuje nazwa linii i blok `style` o tej nazwie |
| Przenieś jej koniec     | Zaznacz linię **calls** i przeciągnij kółko przy jej grocie na **API** | W tekście zmienia się tylko koniec                             |

### Co jeszcze się liczy w Lines that say more

| Krok                    | Można też tak                                                                                                                | Tak się nie liczy                 |
| ----------------------- | ---------------------------------------------------------------------------------------------------------------------------- | --------------------------------- |
| Powiedz, co robi        | Pisanie w tekście, **Edit label** na pasku przy zaznaczonej linii albo **Label** w panelu Properties                         | Usunięcie etykiety                |
| Zmień jej strzałkę      | Dowolna inna strzałka, na przykład `<->`, albo **Arrow** w panelu Properties                                                 | **Reverse**, bo tworzy inną linię |
| Nadaj jej własny wygląd | Dowolna [zmiana wyglądu linii](line-styles.md): kolor, grubość, zakończenie albo blok `style` dla linii, której nadano nazwę |                                   |
| Przenieś jej koniec     | [Każdy z końców](reconnecting-lines.md), na dowolnym elemencie, albo wpisanie w linii innej nazwy                            |                                   |

Zadania proszą o kliknięcie etykiety linii, bo łatwiej w nią trafić niż w samą linię.

Nadanie stylu linii bez nazwy to dwie zmiany: DiaDraw najpierw nazywa linię, a potem zapisuje blok `style`. Cofanie odwraca je po jednej.

## Po swojemu

Ten samouczek dotyczy [stylów i motywów](styles-and-themes.md), czyli wyglądu diagramu. Jego diagram do ćwiczeń to sklep z dwiema bazami danych i dwoma systemami na zewnątrz, Bank i Mail. Tekst zaczyna się od bloku `style` dla znacznika `external`, który ma tylko Bank.

| Krok                        | Co robisz                                                                     | Co pokazuje                                                      |
| --------------------------- | ----------------------------------------------------------------------------- | ---------------------------------------------------------------- |
| Pokoloruj rodzaj            | Dodaj pod pierwszym blokiem wiersz `style database { fill teal }`             | Jeden blok nadaje styl wszystkim elementom rodzaju               |
| Nadaj styl według znacznika | Dodaj w tekście `tag "external"` po `"Mail"`                                  | Znacznik nadaje wybranym elementom wygląd, który do niego należy |
| Wybierz motyw               | Gdy nic nie jest zaznaczone, wybierz motyw w polu **Theme** panelu Properties | Motyw ustawia wszystko, czemu nie nadajesz stylu ręcznie         |

### Co jeszcze się liczy w Make it yours

| Krok                        | Można też tak                                                                                                                                                                                                                                            |
| --------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Pokoloruj rodzaj            | Blok dla dowolnego rodzaju, który jest na diagramie, z dowolnym kluczem. Zapisuje go **Add style block** w sekcji **Styles** panelu Properties, gdy nic nie jest zaznaczone                                                                              |
| Nadaj styl według znacznika | Dowolny znacznik, który wymienia blok `style`, na dowolnym elemencie, albo jeden z dziewięciu [gotowych stylów](styles-and-themes.md#gotowe-style), na przykład `tag "blue"`. Zapisują go pole **Tags** i próbki w sekcji **Advanced** panelu Properties |
| Wybierz motyw               | Dowolny motyw, który zmienia rysunek, wpisany jako `theme sunset` w pierwszym wierszu, albo **This view's theme** dla oglądanego widoku                                                                                                                  |

Zmiana, której nie widać na płótnie, się nie liczy. Jeśli krok nadal czeka, może to być jedna z tych:

| Krok                        | Nie liczy się                                                                                  |
| --------------------------- | ---------------------------------------------------------------------------------------------- |
| Pokoloruj rodzaj            | Blok dla znacznika lub pojedynczego elementu                                                   |
| Pokoloruj rodzaj            | Blok z ostrzeżeniem, na przykład z niedokończonym kolorem lub kluczem, którego DiaDraw nie zna |
| Nadaj styl według znacznika | Znacznik, któremu nic nie nadaje stylu                                                         |
| Nadaj styl według znacznika | Znacznik, po którym widok wybiera elementy, jak w `exclude tag "old"`                          |
| Nadaj styl według znacznika | Żaden znacznik, gdy widok ma `notation`                                                        |
| Wybierz motyw               | Nazwa, której nie ma żaden motyw. Wpisana w polu **Theme** tworzy nowy, pusty motyw            |
| Wybierz motyw               | Powrót do motywu domyślnego przez usunięcie wiersza                                            |

**Theme** jest w sekcji **General** panelu Properties. W niskim oknie trzeba czasem przewinąć panel, aby je zobaczyć.

## Opowiedz historię

Ten samouczek dotyczy [diagramów sekwencji](scenario-steps.md), czyli tego, co i w jakiej kolejności dzieje się między prostokątami. Jego diagram do ćwiczeń to zamówienie w sklepie, z jednym scenariuszem i dwoma widokami: prostokąty z liniami oraz scenariusz jako diagram sekwencji. W scenariuszu brakuje jednego komunikatu, a dwa są w złej kolejności.

| Krok                                  | Co robisz                                                                       | Co pokazuje                                                 |
| ------------------------------------- | ------------------------------------------------------------------------------- | ----------------------------------------------------------- |
| Otwórz historię                       | Wybierz **checkout** na liście widoków                                          | Widok może narysować scenariusz z modelu, krok po kroku     |
| Dodaj komunikat                       | Przeciągnij od kreskowanej linii pod **Web app** do linii pod **Customer**      | Komunikat to jeszcze jeden krok w tekście                   |
| Ustaw kolejność                       | Przeciągnij komunikat **confirm order** pod **charge card**                     | Kroki następują po sobie tak, jak są zapisane               |
| Obejmij ramką to, co może się zdarzyć | Wpisz `opt "cancelled" { customer -> web "cancel order" }` pod ostatnim krokiem | Ramka `opt` zawiera kroki, które zdarzają się tylko czasami |

### Co jeszcze się liczy w Tell a story

| Krok                                  | Można też tak                                                                                                                                 | Tak się nie liczy                                |
| ------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------ |
| Dodaj komunikat                       | Dowolny nowy komunikat między uczestnikami: narysowany, wpisany lub dodany w panelu **Steps**                                                 | Nowa etykieta lub nowy koniec starego komunikatu |
| Ustaw kolejność                       | Dowolne dwa komunikaty, które zamieniają się miejscami: przeciągnięte, przeniesione w tekście albo za pomocą **↑** i **↓** w panelu **Steps** |                                                  |
| Obejmij ramką to, co może się zdarzyć | Dowolna ramka z krokiem w środku, na przykład `loop` lub `alt`. **Add…** w panelu **Steps** dodaje pustą                                      | Pusta ramka                                      |

Ramka może zajmować kilka wierszy, po jednym kroku w każdym. W scenariuszu z komentarzami ta postać jest lepsza. Dopóki ramka stoi w jednym wierszu, zmiana na diagramie lub w panelu zapisuje kroki od nowa, bez komentarzy między nimi.

Przeciągaj od kreskowanej linii, a nie od prostokąta na jej górze: prostokąt przesuwa się na boki, co zmienia kolejność uczestników.

Krok, który potrzebuje usuniętego komunikatu lub scenariusza, proponuje **Put it back**. Dla komunikatu DiaDraw zapisuje kroki scenariusza od nowa, bez komentarzy między nimi.

Jeśli usuniesz scenariusz w tekście, a zostawisz widok, który go rysuje, tekst ma błąd, a krok czeka, aż to cofniesz albo usuniesz także ten widok.

## Pasek samouczka

Wszystkie samouczki prowadzi ten sam pasek, a jego przyciski robią w każdym to samo.

### Przyciski paska

| Przycisk           | Co robi                                                                                                                                    |
| ------------------ | ------------------------------------------------------------------------------------------------------------------------------------------ |
| **Show me**        | Wykonuje krok za Ciebie, dokładnie tak, jak zrobiłaby to Twoja własna zmiana. Jeśli w tekście jest błąd, najpierw prosi o jego poprawienie |
| **Skip step**      | Przechodzi dalej bez wykonania kroku                                                                                                       |
| **Next**           | Przechodzi dalej, gdy krok jest wykonany. Nic nie przechodzi dalej samo                                                                    |
| **Put it back**    | Pojawia się, gdy na diagramie brakuje czegoś, czego potrzebuje krok. Dodaje brakującą część i zachowuje resztę diagramu                    |
| Przycisk zamykania | Zamyka pasek. Diagram do ćwiczeń zostaje otwarty jako zwykły diagram                                                                       |

Każdy samouczek oprócz przeglądu kończy się przyciskiem **Next tutorial**, jeśli na liście jest następny, linkiem do strony przewodnika, która mówi więcej, oraz **Keep drawing**.

**Put it back** dodaje też to, co powstałoby w pominiętym kroku, gdy potrzebuje tego późniejszy krok.

Samouczek pyta, zanim zastąpi diagram z niezapisanymi zmianami albo taki, który pochodzi z linku. Reszta aplikacji działa podczas samouczka jak zwykle, a cofanie obejmuje to, co zmieniają jego przyciski.

### Przerwa i powrót

Jeśli zamkniesz pasek, wybranie tego samego samouczka w **Help ▸ Tutorials** przywraca go na kroku, na którym był przerwany, o ile diagram do ćwiczeń jest nadal otwarty. Aplikacja internetowa i pierwsze okno aplikacji na komputer przywracają pasek na tym samym kroku także po ponownym wczytaniu lub uruchomieniu.

Gdy zapiszesz diagram do ćwiczeń jako plik, staje się Twoim własnym diagramem. Samouczek trwa, dopóki go nie zamkniesz, a ponowne wczytanie lub uruchomienie już go nie przywraca.
