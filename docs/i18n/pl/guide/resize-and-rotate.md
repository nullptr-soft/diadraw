# Zmiana rozmiaru i obracanie

Prostokąt na płótnie możesz powiększyć lub zmniejszyć w każdym widoku, a obrócić w każdym oprócz diagramu sekwencji. Każda zmiana to jeden wiersz w widoku, więc dotyczy tylko jego: ten sam element może być duży w widoku szczegółów i mały w przeglądzie.

```diadraw example
model {
  web = container "Web app"
  db = database "Orders"
  web -> db "writes"
}

view checkout {
  include *
  size web 220, 90
  rotate db -15
}
```

| Aby                                         | Zrób to                                                       | Co dostaje widok      |
| ------------------------------------------- | ------------------------------------------------------------- | --------------------- |
| Zmienić rozmiar prostokąta                  | Przeciągnij jeden z uchwytów w jego rogach                    | `size web 220, 90`    |
| Przywrócić prostokątowi jego własny rozmiar | Kliknij dwukrotnie uchwyt w rogu albo wybierz **Size to fit** | brak `size` dla niego |
| Obrócić prostokąt                           | Przeciągnij okrągły uchwyt przy jego prawym górnym rogu       | `rotate db -15`       |

Uchwyty widać, gdy zaznaczony jest dokładnie jeden prostokąt, w aplikacji internetowej i w aplikacji na komputer.

## Zmiana rozmiaru

Zaznacz jeden prostokąt, a w każdym rogu pojawi się mały kwadratowy uchwyt. Przeciągnij jeden z nich: przeciwległy róg zostaje na miejscu, a nad prostokątem widać nowy rozmiar.

| Podczas przeciągania    | Co się dzieje                                                                          |
| ----------------------- | -------------------------------------------------------------------------------------- |
| Bez żadnego klawisza    | Róg podąża za wskaźnikiem. Gdy widać [siatkę](grid.md), trafia na nią                  |
| Z klawiszem **Shift**   | Prostokąt zachowuje proporcje: szerokość i wysokość zmieniają się razem, poza siatką   |
| Prostokąt robi się mały | Zatrzymuje się na 10 × 10 albo na całym kroku siatki, gdy ją widać i krok jest większy |

Zmiana rozmiaru z Shift idzie za tym z dwóch wymiarów, w którym wskaźnik żąda większej zmiany. Rozmiary to liczby całkowite, więc proporcja jest zachowana z dokładnością do jednostki.

### Gdzie zapisywany jest rozmiar

| Widok                                                                      | Co zapisuje puszczenie                                                                      |
| -------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------- |
| Rozmieszczany automatycznie (`layered`, `tree`, `grid`, `radial`, `force`) | `size web 220, 90`. Układ rozmieszcza resztę wokół niego, więc prostokąt może się przesunąć |
| Diagram sekwencji                                                          | `size web 220, 90`, rozmiar nagłówka uczestnika                                             |
| [Widok o stałym układzie](fixed-views.md)                                  | Rozmiar trafia do własnego wiersza prostokąta: `pin web at 40, 60 size 220, 90`             |

### Zmiana rozmiaru kontenera

Rozmiar kontenera, czyli prostokąta, w którym są inne, możesz zmienić w każdym widoku. Jego `size` to najmniejszy rozmiar, jaki zajmuje:

- Nigdy nie jest mniejszy niż jego dzieci i odstępy wokół nich.
- Miejsce, które zyskuje, przybywa z prawej i u dołu, więc dzieci zostają na swoich miejscach pod nazwą.
- Rozmiar nie większy niż dzieci w żadnym z wymiarów niczego nie zmienia.

Płótno nie zostawia takiego rozmiaru. Zmniejszenie kontenera poniżej jego dzieci niczego nie zapisuje i usuwa rozmiar, który miał.

Zmiana może też sprawić, że dzieci potrzebują w obu wymiarach więcej miejsca, niż daje `size`, na przykład gdy dodasz lub powiększysz prostokąt. Usuwa ona wtedy `size` z widoku, w którym jesteś, a jedno cofnięcie go przywraca.

Wpisany przez Ciebie rozmiar, który niczego nie zmienia, jest wymieniony nad płótnem, wśród wskazówek układu, których nie dało się spełnić. Kliknij go tam, aby przejść do jego wiersza.

Wyjątkiem jest kontener z `pin` w widoku o stałym układzie: przyjmuje dokładnie podany rozmiar, nawet mniejszy niż jego dzieci.

## Dopasowanie prostokąta do zawartości

Aby cofnąć zmianę rozmiaru i wrócić do rozmiaru, którego wymagają etykieta i kształt prostokąta, dopasuj go:

| Gdzie                                              | Co zrobić                                                         |
| -------------------------------------------------- | ----------------------------------------------------------------- |
| Na prostokącie                                     | Kliknij dwukrotnie jeden z uchwytów w jego rogach                 |
| Pasek menu                                         | **Diagram ▸ Size to fit** (⌥⌘= na Macu, Ctrl+Alt+= gdzie indziej) |
| Menu prawego przycisku albo **⋯** obok zaznaczenia | **Size to fit**                                                   |
| Pasek obok kilku zaznaczonych prostokątów          | **Size to fit**                                                   |

Polecenie działa na wszystkie zaznaczone prostokąty naraz i cofa się w jednym kroku.

Dopasowanie usuwa rozmiar z tekstu i nie zapisuje nowego, więc prostokąt odtąd podąża za zawartością: zmień jego nazwę, a urośnie lub zmaleje.

| Prostokąt                                                       | Co zmienia się w tekście                                                          |
| --------------------------------------------------------------- | --------------------------------------------------------------------------------- |
| W widoku rozmieszczanym automatycznie lub w diagramie sekwencji | Jego wiersz `size` znika                                                          |
| W widoku o stałym układzie                                      | Zachowuje miejsce: `pin web at 40, 60 size 220, 90` staje się `pin web at 40, 60` |
| Kontener w widoku o stałym układzie                             | Tak samo zachowuje miejsce i jest tak duży, jak wymaga tego jego zawartość        |
| Kontener w innym widoku                                         | Jego wiersz `size` znika i kontener znów obejmuje swoje dzieci                    |
| Prostokąt bez własnego rozmiaru                                 | Nic: już jest dopasowany                                                          |

## Obracanie

Zaznaczony prostokąt ma tuż przy prawym górnym rogu okrągły uchwyt. Przeciągnij go wokół prostokąta: prostokąt obraca się o tyle, o ile wskaźnik obejdzie jego środek, a kąt widać nad nim podczas przeciągania.

| Co              | Jak działa                                                                                                   |
| --------------- | ------------------------------------------------------------------------------------------------------------ |
| Kąt             | Przyciąga się do wielokrotności 15°, gdy jest bliżej niż 5° od niej, a poza tym do pełnych stopni            |
| Puszczenie      | Zapisuje `rotate db -15`: stopnie zgodnie z ruchem wskazówek zegara, więc ujemne obracają w przeciwną stronę |
| Powrót do pionu | Obrócenie prostokąta z powrotem do 0° usuwa wiersz                                                           |

Etykieta obraca się razem z kształtem. Linie dochodzą do obróconego obrysu, a układy automatyczne zostawiają miejsce na obrócony kształt, więc długi prostokąt postawiony na sztorc zajmuje tyle miejsca co wysoki.

### Obracanie kontenera

Kontener ma ten sam uchwyt i obraca się w całości wokół środka swojego prostokąta. Oto co robi z nim `rotate shop 30`:

| Część                                                | Co się z nią dzieje                                                               |
| ---------------------------------------------------- | --------------------------------------------------------------------------------- |
| Jego tytuł, dzieci, ich porty i linie między nimi    | Obracają się razem z nim. Rozmieszczenie w środku zostaje takie jak przed obrotem |
| Linia do czegoś na zewnątrz                          | Jest rysowana tam, gdzie wypada dziecko                                           |
| Tekst na liniach oraz notatki, teksty i ramki widoku | Zostają w pionie                                                                  |
| Dziecko z własnym `rotate`                           | Jego obrót dodaje się do obrotu kontenera                                         |

Dziecko obrócone o 30° w kontenerze obróconym o 45° jest rysowane pod kątem 75° i taki kąt pokazuje jego uchwyt.

Zawartość możesz dalej układać. Prostokąt podąża za wskaźnikiem, gdy go przeciągasz lub zmieniasz jego rozmiar, także do kontenera i z niego, i tak samo zachowują się zgięcia linii.

Tekst podaje, gdzie wszystko jest przed obrotem, więc jego liczby mogą się zmieniać w innym kierunku, niż idzie wskaźnik. Z klawiszem Option (Alt) prostokąt ustawia się względem boków samego kontenera: w kontenerze obróconym o 90° prostokąt upuszczony na prawo od innego jest `above` niego.

### Wskazówki w obróconym kontenerze

| Wskazówka                                                                      | Co się z nią dzieje                       |
| ------------------------------------------------------------------------------ | ----------------------------------------- |
| `pin … at` dziecka                                                             | Mówi, gdzie dziecko jest przed obrotem    |
| `via` linii, której oba końce są w środku                                      | Mówi, gdzie linia zgina się przed obrotem |
| `via` linii do czegoś na zewnątrz                                              | Mówi, gdzie linia zgina się na rysunku    |
| `align`, `order` lub `pin … below …` między czymś w środku a czymś na zewnątrz | Nie jest spełniana                        |

Wskazówka, której nie da się spełnić, jest wymieniona nad płótnem, tak jak rozmiar kontenera, który niczego nie zmienia.

### Czego nie można obrócić

Te elementy nie mają okrągłego uchwytu, a `rotate` dla nich jest tak samo wymieniony nad płótnem:

- uczestnik diagramu sekwencji;
- tor, inna grupa narysowana wokół tego, co ma w `in`, albo łuk narysowany w poprzek linii;
- port lub wiersz tabeli osobno;
- element zawierający inne, leżący wewnątrz ośmiu obróconych.

Eksport do draw.io i BPMN rysuje każdy element w pionie.

## Co dzieje się z tekstem

| Zmiana                                  | Co zostaje zapisane                                                                      |
| --------------------------------------- | ---------------------------------------------------------------------------------------- |
| `size` lub `rotate`, który już tam jest | Zmieniany w miejscu, z zachowaniem komentarza za nim i nazwy tak, jak ją wpisano         |
| Nowy `size` lub `rotate`                | Dodawany za innymi wierszami widoku, z pełną nazwą elementu, na przykład `shop.web`      |
| Przesunięcie prostokąta                 | Nigdy nie zmienia jego `size` ani `rotate`                                               |
| Liczby                                  | Rozmiary to liczby całkowite. Kąty mają najwyżej jedną dziesiątą stopnia, od -180 do 180 |
