# Biblioteka flowchart

`import "flowchart" as fc` daje symbole schematów blokowych z Ecma-4, ISO 5807 i palety Flowchart w draw.io. Wersja 1.0.0 ma 27 rodzajów elementów i 5 rodzajów linii. `process`, `decision`, `start` i `end` pozostają wbudowane.

```diadraw example
import "flowchart" as fc

model {
  begin = start "Start"
  read = fc:data "Read order"
  each = fc:loop "For each line" {
    price = fc:predefined "Price the line"
  }
  invoice = fc:document "Invoice"
  finish = end "End"
  hint = fc:comment "One line per product"
  begin -> read
  read -> each
  each -> invoice
  invoice -[fc:transport]-> finish
  hint -[fc:annotates]-> each
}

view chart {
  include *
}
```

Jak dodawać te symbole w aplikacjach, pokazuje strona [Rysowanie schematów blokowych na płótnie](../guide/flowcharts.md).

## Wszystkie rodzaje

Po `import "flowchart" as fc` rodzaj `flowchart:data` zapisuje się `fc:data`.

[Wszystkie rodzaje biblioteki flowchart](../../assets/builtin/flowchart/diadraw-library.json)

### Wszystkie rodzaje linii

[Wszystkie rodzaje linii biblioteki flowchart](../../assets/builtin/flowchart/diadraw-library.json#relationships)

## Operacje

Dziewięć rodzajów jest zbudowanych na wbudowanym `process`, więc `style process { … }` sięga do nich wszystkich:

| Rodzaj        | Symbol                                   | Oznacza                                      |
| ------------- | ---------------------------------------- | -------------------------------------------- |
| `predefined`  | Prostokąt z paskiem po każdej stronie    | Podprogram traktowany jako jeden krok        |
| `preparation` | Sześciokąt                               | Ustawienie przełącznika, inicjację procedury |
| `manual`      | Trapez szerszym bokiem do góry           | Krok poza systemem, w tempie człowieka       |
| `auxiliary`   | Kwadrat                                  | Krok poza systemem, na osobnym sprzęcie      |
| `merge`       | Trójkąt wierzchołkiem w dół              | Jeden uporządkowany zbiór złożony z kilku    |
| `extract`     | Trójkąt wierzchołkiem w górę             | Podzbiory zbioru, które spełniają kryterium  |
| `collate`     | Dwa trójkąty stykające się wierzchołkami | Scalanie i wyodrębnianie naraz               |
| `sort`        | Romb przecięty w poprzek przez środek    | Zbiór uporządkowany według klucza            |
| `delay`       | Prostokąt z zaokrąglonym prawym bokiem   | Oczekiwanie, zanim przepływ ruszy dalej      |

## Dane i nośniki

`data` to równoległobok: dane na dowolnym nośniku albo krok wejścia lub wyjścia. Jest na nim zbudowanych czternaście nośników, więc `include fc:data` bierze je wszystkie do widoku:

| Rodzaj        | Symbol                                                      | Nośnik                        |
| ------------- | ----------------------------------------------------------- | ----------------------------- |
| `document`    | Kartka z falistą dolną krawędzią                            | Wydrukowany dokument          |
| `documents`   | Kartki ułożone jedna za drugą                               | Kilka dokumentów              |
| `manualinput` | Prostokąt z pochyłą górną krawędzią                         | Klawiatura lub konsola        |
| `card`        | Karta ze ściętym lewym górnym rogiem                        | Karty dziurkowane             |
| `carddeck`    | Prostokąt w perspektywie                                    | Plik kart dziurkowanych       |
| `cardfile`    | Karta ze znakiem narożnika za nią                           | Kartoteka                     |
| `papertape`   | Pasek z falistą górną i dolną krawędzią                     | Taśma dziurkowana             |
| `tape`        | Szpula: okrąg z ogonkiem                                    | Taśma magnetyczna             |
| `drum`        | Walec leżący na boku                                        | Bęben magnetyczny             |
| `disk`        | Stojący walec                                               | Dysk magnetyczny              |
| `internal`    | Prostokąt z linią wewnątrz przy górnej i lewej krawędzi     | Pamięć wewnętrzna             |
| `stored`      | Prostokąt z zaokrąglonym lewym bokiem i wklęsłym prawym     | Dane przechowywane w systemie |
| `offline`     | Trójkąt wierzchołkiem w dół, z kreską blisko wierzchołka    | Pamięć poza systemem          |
| `display`     | Prostokąt ze szpiczastym lewym bokiem i zaokrąglonym prawym | Wyświetlacz                   |

## Sterowanie przepływem i komentarze

| Rodzaj     | Symbol                                             | Oznacza                            |
| ---------- | -------------------------------------------------- | ---------------------------------- |
| `parallel` | Dwie równoległe belki, bez nazwy                   | Ścieżki, które biegną jednocześnie |
| `loop`     | Granica początkowa i końcowa, każda ze swoją nazwą | Pętlę wokół kroków, które powtarza |
| `comment`  | Jego tekst obok otwartego nawiasu                  | Więcej o kroku lub linii           |

## Rodzaje, które zawierają kroki

Dwa rodzaje zawierają inne elementy. Pozostałe mają `canContain: false` albo są zbudowane na rodzaju, który to ma.

| Rodzaj       | Jego dzieci | Gdzie są rysowane                                     |
| ------------ | ----------- | ----------------------------------------------------- |
| `loop`       | Treść pętli | Między jej dwiema granicami                           |
| `predefined` | Podprogram  | Tylko w jego widoku, na przykład `view steps of bill` |

`predefined` ma dlatego `closed: true` ([Co mogą zawierać elementy rodzaju](kind-contents.md#zamknięte-rodzaje)).

## Rodzaje linii

Zwykłe `->` to przepływ. Biblioteka dodaje pięć rodzajów linii:

| Rodzaj      | Jak jest rysowana           | Oznacza                                   |
| ----------- | --------------------------- | ----------------------------------------- |
| `transport` | Podwójny grot               | Nośnik przenoszony ręcznie lub pojazdem   |
| `link`      | Zygzak pośrodku             | Dane przesyłane siecią                    |
| `deferred`  | Linia kropkowana            | Przepływ poza skalą czasu schematu        |
| `jump`      | Kreska w poprzek początku   | Skok z pominięciem zwykłego przepływu     |
| `annotates` | Linia kreskowana, bez grotu | Powiązanie komentarza z krokiem lub linią |

`annotates` ma `connects` z `comment` jako źródłem. Dlatego linia, którą narysujesz na płótnie od komentarza, jest zapisywana jako `-[fc:annotates]->`.

## draw.io

Eksport do draw.io zapisuje każdy rodzaj jako kształt draw.io, większość z palety Flowchart, `mxgraph.flowchart.…`. Dwa rodzaje dzielą kształt z innym: `offline` jest zapisywany tak jak `merge`, a `cardfile` tak jak `card`.

Import z draw.io odczytuje kształty strony jako te rodzaje tylko na stronie ze schematem blokowym. To strona, której nie odczytano jako UML, ER ani BPMN i która ma jedno z dwojga:

- kształt, który rysuje się tylko w schemacie blokowym, na przykład granicę pętli, łącznik do innej strony albo jeden z własnych kształtów palety, dla którego biblioteka ma rodzaj
- romb razem z równoległobokiem, sześciokątem lub prostokątem z paskami po bokach

| Na stronie ze schematem blokowym                     | Odczytywane jako                              |
| ---------------------------------------------------- | --------------------------------------------- |
| Kształt palety, dla którego biblioteka ma rodzaj     | Jego rodzaj                                   |
| Zwykły kształt, który paleta też ma: równoległobok   | Jego rodzaj: `data`                           |
| Granica pętli i druga, odwrócona, z tą samą etykietą | Jeden `loop`, który zawiera kroki między nimi |
| Granica pętli bez pary                               | `process` z kształtem granicy                 |
