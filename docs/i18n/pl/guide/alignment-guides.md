# Prowadnice wyrównania

Podczas przeciągania prostokąt wyrównuje się z sąsiednimi. Gdy zbliży się na 6 pikseli do linii innego prostokąta, przyciąga się do niej:

| Linia przeciąganego prostokąta         | Linia innego, do której się przyciąga  |
| -------------------------------------- | -------------------------------------- |
| Lewa krawędź, środek lub prawa krawędź | Lewa krawędź, środek lub prawa krawędź |
| Góra, środek lub dół                   | Góra, środek lub dół                   |

Między wyrównanymi prostokątami biegnie wtedy cienka różowa linia, wystająca trochę poza ich końce. Mały krzyżyk oznacza miejsce, w którym każdy prostokąt dotyka linii, więc widać, które do siebie pasują.

- Linii może być widać kilka naraz: prostokąt tak szeroki jak ten nad nim wyrównuje się z lewej, na środku i z prawej.
- Zasięg przyciągania jest na ekranie taki sam przy każdym powiększeniu.
- Puszczenie zapisuje wyrównaną pozycję, jak każde przesunięcie (`pin db at 300, 80`). Zobacz [Przesuwanie elementów](moving.md).

## Co wyrównuje się z czym

| Przeciągasz                                       | Jak się wyrównuje                                                 |
| ------------------------------------------------- | ----------------------------------------------------------------- |
| Jeden prostokąt                                   | Własnym obrysem, a gdy jest obrócony, obrysem obróconego kształtu |
| Kilka zaznaczonych prostokątów albo grupę         | Prostokątem, który otacza je wszystkie                            |
| Notatkę, tekst, legendę lub ramkę z miejscem `at` | Z prostokątami i z innymi dekoracjami                             |
| Prostokąt w swoim kontenerze                      | Także z krawędziami samego kontenera                              |

- Prostokąty, które przesuwają się razem, nigdy nie wyrównują się ze sobą.
- Wyrównując prostokąt z krawędzią kontenera, dajesz mu taki sam margines, jaki mają sąsiedzi.
- Prostokąt nigdy nie wyrównuje się z tym, co jest w nim.
- Z portami, wierszami tabeli oraz prostokątami narysowanymi na krawędzi innego lub na linii nic się nie wyrównuje. Przesuwają się razem z tym, do czego należą.

## Kiedy nie ma prowadnic

Prowadnice działają przy każdym zwykłym przeciąganiu w każdym widoku, z wyjątkiem tych:

| Przeciąganie                                         | Co ustawia prostokąt zamiast nich                     |
| ---------------------------------------------------- | ----------------------------------------------------- |
| Linii życia w widoku sekwencji                       | Kolejność linii życia                                 |
| Prostokąta w drodze do kontenera lub z niego         | Układ. Widok `layout fixed` pokazuje wtedy prowadnice |
| Z klawiszem Option (Alt w systemach Windows i Linux) | Układ, który ustawia prostokąt względem sąsiadów      |

## Razem z siatką

Gdy widać siatkę, prowadnica wygrywa na osi, na której wyrównuje, a na drugiej nadal działa siatka. Wyrównanie z prostokątem leżącym poza siatką stawia na tej osi poza nią także Twój. Zobacz [Siatka](grid.md).

## Wyłączanie prowadnic

Trzymaj Command (Ctrl w systemach Windows i Linux) podczas przeciągania, aby upuścić prostokąt dokładnie tam, gdzie go puścisz, bez wyrównywania do prowadnic i siatki.

Aby wyłączyć prowadnice na stałe, wybierz **View ▸ Snap to guides**. Tak jak siatka, jest to ustawienie aplikacji, a nie rysunku: niczego nie zapisuje w tekście, a DiaDraw pamięta je po ponownym uruchomieniu. Prowadnice są włączone, dopóki ich nie wyłączysz.
