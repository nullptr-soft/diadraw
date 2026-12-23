# Notatki, dekoracje i łączniki

## Notatki i dekoracje

Notatki, swobodny tekst, ramki i legendy należą do jednego widoku, a nie do modelu. Pozwalają opisać diagram bez dodawania do niego elementów, więc pozostałe widoki tego samego modelu pozostają bez zmian.

```
view checkout of shop {
  include *
  layout layered direction right
  text "Checkout, container level" { fontSize 18 bold true }
  note consistency "Orders are eventually consistent" below db
  note "Owned by team Web" left of web
  box pci "PCI scope" around api db
  legend below db
  note "Check the cache TTL"
  note "Draft" at 40, -80 size 160, 60
  note legacy "Legacy: remove in Q3" below db {
    fill "#fee2e2"
    stroke "#dc2626"
  }
}
```

| Składnia                                            | Efekt                                                                                                    |
| --------------------------------------------------- | -------------------------------------------------------------------------------------------------------- |
| `note [name] "text" [anchor] [{ look }]`            | karteczka z notatką; po przypisaniu do elementu łączy się z nim przerywaną linią                         |
| `text [name] "text" [anchor] [{ look }]`            | dowolny tekst, tytuł lub podpis                                                                          |
| `box [name] ["label"] around a b … [{ look }]`      | przerywana ramka z zaokrąglonymi narożnikami wokół prostokątów elementów, z etykietą w lewym górnym rogu |
| `box [name] ["label"] at X, Y size W, H [{ look }]` | ramka o stałych współrzędnych                                                                            |
| `legend [name] [anchor] [{ look }]`                 | klucz do tego, co rysuje widok (niżej)                                                                   |

Zakotwiczenie określa położenie względem elementu widoku (`below`, `above`, `left of` lub `right of`) albo podaje współrzędne `at X, Y` z opcjonalnym rozmiarem `size W, H`. Bez zakotwiczenia teksty układają się jeden pod drugim nad diagramem, a notatki i legendy — w kolumnie po jego prawej stronie. Dekoracje są rozmieszczane po wyznaczeniu układu, więc nigdy nie przesuwają elementów. Jeśli dekoracja zasłaniałaby węzeł, etykietę krawędzi lub inną notatkę, odsuwa się dalej od swojego elementu. Tekst notatki zawija się przy szerokości 200 px.

- Nazwa jest opcjonalna i musi być unikatowa w widoku. Pozwala wskazać obiekt podczas edycji i w aplikacjach korzystających z silnika (w SVG jest zapisana jako `data-name`, a każda dekoracja ma `data-decoration="<index>"` i klasę `dd-decoration dd-note|dd-text|dd-box|dd-legend`).
- Wygląd to blok wpisów `key value`, jak w bloku stylu, w wierszu dekoracji albo po jednym w wierszu: `fill`, `stroke`, `strokeWidth`, `dashed` (ramki są przerywane, chyba że ustawiono `dashed false`), `dashPattern`, `rounded`, `opacity`, `fontColor`, `fontSize`, `bold`, `italic`, `align`, `verticalAlign`. Każdy inny klucz daje ostrzeżenie i jest pomijany, bo dekoracja go nie rysuje; `fontStyle` z pogrubieniem lub kursywą daje ostrzeżenie, bo dekoracja zapisuje je jako `bold true` i `italic true`; pogrubienie i kursywa są tak odczytywane, a pozostałe bity zostają w `fontStyle`. Drukarka zostawia wygląd w wierszu dekoracji, dopóki ten wiersz ma najwyżej 100 kolumn, a dłuższy zapisuje po jednym kluczu w wierszu. Dekoracja bez własnego wyglądu zostaje jednym wierszem. Wygląd wszystkich notatek naraz pochodzi z motywu: z jego reguły `style note`. Blok `style note` dokumentu określa wygląd elementów rodzaju `note`, a nie tych notatek.
- `style "…"` przy dekoracji jest błędem, który pokazuje blok do zapisania w zamian (`text "Title" style "fontSize=18;fontStyle=1"` daje `{ fontSize 18 bold true }`), albo, gdy blok też jest obecny, mówi, by usunąć napis. Pokazany blok zawiera tylko klucze, które dekoracja rysuje, więc `shape=…` z napisu nie jest przenoszony; napis bez żadnego z nich (`style "shape=hexagon"`) każe go usunąć.
- Usunięcie elementu usuwa dekoracje, które są do niego przypisane lub otaczają go ramką.
- `note`, `text`, `box`, `legend` i `around` są kontekstowymi słowami kluczowymi: elementy nadal mogą mieć takie nazwy. Na liście nazw `legend` jest zawsze nazwą (`include api legend db`), bo legenda zaczyna własny wiersz. Nazwa dekoracji, która jest też identyfikatorem elementu, daje ostrzeżenie: `note customer "VIP"` to swobodna notatka o nazwie `customer`, a ostrzeżenie pokazuje `note "VIP" below customer`, który przypina ją do elementu. Wewnątrz scenariusza `note "…" over …` i `note "…" left of …` są krokami, a nie dekoracjami.

### Legenda

Legenda to klucz do widoku, zbudowany z tego, co widok rysuje, więc nigdy się nie dezaktualizuje. Nie ma własnego tekstu: pod nagłówkiem „Legend” wymienia, każde z próbką narysowaną tak, jak rysuje ją widok, w motywie widoku i z regułami stylów dokumentu (ale bez wiersza typu C4, który podaje etykieta obok):

- każdy rodzaj elementu, który widok rysuje jako prostokąt (element rysowany jako ramka wokół elementów podrzędnych się nie liczy), jego etykietą z biblioteki (`User task`), typem C4 dla wbudowanego rodzaju C4 (`Software System`) albo nazwą (`Process`). `c4:instance` jest wymieniana jako to, czego jest instancją, chyba że reguły stylów jej własnego rodzaju albo rodzaj na niej zadeklarowany dają jej własny wygląd lub kształt: `Container instance` albo `Container replica` dla `kind replica = c4:instance`;
- każdy znacznik, któremu reguła stylu daje własny wygląd, z rodzajem, na którym jest: `Software System (external)`, `Container instance (hot)` (albo `Container (hot) instance`, gdy znacznik jest na tym, czego jest instancją, i `Container (hot) instance (hot)`, gdy na obu). Element z takim znacznikiem jest wymieniony tam, a nie przy swoim zwykłym rodzaju, a znacznik, którego żadna reguła nie rysuje inaczej, nie jest wymieniany;
- każdy rodzaj linii (`Inherits`, `Aggregates`) i każdy znacznik linii z wyglądem (`Relationship (async)`), ze zwykłą linią (`Relationship`) obok, gdy widok też ją rysuje.

W każdej z tych grup wiersze idą w kolejności, w jakiej zapisano elementy i linie widoku. W widoku scenariusza legenda wymienia rodzaje uczestników; komunikaty nie są jeszcze wymieniane.

Jej wygląd przyjmuje `fill` (tło motywu, jeśli nie podano inaczej), `stroke`, `strokeWidth`, `dashed`, `dashPattern`, `rounded` i `opacity` dla ramki oraz `fontColor`, `fontSize` i `italic` dla tekstu; każdy inny klucz daje ostrzeżenie, a `fontStyle` jest czytany tylko jako kursywa. Wiersze rosną z `fontSize`. `size` mniejsze niż wiersze ich nie przycina: wychodzą poza ramkę. Legenda umieszczona przy elemencie nie ma do niego przerywanej linii i znika razem z elementem, gdy zostanie usunięty, tak jak notatka; nazwa, która jest też identyfikatorem elementu, daje ostrzeżenie pokazujące `legend below <element>`. Słowo, od którego zaczyna się zakotwiczenie (`below`, `above`, `left`, `right`, `at`) lub napis wyglądu (`style "…"`), nigdy nie jest nazwą legendy, więc `legend left` to zakotwiczenie bez `of` i elementu.

```
view containers of shop {
  include **
  legend key below db { fontSize 12 }
}
```

## Łączniki

Długą linię albo linię do kroku, który rysuje inny widok, można narysować jako łączniki: małe opisane symbole, które mówią „ciąg dalszy przy symbolu o tym samym opisie”. W modelu linia pozostaje jedną linią; tylko ten widok rysuje ją w dwóch częściach.

```
view main {
  exclude archive
  connector "A" err -> read         // para kółek z opisem A
  connector "P2" post -> archive    // archive jest pominięty: łącznik międzystronicowy przy post
}
```

- `connector "opis" linia` wskazuje linię tak jak `route`: przez jej końce, z `#n` dla n-tej linii między nimi, albo przez nazwę relacji. Opis jest wymagany: to on łączy oba łączniki pary.
- Gdy widok pokazuje oba końce, rysuje parę: krótką linię od źródła do kółka i od drugiego kółka do celu; etykieta i klasyfikatory trafiają na pierwszą część; każda część rysuje koniec, którego dotyka (rolę, liczność, kwalifikatory i znaczniki jak romb, grot czy krzyżyk, czy pochodzą z końca, ze stylu, czy z rodzaju linii), i nic z drugiego końca. Przy swoim łączniku część powtarza grot, który linia ma na drugim końcu (klasyczny, otwarty albo pełny blokowy), żeby i tam było widać kierunek: część `a -> b` przy źródle wchodzi z nim do swojego kółka, a część `a <-> b` przy celu wychodzi z kółka z grotem. Innych znaczników przy łączniku nie ma: ani rombu, ani kurzej stopki, ani pustego trójkąta UML. Sprawdzany jest kształt: rodzaj, który rysuje kierunek innym znacznikiem (`message` z BPMN z pustym grotem, półgrot `async`), na razie nie pokazuje kierunku przy łączniku. Gdy pokazuje tylko jeden koniec, rysuje przy nim łącznik międzystronicowy: pięciokąt skierowany w dół, do którego krótka linia dochodzi tak jak część pary do swojego kółka.
- Kliknięcie łącznika zaznacza linię. Usunięcie, zmiana nazwy lub ponowne połączenie linii zmienia jej łączniki, tak jak jej `route`.
- Każdy układ automatyczny rozmieszcza łączniki tak jak węzły, każdy w kontenerze i torach jego końca. Układ stały zostawia kontenery i tory tak, jak są narysowane, i stawia każdy łącznik tuż obok jednego boku jego końca: ze źródła zgodnie z kierunkiem widoku, do celu pod prąd, a przy linii do portu z boku portu; łącznik może tam wypaść poza tor swojego końca.
- SVG nadaje łącznikom `data-id` linii i klasę `dd-edge dd-connector`. Eksport do draw.io zapisuje je jako odnośniki na tej samej lub innej stronie, każdy z własną krótką linią.
- Linia między ukrytymi potomkami jest rysowana, jak każda linia, między ich widocznymi przodkami; jej łączniki też.
- Łącznik ma rozmiar dopasowany do opisu w rozmiarze motywu; większy `fontSize` z wyglądu linii jest w nim rysowany tylko tak duży, jak się mieści.
- Opis oznacza jedno miejsce, w którym przepływ biegnie dalej: linie o tym samym opisie muszą kończyć się w tym samym elemencie, tak jak rysuje go widok.
- Ostrzeżenia: drugi `connector` dla tej samej linii (wygrywa ostatni), `route` dla linii rysowanej jako łączniki, pusty opis, ten sam opis dla linii kończących się w różnych elementach oraz łącznik, którego widok nie może narysować (żaden koniec nie jest w widoku; między końcami nie ma własnej linii, bo oba leżą w jednym elemencie, jeden leży w drugim albo inna linia łączy już te dwa elementy; albo to widok scenariusza).
- Linia kończąca się na linii nie ma własnego końca dla łącznika: widok rysuje ją w całości, z ostrzeżeniem. Linia lub powiązanie (`on`) z linią rysowaną jako łączniki biegnie do środka jej krótkiej linii przy źródle, albo przy celu, gdy rysowany jest tylko cel; eksport do draw.io też kończy je na tej linii.
- To nie jest łącznik UML między częściami lub portami; ten jest linią rodzaju `uml:connects`.
- `connector` to słowo kluczowe zależne od kontekstu: na liście, jak w `include api connector db`, jest nazwą elementu, chyba że po nim stoi opis w cudzysłowie.
