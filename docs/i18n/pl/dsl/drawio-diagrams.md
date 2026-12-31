# Diagramy zaimportowane z draw.io

Diagram zaimportowany z draw.io jest zapisany jak każdy [diagram swobodny](freeform.md), z wyglądem w blokach stylu. Wybiera motyw `drawio`. Import zapisuje każdy napotkany wygląd raz, razem z kształtem, jako blok dla znacznika nazwanego od koloru i kształtu, i oznacza tym znacznikiem elementy i linie, które tak wyglądają:

```
theme drawio

model {
  a = process "Billing" tag "blue ellipse" prop "drawio.id" "2" prop "drawio.style" "ellipse;fillColor=#dae8fc;strokeColor=#6c8ebf;"
  b = process "Ship" tag "blue ellipse" prop "drawio.id" "3" prop "drawio.style" "ellipse;fillColor=#dae8fc;strokeColor=#6c8ebf;"
  a_b = a -> b "paid" tag "black line" prop "drawio.id" "4" prop "drawio.style" "endArrow=classic;"
}

style tag "blue ellipse" {
  shape ellipse
  fill "#dae8fc"
  stroke "#6c8ebf"
}

style relationship tag "black line" {
  endArrow classic
}

style a_b {
  labelAt -0.5
}
```

To, co ma tylko jeden element lub jedna linia, trafia do bloku, który podaje je z nazwy: położenie etykiety lub samego prostokąta oraz pogrubione i przekreślone fragmenty etykiety.

## Co zapisuje import

| W tekście                                    | Czym jest                                                                                                                  |
| -------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------- |
| Blok znacznika                               | Jeden wygląd. Taki sam wygląd dwóch kształtów to dwa bloki, więc nazwa znacznika mówi, jaki to kształt                     |
| Znacznik z numerem, `"blue ellipse 2"`       | Drugi z dwóch wyglądów o tej samej nazwie                                                                                  |
| Blok, który podaje element lub linię z nazwy | Sześć kluczy, które zapisuje tam import: `labelAt`, `labelOffset`, `anchor`, `anchorOffset`, `fontRuns` i `lineFontStyles` |
| Nazwa linii, na przykład `a_b`               | Nazwa, którą import nadaje linii potrzebującej własnego bloku                                                              |
| `drawio.id`                                  | Identyfikator komórki, na potrzeby eksportu. Nie zmienia sposobu rysowania                                                 |
| `drawio.style`                               | Niezmieniony ciąg z draw.io, na potrzeby eksportu                                                                          |

Import zapisuje bloki stylu na końcu, po modelu i jego widokach, więc najpierw jest diagram. **Format source** (**Format Document** w VS Code) zostawia je tam. Ponowny zapis całego pliku w kolejności kanonicznej (`diadraw format` albo edycja na płótnie, która formatuje plik od nowa) przenosi je z powrotem na początek.

## Motyw drawio

W motywie `drawio`, a także w zadeklarowanym motywie, który go rozszerza, bloki znacznika oraz rodzaju ze znacznikiem są własnym stylem draw.io danego elementu lub linii. Nad nimi stoją bloki, które podają je z nazwy.

| Element lub linia                                 | Jak wygląda rysunek                                                                                                             |
| ------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------- |
| Z takim własnym wyglądem                          | Jak w draw.io, z białym wypełnieniem i czarną linią tam, gdzie bloki nic nie mówią, w każdym widoku, niezależnie od jego motywu |
| Kontener z takim wyglądem                         | Własny kształt kontenera zamiast kreskowanej granicy                                                                            |
| Bez takiego znacznika, na przykład dodane ręcznie | Wygląd motywu. Blok, który podaje je z nazwy, zmienia tylko to, co w nim zapisano                                               |

Blok znacznika, którego nic nie ma, to ostrzeżenie. W dokumencie z innym motywem blok znacznika zmienia wygląd motywu, jak każdy blok.

## Import bez właściwości draw.io

Import bez właściwości draw.io pomija wszystkie właściwości `drawio.*`.

| Gdzie                                          | Jak                                 |
| ---------------------------------------------- | ----------------------------------- |
| W wierszu poleceń                              | `--drawio-properties drop`          |
| W oknie importu w aplikacjach                  | Odznacz **Keep draw.io properties** |
| Tam, gdzie VS Code zamiast tego pyta na liście | **Leave out draw.io properties**    |

- Diagram wygląda tak samo, poza wierszem typu w komórce z palety C4 draw.io, który nadal czyta `drawio.style`.
- Eksport nadaje komórkom nowe identyfikatory i zapisuje styl utworzony z każdego wyglądu.

Z diagramu zaimportowanego z tymi właściwościami możesz usunąć je później: zobacz [Usuwanie właściwości z importu](../guide/import-properties.md).

## Plik ze starszego importu

Plik zaimportowany, gdy import zapisywał jeszcze wygląd w deklaracjach, zgłasza jeden błąd. Prosi on o ponowny import diagramu albo o ręczną poprawkę pliku:

1. Napisz na początku `theme drawio`.
2. Przenieś każde `shape` i to, co wspólne dla kilku elementów, do bloku ich znacznika.
3. Przenieś to, co ma jeden element, do bloku, który podaje go z nazwy.
