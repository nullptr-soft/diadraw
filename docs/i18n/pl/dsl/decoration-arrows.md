# Strzałki do dekoracji i od nich

Strzałka to linia od notatki, tekstu, ramki lub legendy do elementu albo do innej z nich: notatka wskazująca element, który objaśnia, podpis wskazujący ramkę, dwie połączone notatki. Tak jak dekoracje, które łączy, należy do widoku, a model i jego eksporty nic o niej nie wiedzą.

```
view checkout of shop {
  include *
  note memo "Eventually consistent" below db
  text title "Checkout"
  memo -> api                                        // a note to an element
  memo -> web                                        // and to another: one arrow each
  title -> memo { dashed false startArrow classic }  // two decorations, a head at each end
  plain = title -> db { endArrow none }              // a plain line, with a name
}
```

## Pisanie strzałki

Strzałkę pisze się w widoku tak jak relację w modelu, bez słowa kluczowego: `memo -> api` albo z nazwą `plain = title -> db`. Instrukcja widoku, która zaczyna się od nazwy i `->`, jest strzałką. Może ciągnąć się przez wiersze wcięte pod pierwszym, jak każda instrukcja.

### Jej końce

- Każdy koniec to nazwa dekoracji w widoku albo element, który widok rysuje.
- Co najmniej jeden koniec jest dekoracją: między dwoma elementami zapisz relację w modelu.
- Dekoracja potrzebuje nazwy, żeby być końcem. Nazwa może być zapisana poniżej strzałki, bo instrukcje widoku mogą stać w dowolnej kolejności.
- Nazwa dekoracji ma pierwszeństwo przed takim samym identyfikatorem elementu, a ostrzeżenie o tym pojawia się tam, gdzie zapisana jest dekoracja.
- Element na końcu strzałki można podać od najwyższego poziomu, jako `.db`, tak jak w relacji.
- Dzięki kropce strzałka sięga do elementu, który nazywa się tak jak dekoracja: `t -> .memo`.

Strzałka może mieć nazwę (`plain = title -> db`), jak każda dekoracja, ale sama nigdy nie jest końcem. Nazwa strzałki nigdy nie zasłania elementu o tym samym identyfikatorze.

### Jej groty

Strzałkę zapisuje się tylko jako `->`, co rysuje grot na jej końcu. Groty ustawiają `startArrow` i `endArrow` w jej wyglądzie. Pozostałe strzałki języka są tu błędami:

| Zapis                 | Błąd pokazuje                                           |
| --------------------- | ------------------------------------------------------- |
| `<->`                 | `{ startArrow classic }`                                |
| `->>` lub `-[kind]->` | wygląd, który ustawia groty, bo strzałka nie ma rodzaju |

## Jak jest rysowana

Strzałka jest rysowana po ułożeniu diagramu i po pozostałych dekoracjach, więc nigdy nie przesuwa elementu. To prosta linia między obrysami jej końców, wzdłuż linii łączącej ich środki. Jest rysowana nad elementami, w kolorze ramek motywu, kreskowana jak linia notatki.

Jej wygląd przyjmuje `stroke`, `strokeWidth`, `dashed` (`dashed false` daje linię ciągłą), `dashPattern`, `opacity`, `startArrow` i `endArrow` (groty takie jak dla linii, `none` oznacza brak). Każdy inny klucz wywołuje ostrzeżenie i jest pomijany.

SVG nadaje strzałce klasę `dd-decoration dd-arrow` i jej indeks `data-decoration`. Eksport do draw.io na razie pomija strzałki.

## Ostrzeżenia i błędy

| Zapis                                                                     | Co się dzieje                                                                                |
| ------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------- |
| Koniec, który podaje relację lub inną strzałkę                            | Błąd                                                                                         |
| Ta sama strzałka dwa razy                                                 | Ostrzeżenie                                                                                  |
| Strzałka zapisana już w drugą stronę (`b -> a` po `a -> b`)               | Ostrzeżenie: jeśli chcesz mieć grot na obu końcach, nadaj pierwszej `{ startArrow classic }` |
| Strzałka między notatką a elementem, przy którym ją umieszczono           | Ostrzeżenie: notatka już rysuje tam swoją kreskowaną linię                                   |
| Strzałka między ramką a elementem, wokół którego narysowana jest ta ramka | Ostrzeżenie: nie ma miejsca, żeby ją narysować                                               |
| Koniec na elemencie, którego widok nie rysuje                             | Ostrzeżenie, a strzałka nie jest rysowana                                                    |

## Na płótnie

- Kliknięcie w pobliżu linii strzałki zaznacza ją, a Delete ją usuwa.
- Zaznaczona strzałka ma uchwyt na każdym końcu: przeciągnij go na element lub inną dekorację, aby przenieść tam ten koniec.
- Zaznaczona notatka, tekst, ramka lub legenda ma uchwyt po prawej stronie: przeciągnij go na element lub inną dekorację, aby narysować tam strzałkę.
- Przeciągnij uchwyt elementu na dekorację, aby narysować strzałkę od elementu.

### Gdy koniec dostaje nazwę, zmienia ją lub znika

- Dekoracja bez nazwy dostaje ją (`note1`, `text1`), gdy staje się końcem strzałki.
- Usunięcie dekoracji usuwa strzałki, które się na niej kończą.
- Zmiana nazwy dekoracji w Properties zmienia nazwę na końcach jej strzałek. Dekoracja zachowuje nazwę, dopóki kończy się na niej strzałka.
- Usunięcie elementu usuwa strzałki, które kończą się na nim albo na dekoracji, która jest do niego przyłączona lub go obejmuje.
