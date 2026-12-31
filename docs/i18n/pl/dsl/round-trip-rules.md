# Zasady ponownego zapisu

Pięć zasad mówi, jak tekst przechodzi przez edycję na płótnie lub import:

| Zasada                                                             | Co mówi                                                                                                                                                                                                           |
| ------------------------------------------------------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **1. Odczyt bez strat**                                            | Drzewo zachowuje komentarze i odstępy                                                                                                                                                                             |
| **2. Zmiany treści stają się poprawkami tekstu**                   | Dodanie, zmiana nazwy lub przełączenie na płótnie zmienia najmniejszy fragment tekstu we właściwym miejscu                                                                                                        |
| **3. Zmiany geometrii stają się wskazówkami, a nie współrzędnymi** | Przeciągnięcie zapisuje `pin`, `align` lub `order` (w widoku warstwowym, za pierwszą lub ostatnią warstwę, `pin … first` lub `last`), oprócz przeciągnięcia do kontenera lub z niego, gdzie element ustawia układ |
| **4. Swobodne elementy też są w tekście**                          | Notatki, teksty, ramki, legendy i strzałki między nimi należą do widoku: `note`, `text`, `box`, `legend` oraz `memo -> api`                                                                                       |
| **5. Import zamiast zgodności**                                    | PlantUML, Mermaid, Structurizr i draw.io są importowane do modelu. DiaDraw nie czyta ich składni wprost                                                                                                           |

Reszta tego rozdziału mówi, co druga i trzecia zasada oznaczają dla każdego rodzaju edycji. Swobodne elementy opisuje rozdział [Notatki i dekoracje](decorations-and-connectors.md).

## Przełączanie linii

Przełączenie linii zmienia tylko przeniesiony koniec. Jest on zapisywany jako najkrótsze odwołanie, które prowadzi do nowego elementu z miejsca deklaracji relacji, albo od najwyższego poziomu (`.db`), gdy żadne inne nie prowadzi.

`route` zapisane przez końce linii dostaje jej nowe końce, a nazwana relacja zachowuje identyfikator i swoje `route name`. Identyfikatory pochodne są tworzone od nowa, więc relacje równoległe mogą zmienić numery. `from` lub `to` trasy dla przeniesionego końca znika, a z nim trasa, która nic więcej nie mówi.

Kroki opisuje [Przełączanie linii](../guide/relationships.md#przełączanie-linii) w przewodniku użytkownika.

## Edycja właściwości

### Właściwości elementu

Edycja właściwości elementu w panelu Properties (rodzaj, etykieta, `classifier`, `tag`, `description`, `prop`) zmienia tylko te klauzule, które się zmieniły. Pole **Shape** i ustawienia pod **Appearance** edytują blok, który podaje element z nazwy.

| Wartość, która jest | Co się z nią dzieje                              |
| ------------------- | ------------------------------------------------ |
| Zmieniona           | Jest zastępowana tam, gdzie ją zapisano          |
| Wyczyszczona        | Jest usuwana                                     |
| Nowa                | Jest dopisywana po ostatniej klauzuli deklaracji |

Komentarze, kolejność klauzul i treść elementu zostają więc takie, jakie były (zobacz [Edycja właściwości na płótnie](../guide/element-properties.md)).

### Właściwości relacji

Etykietę relacji, `classifier`, `->` i jej rodzaj, `tag` i `prop` edytuje się tak samo. Jej styl to blok, który podaje ją z nazwy, a linia bez nazwy najpierw dostaje nazwę (zobacz [Linia nazwana za Ciebie](references-and-diagnostics.md#linia-nazwana-za-ciebie)).

Nowa nazwa jest zapisywana jako `name = ` przed linią (a gdy nazwę wyczyścisz, ten zapis znika). Każde `route` linii idzie za tą zmianą:

- Nowa nazwa trafia do trasy.
- Trasa zapisana przez nazwę, która znika, jest zapisywana przez końce linii.

### Bloki stylu i motywy

Bloki stylu i motywy edytowane z płótna działają tak samo, wpis po wpisie:

| Co jest edytowane                    | Co dzieje się w tekście                     |
| ------------------------------------ | ------------------------------------------- |
| Zmieniona wartość                    | Jest zapisywana na nowo w tym samym miejscu |
| Usunięty klucz                       | Jego wpis jest usuwany                      |
| Nowy klucz                           | Jest dopisywany do swojego bloku            |
| Nowy blok lub nowa instrukcja motywu | Trafia obok innych tego samego rodzaju      |

Dwie zmiany dotyczą zadeklarowanego motywu jako całości:

- Nowa nazwa zmienia tylko to jedno słowo: w deklaracji, w każdej instrukcji `theme` i w każdym `extends`, które go wskazuje. Nazwa, której używa już jakieś `theme` lub `extends`, choć nic jej nie deklaruje, jest odrzucana.
- Usunięcie motywu usuwa jego deklarację razem z komentarzami w środku i na końcu jej wiersza. Komentarze nad nią zostają. Każde `theme` i `extends`, które wskazuje ten motyw, wskazuje potem motyw, który on rozszerza. Gdy żadnego nie rozszerza, ta instrukcja lub klauzula znika, a widok, który przejąłby wtedy motyw dokumentu, dostaje `theme default`. Gdy w jakimś miejscu nie ma potem żadnego znanego motywu, znikają też instrukcje, które usunięta przesłaniała. Motyw bez zamykającego `}` nie jest usuwany.

Zobacz [Style i motywy na płótnie](../guide/styles-and-themes.md).

### Rodzaje

Także [rodzaj zadeklarowany w dokumencie](your-own-kinds.md) jest edytowany z płótna wpis po wpisie: zmieniona podstawa, kształt, klucz lub przegródka jest zapisywana na nowo w tym samym miejscu, także przegródka z nową nazwą, usunięty wpis znika, a nowy trafia na koniec bloku rodzaju. Nowy rodzaj trafia za pozostałe.

- Nowa nazwa zmienia tylko to jedno słowo: w deklaracji, w elementach i liniach tego rodzaju, w rodzajach na nim opartych, w blokach stylu dla niego i w tych instrukcjach widoków, które wybierają elementy według niego. Nazwa, której coś w tekście używa już jako rodzaju, choć nic jej nie deklaruje, jest odrzucana.
- Usunięcie rodzaju usuwa jego deklarację razem z komentarzami w środku i na końcu jej wiersza oraz bloki stylu dla niego, także te w motywach. Komentarze nad nią zostają. Elementy, linie i rodzaje, które go wskazują, wskazują potem jego podstawę, a linia rodzaju opartego na `relationship` jest zapisywana jako zwykła.
- Rodzaj nie jest usuwany, gdy jakiś widok wybiera według niego elementy (widok pokazałby wtedy inne), gdy elementy mają wiersze w przegródce, którą deklaruje tylko on, ani gdy mają go elementy, a on nie jest oparty na niczym albo jest oparty na `note` (tym stać się nie mogą).
- Przegródki w nowej kolejności nie są przenoszone: tekst jest drukowany od nowa, bez komentarzy.

Zobacz [Własne rodzaje we właściwościach](../guide/styles-and-themes.md#własne-rodzaje).

## Edycja kroków scenariusza

Kroki scenariusza edytowane w panelu **Steps** lub na płótnie widoku sekwencji zmieniają tylko wiersze tych kroków, których dotyczy edycja:

- Zmieniony krok jest zapisywany na nowo w swoim wierszu i zachowuje wcięcie oraz komentarz na końcu.
- Nowy krok to osobny wiersz.
- Przeniesiony krok zabiera ze sobą komentarze nad nim.

Gdy blok nie ma każdego kroku w osobnym wierszu (na przykład zawiera ramkę w jednym wierszu albo komentarz blokowy), jest zapisywany w całości od nowa, bez komentarzy w środku, a aplikacja o tym mówi. Zobacz [Edycja kroków diagramu sekwencji](../guide/scenario-steps.md).

Dwie zmiany dotyczą scenariusza jako całości:

- Zmieniony tytuł zmienia tylko tekst w cudzysłowie po `scenario`. Tytuł pusty lub równy nazwie scenariusza nie jest zapisywany.
- Usunięcie scenariusza usuwa jego deklarację i każdy jego widok, razem z komentarzami w środku i na końcu ich wierszy. Komentarze nad nimi zostają. Usunięcie jest odrzucane, dopóki w deklaracji jest błąd albo jednemu z widoków brakuje `}`, bo mogą wtedy zawierać wiersze, których nie ma w modelu.

## Przenoszenie elementu do innego kontenera

Przeniesienie elementu na płótnie do innego kontenera wycina jego deklarację i zapisuje ją na końcu treści nowego kontenera albo bloku modelu. Razem z nią idzie komentarz na końcu jej wiersza oraz wiersze komentarza lub komentarz blokowy tuż nad nią.

### Odwołania

| Odwołanie, które                                                                                                | Co się z nim dzieje                                                                                                                                          |
| --------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Wskazuje element lub coś w nim, jest zapisane w jego wnętrzu albo zostałoby teraz przesłonięte przez jego nazwę | Jest zapisywane na nowo jako najkrótsze odwołanie, które prowadzi do celu z miejsca, w którym stoi, albo od najwyższego poziomu, gdy żadne inne nie prowadzi |
| Nadal prowadzi do celu                                                                                          | Zostaje bez zmian                                                                                                                                            |

Zmiana nazwy i nowy element tak samo zapisują na nowo odwołania, które przesłoniłaby ich nazwa.

Gdy tekstu nie da się tak zmienić na miejscu (bo widok wskazuje scenariusz wewnątrz elementu), przeniesienie jest odrzucane i DiaDraw nie zapisuje na nowo całego pliku. Zobacz [Przenoszenie prostokąta do kontenera](../guide/moving.md#przenoszenie-prostokąta-do-kontenera).

### Wskazówki

W nowym kontenerze element ustawia układ, więc w każdym widoku, który rysował element w starym miejscu, znikają wskazówki, które go tam ustawiały:

- Jego `pin`.
- Każdy `pin` między nim lub tym, co zawiera, a tym, co zostało na miejscu.
- Ich nazwy w `align` lub `order`, które wskazuje też coś, co zostało.

Wiersze `pin … at` tego, co element zawiera, zostają, bo liczą się od jego rogu. Zmieniają się tylko wiersze o samym elemencie. Widoki sekwencji zachowują swoje.

| Widok `layout fixed`             | Co robi                                                                                                                                                    |
| -------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Ten, w którym upuszczono element | Przypina element                                                                                                                                           |
| Każdy inny                       | Zapisuje rozmiar z `pin` elementu jako `size` i traci punkty zgięcia linii między tym, co element zawiera, bo były poprowadzone wokół jego dawnego miejsca |

## Wiersz z błędem

Wiersz z błędem zachowuje swój błąd.

- Znika w całości razem z blokiem, w którym stoi (scenariusz z takim wierszem nie jest usuwany), albo gdy jego instrukcja dotyczy tylko tego, co edycja usuwa lub ukrywa.
- W innych przypadkach zmieniają się w nim tylko nazwy: tego, czemu edycja zmienia nazwę, co przenosi, usuwa lub ukrywa.

## Zmiany, które są odrzucane

Przeniesienie, którego nie da się zapisać na miejscu, jest odrzucane, jak wyżej. Tak samo:

- Każda inna edycja, po której tekst nie mówiłby tego, co ona robi, na przykład element, który przesłania nazwę linii wskazanej w trasie widoku.
- W tekście z błędem edycja, którą da się wykonać tylko przez zapisanie całego pliku na nowo. Komunikat podaje wiersz i błąd do poprawienia.
- W każdym tekście edycja, która dodałaby błąd.
- Edycja, która zmieniłaby coś z importu, bo tego nie zapisuje się w tym pliku. Komunikat podaje plik, który to deklaruje (zobacz [Modele w kilku plikach](models-in-several-files.md)).

## Przeciąganie

Przeciągnięcie wzdłuż własnej warstwy prostokąta zapisuje `order` z prostokątami, które minął, i tym, obok którego teraz stoi:

- Zachowuje przypięcia wzdłuż kierunku układu i wyrównania wzdłuż warstwy.
- Usuwa prostokąt z innych wierszy `order` oraz z `align` w poprzek warstwy.
- Trafia do ostatniego `order`, które wymieniało prostokąt, jeśli jest w nim na to miejsce.

Zobacz [Ustawianie względem sąsiadów](../guide/moving.md#ustawianie-względem-sąsiadów).

Wyjątkiem jest notatka, tekst lub legenda oraz ramka ustawiona w punkcie. Są rozmieszczane po ułożeniu układu, więc przeciągnięcie przypina je własnym `at X, Y` albo przyłącza notatkę, tekst lub legendę upuszczoną na element (zobacz [Notatki i dekoracje](decorations-and-connectors.md#na-płótnie)).
