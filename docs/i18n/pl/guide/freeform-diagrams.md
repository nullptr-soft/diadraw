# Diagramy swobodne

Nie każdy rysunek ma swoją notację. Gdy potrzebujesz szkicu, planu pokoju lub slajdu, ustaw prostokąty tam, gdzie chcesz, i nadaj im wygląd, jaki lubisz. W widoku jest `layout fixed`, więc nic nie przesuwa się samo.

```diadraw example
style idea {
  fill "#fff2cc"
  stroke "#d6b656"
  rounded true
}

style plan {
  shape cloud
}

style ship {
  shape hexagon
  fill "#d5e8d4"
  stroke "#82b366"
}

model {
  idea = process "An idea"
  plan = process "Talk it over"
  ship = process "Do it"

  idea -> plan
  plan -> ship
}

view sketch {
  include *
  layout fixed
  pin idea at 20, 90 size 130, 60
  pin plan at 220, 20 size 170, 110
  pin ship at 460, 90 size 130, 70
  note "Still open: when?" at 230, 180
}
```

## Jak go narysować

1. Kliknij puste miejsce na płótnie. W panelu Properties, w sekcji **View**, ustaw układ **Fixed**.
2. Dodaj prostokąty przez **Add shape** i przeciągnij je na miejsce.
3. Przeciągnij róg, aby zmienić rozmiar prostokąta, a okrągły uchwyt przy jego prawym górnym rogu, aby go obrócić.
4. Przeciągnij okrągły uchwyt z boku prostokąta na inny prostokąt, aby je połączyć.
5. Przeciągnij uchwyt na linii, aby ją zgiąć.

Wszystko, co robisz, zapisuje się w tekście, ale nie musisz do niego zaglądać.

## Czego możesz użyć

| Aby                                                | Zobacz                                                           |
| -------------------------------------------------- | ---------------------------------------------------------------- |
| Dokładnie przesuwać, skalować i zginać             | [Rysowanie ręczne w widokach o stałym układzie](fixed-views.md)  |
| Wyrównać prostokąty                                | [Siatka](grid.md) i [Prowadnice wyrównania](alignment-guides.md) |
| Nadać prostokątowi kolor lub inny kształt          | [Wygląd jednego elementu](element-look.md)                       |
| Wybrać kształt po nazwie                           | [Kształty podstawowe](../dsl/base-shapes.md)                     |
| Nadać linii kropki, krzywizny lub inne zakończenia | [Zakończenia i style linii](line-styles.md)                      |
| Umieścić na płótnie tekst, notatki i ramki         | [Adnotacje w widoku](annotating-a-view.md)                       |
| Umieścić kształty w ramce z tytułem                | [Grupowanie kształtów](grouping.md)                              |

## Kiedy zostawić rozmieszczanie DiaDraw

Rysunek, który ciągle się zmienia, łatwiej prowadzić bez `layout fixed`: nowy prostokąt sam znajduje sobie miejsce, a pozostałe się rozsuwają. Nadal możesz wskazać, gdzie ma stać któryś z nich. Zobacz [Przesuwanie elementów](moving.md).

## Co dalej

- **File ▸ Examples… ▸ C4 ▸ Freeform notes** umieszcza notatkę w wybranym miejscu.
- [Import i eksport](import-export.md#drawio) odczytuje pliki draw.io, a kształty zachowują swoje miejsca.
