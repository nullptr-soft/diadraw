# Siatka

Siatka pomaga ręcznie wyrównywać prostokąty. Jest rysowana za diagramem jako blade kropki, z mocniejszą kropką co piąty krok. Przy dużym oddaleniu najpierw znikają te jaśniejsze.

| Aby                      | Zrób to                                                                                                   |
| ------------------------ | --------------------------------------------------------------------------------------------------------- |
| Pokazać lub ukryć siatkę | Wybierz **View ▸ Show grid**, naciśnij ⌘' (Ctrl+') albo użyj przycisku siatki w prawym dolnym rogu płótna |
| Zmienić jej krok         | Wybierz 5, 10, 20 lub 40 w **View ▸ Grid spacing**. To też pokazuje siatkę                                |

Gdy otwierasz DiaDraw po raz pierwszy, siatka jest widoczna i ma krok 20. Potem aplikacja pamięta Twój wybór, także po ponownym uruchomieniu. Ukryj siatkę, aby przeciągać swobodnie, i pokaż ją, aby wrócić do tego samego kroku.

Siatka to ustawienie aplikacji, a nie rysunku. Jej zmiana nie dotyka tekstu diagramu ani zapisanych w nim pozycji.

## Co trafia na siatkę

Gdy widać siatkę, trafia na nią to, co robisz na płótnie:

| Co robisz                                                              | Dokąd trafia                                              |
| ---------------------------------------------------------------------- | --------------------------------------------------------- |
| Przesuwasz prostokąt                                                   | Lewy górny róg trafia do najbliższego punktu siatki       |
| Zmieniasz rozmiar prostokąta w widoku `layout fixed`                   | Przeciągany róg trafia do punktu siatki                   |
| Zmieniasz rozmiar prostokąta w innym widoku albo prostokąta obróconego | Szerokość i wysokość stają się całkowitymi krokami siatki |
| Zginasz linię w widoku `layout fixed`                                  | Punkt zgięcia trafia do punktu siatki                     |
| Przeciągasz koniec linii wzdłuż boku jej prostokąta                    | Zatrzymuje się tam, gdzie linia siatki przecina bok       |

Przesunięty prostokąt ma w swoim wierszu liczby z siatki: `pin db at 260, 240` przy kroku 20. W kontenerze punkt [liczy się od jego rogu](moving.md), więc liczby są tam z siatki tylko wtedy, gdy kontener też na niej leży.

W widokach z układem automatycznym to układ decyduje, gdzie trafi prostokąt o zmienionym rozmiarze, a zapisywany jest tylko jego `size`. Dlatego na siatkę trafia tam rozmiar.

Zobacz [Przesuwanie elementów](moving.md) oraz [Zmiana rozmiaru i obracanie](resize-and-rotate.md).

## Co na nią nie trafia

| Co robisz                                                          | Co się dzieje                                                   |
| ------------------------------------------------------------------ | --------------------------------------------------------------- |
| Ustawiasz prostokąt w jednej linii z innym                         | Na tej osi wygrywa [prowadnica wyrównania](alignment-guides.md) |
| Przenosisz prostokąt do innego kontenera                           | Umieszcza go układ, z wyjątkiem widoku `layout fixed`           |
| Zmieniasz rozmiar z klawiszem Shift, który zachowuje proporcje     | Rozmiar nie jest przyciągany                                    |
| Obracasz prostokąt                                                 | Zachowuje własne kroki co 15°                                   |
| Przeciągasz z klawiszem Option (Alt w systemach Windows i Linux)   | Prostokąt staje względem sąsiadów, tak jak ustawi go układ      |
| Przeciągasz z klawiszem Command (Ctrl w systemach Windows i Linux) | Prostokąt ląduje dokładnie tam, gdzie go puścisz                |

W widoku `layout fixed` przeciągnięcie z klawiszem Option nadal zapisuje `pin … at`. Upuszcza prostokąt dokładnie tam, gdzie go puścisz, poza siatką.
