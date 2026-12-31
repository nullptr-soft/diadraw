# Kontenery i zagnieżdżanie

**Kontener** nie jest rodzajem elementu: to każdy element, wewnątrz którego zadeklarowano inne elementy. Napisz po elemencie treść w nawiasach klamrowych, a elementy w niej będą jego **dziećmi**; ten element jest ich **rodzicem**.

```
model {
  shop = system "Shop" {
    web = container "Web app"
    api = container "API" {
      orders = component "Orders"
    }
  }
  pay = queue "Payments" {        // a queue can hold elements too
    retry = process "Retry"
  }
  alice = person "Alice" {
    phone = component "Phone"     // error: "alice" (person) can't contain other elements
  }
  shop.api.orders -> pay "publishes"
}
```

## Co może być kontenerem

Element może być kontenerem, gdy jego rodzaj może zawierać inne, niezależnie od kształtu: `shop`, `shop.api` i `pay` powyżej to kontenery.

| Rodzaj                                                                                                                                                                                                                                     | Czy może zawierać elementy?                                              |
| ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ | ------------------------------------------------------------------------ |
| `person`, `decision`, `start`, `end` lub `port`                                                                                                                                                                                            | Nie                                                                      |
| Rodzaj z biblioteki, której manifest mówi `canContain: false`: aktor lub akcja UML, zadanie lub zdarzenie BPMN, większość symboli schematu blokowego ([pełna lista](../libraries/kind-contents.md#w-bibliotekach-dostarczanych-z-diadraw)) | Nie                                                                      |
| Rodzaj zbudowany na jednym z nich                                                                                                                                                                                                          | Nie, chyba że jego biblioteka mówi, że może. Rodzaj portu nie może nigdy |
| Każdy inny rodzaj                                                                                                                                                                                                                          | Tak                                                                      |

Element inny niż port, zadeklarowany wewnątrz takiego, który nie może zawierać innych, to błąd i jest pomijany. Zapisana tam linia lub scenariusz nie jest elementem i zostaje. Zobacz [Co może zawierać inne elementy](what-can-contain-other-elements.md).

### To nie rodzaj `container` z C4

Rodzaj `container` z C4 (`web = container "Web app"`) to coś innego: zaokrąglony prostokąt z podpisem `[Container]`, który nie ma nic wspólnego z zawieraniem elementów. `container` bez dzieci to zwykły prostokąt, a `system` z dziećmi to kontener.

### Rodzice i identyfikatory

Zagnieżdżać można dowolnie głęboko, a element ma dokładnie jednego rodzica albo żadnego, gdy leży na najwyższym poziomie bloku `model`. Jego identyfikator to ścieżka nazw od góry, rozdzielonych kropkami: `shop.api.orders`.

Wewnątrz `shop` nazwa `api` oznacza `shop.api`, a `api.orders` oznacza `shop.api.orders`. Jak rozwiązuje się nazwę, mówi strona [Odwołania](references-and-diagnostics.md#wskazywanie-elementu).

Dziecko deklaruje się w treści rodzica. Aby element stał się dzieckiem innego, przenieś jego deklarację do treści tamtego i zmień odwołania do niego na nowy identyfikator, tak jak robi to za Ciebie [płótno](#na-płótnie).

### Rodzaje, które ograniczają swoją zawartość

Rodzaj z biblioteki może ograniczać to, co trafia do jego wnętrza ([`owns`](../libraries/kind-contents.md#co-posiada-rodzaj)). `bpmn:lane` zawiera tylko tory, a zadeklarowany w nim węzeł przepływu to błąd, który pokazuje, jakie `in` napisać.

## Jak rysowany jest kontener

Tam, gdzie widok rysuje dzieci elementu, element jest rysowany jako granica wokół nich, niezależnie od kształtu, jaki ma bez dzieci. Jego nazwa oraz typ lub klasyfikator trafiają do lewego górnego rogu: `Shop [Software System]`.

Niektóre kształty i rodzaje zachowują wokół dzieci własny rysunek:

- `frame`, `lifeline` lub `looplimit`;
- `octagon` lub `folder`, który nadaje mu rodzaj (`cmmn:stage`);
- rodzaj z UML;
- element z wierszami przegródek, które pokazuje nad dziećmi ([Przegródki](compartments-and-ends.md));
- element z własnym wyglądem w motywie `drawio`;
- `table`, której wszystkie dzieci to `row`: rysuje je jako wiersze pod swoją nazwą. Dzieci samego wiersza to wiersze wcięte pod nim.

Zbiór kategorii i łuk wykluczający zawierają linie, a nie elementy. `er:category` i `er:arc` z biblioteki er nie mogą zawierać innych elementów. Własny rodzaj dokumentu rysowany jak jeden z nich, z elementami w środku, jest rysowany jako ich kontener, z ostrzeżeniem ([Zbiory kategorii i łuki wykluczające](category-sets-and-exclusive-arcs.md)).

Pełna reguła jest na stronie [Granice](boundaries.md).

### Wygląd i rozmiar

Blok stylu dla kontenera zmienia wygląd jego granicy (`fill`, `stroke`, `strokeWidth`, `dashed`, `rounded`, `fontColor`); zobacz [Style i motywy](styles-and-themes.md#ramka-kontenera).

Jego rozmiar wynika z dzieci: układ otacza je granicą. `size` w widoku to najmniejszy rozmiar, jaki zajmuje. Przypięty w widoku `fixed` ma dokładnie ten rozmiar, który mu podano ([Zmiana rozmiaru](../guide/resize-and-rotate.md)).

## W widoku

| Widok                              | Rysuje                                                                                                                                |
| ---------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------- |
| Nie ma zakresu                     | Każdy element w granicy swojego rodzica                                                                                               |
| To `view … of shop`                | Dzieci `shop`, każde jako prostokąt, a samego `shop` nie. Linie do tego, co jest w ich środku, są rysowane do nich                    |
| To `view … of shop` z `include **` | Te dzieci, `shop` jako obrys wokół nich oraz elementy z zewnątrz, które łączy linia z nim lub z czymś w jego środku, w dowolną stronę |

Zobacz [Widoki i selektory](views-and-scenarios.md#widoki-i-selektory).

### Dziecko, które widok pomija

Gdy widok pomija dziecko, linia do niego jest rysowana do najbliższego przodka, którego widok rysuje: `shop.api.orders -> pay` powyżej wychodzi z `shop` w widoku, który rysuje `shop`, ale nie jego zawartość. Tak widok pokazuje mniej szczegółów.

### Wykluczanie kontenera

| Zapis                             | Pomija                                                     |
| --------------------------------- | ---------------------------------------------------------- |
| `exclude shop`                    | `shop` i wszystko w jego środku                            |
| `exclude shop` w `view … of shop` | Tylko jego obrys                                           |
| `exclude` i nazwa grupy           | Grupę. Jej członkowie (`in`) nie są w jej środku i zostają |

Zobacz [Co usuwa `exclude`](views-and-scenarios.md#co-usuwa-exclude).

### Układ

Układy automatyczne rozmieszczają najpierw wnętrze każdego kontenera, a potem ustawiają kontener jako jeden prostokąt wśród sąsiadów. W widoku `layered` zapis `layout of shop direction right` nadaje dzieciom jednego kontenera własny kierunek przepływu. Zobacz [Układy](../guide/layouts.md#kontenery).

### Zamknięte rodzaje

Dzieci elementu zamkniętego rodzaju są jego definicją: takim rodzajem jest proces predefiniowany z biblioteki flowchart. Widok wszystkiego rysuje taki element zamknięty, a `view … of` niego rysuje jego dzieci. Widok, który wymienia jedno z nich z nazwy, pokazuje je.

## Rodzic i dziecko a przynależność

Element wiąże się z elementami wokół siebie na trzy sposoby. Tylko pierwszy tworzy kontener.

|                           | Rodzic i dziecko                             | Członek grupy (`in`)                                                                           | W bloku `group "…" { … }`                             |
| ------------------------- | -------------------------------------------- | ---------------------------------------------------------------------------------------------- | ----------------------------------------------------- |
| Zapisane jako             | dziecko zadeklarowane w treści rodzica       | `in` i nazwa grupy w wierszu członka                                                           | deklaracja zapisana wewnątrz bloku                    |
| Ile                       | najwyżej jeden rodzic                        | tyle grup, ile trzeba                                                                          | najbardziej wewnętrzny blok (bloki można zagnieżdżać) |
| Druga strona to           | element, którego rodzaj może zawierać inne   | dla elementu taki, którego rodzaj może zawierać inne; dla linii każdy element oprócz portu     | prostokąt z etykietą, a nie element                   |
| Identyfikator             | ścieżka rodzica i nazwa dziecka (`shop.web`) | bez zmian (`bill` zostaje `bill`)                                                              | bez zmian                                             |
| Linia                     | nigdy nie jest dzieckiem                     | może być członkiem (`bill -> pack in cancellable`)                                             | nigdy w nim nie jest                                  |
| W widoku, który to pomija | jego linie są rysowane do rodzica            | jego linie są rysowane do rodzica, a nie do grupy                                              | to samo                                               |
| Rysowane jako             | granica wokół dzieci                         | według kształtu grupy: tor, prostokąt wokół członków albo znaki zbioru lub łuku na jej liniach | prostokąt wokół tego, co w nim jest                   |

### Rodzic i dziecko to własność

Dziecko jest częścią rodzica:

- jego identyfikator zaczyna się od identyfikatora rodzica;
- widok rodzica je rysuje;
- przeniesienie deklaracji rodzica zabiera je razem z nim;
- usunięcie rodzica usuwa je.

To hierarchia modelu: system i jego kontenery, pula i jej zadania.

### Przynależność przecina hierarchię

Element zostaje tam, gdzie go zadeklarowano, i wymienia grupy, do których należy: `bill = process "Bill" in finance europe` jest w dwóch torach (swimlane) i nadal jest dzieckiem tego, w czym go zadeklarowano.

Grupą elementu jest taki element, którego rodzaj może zawierać inne, a grupą linii każdy element oprócz portu.

Grupa to zwykły element, więc ma linie, a jeśli jej rodzaj na to pozwala, także dzieci. Nie może jednak być swoim własnym członkiem, zawierać go ani być w nim zawarta.

Usunięcie grupy odłącza od niej członków, a zmiana jej nazwy poprawia ich `in`. Zobacz [Należenie do grup](belonging-to-groups.md).

### Blok `group "…" { … }`

Blok zbiera zapisane w nim deklaracje pod jedną etykietą, jako prostokąt wokół nich. Nie jest elementem: nie ma identyfikatora, żadna linia nie może się na nim kończyć, a dwa bloki z tą samą etykietą to dwa prostokąty. Elementy w nim zachowują rodzica, którego miałyby bez niego.

Na płótnie taki blok zapisuje **Group selection**, a usuwa **Ungroup**. Przeciągnięcie kształtu na ramkę lub poza nią przenosi jego deklarację do bloku lub z niego: zobacz [Grupowanie kształtów](../guide/grouping.md).

### Port

Port jest dzieckiem elementu, na którym się znajduje, ale nie jest w nim zawarty. Leży na krawędzi właściciela, a właściciel pozostaje prostokątem i nie staje się kontenerem.

Porty może więc mieć każdy element oprócz portu, nawet taki, który nie może zawierać innych: osoba albo akcja UML ze swoimi pinami (`uml:inputpin`, `uml:outputpin`), które są portami, podobnie jak `uml:entrypoint` i `uml:exitpoint`. Zobacz [Porty](ports-and-groups.md).

## Na płótnie

Obie aplikacje zapisują ten sam tekst.

### Przenoszenie elementu do innego

| Aby                           | Zrób to                                                                 | Podczas przeciągania                                        |
| ----------------------------- | ----------------------------------------------------------------------- | ----------------------------------------------------------- |
| Przenieść prostokąt do innego | Przeciągnij go nad prostokąt, do którego ma trafić, i puść              | Tamten prostokąt dostaje obrys, a Twój pokazuje `into Shop` |
| Wyjąć prostokąt               | Przeciągnij go poza kontener, w którym jest narysowany, na puste płótno | Twój prostokąt pokazuje `out of Shop`                       |

Deklaracja prostokąta przechodzi do nowej treści, a każde odwołanie przyjmuje jego nowy identyfikator. Gdzie trafia prostokąt, co dzieje się z jego wierszami `pin`, `align` i `order` i co niczego nie przyjmuje, mówi sekcja [Przenoszenie prostokąta do kontenera](../guide/moving.md#przenoszenie-prostokąta-do-kontenera).

Płótno odmawia nadania kontenerowi rodzaju, który nie może zawierać innych.

### Dodawanie dziecka

Zaznacz element i wybierz **Diagram ▸ Open inside**. Pokaże się jego `view … of`, a za pierwszym razem taki widok zostanie zapisany, więc to, co tworzy tam **Add shape**, powstaje wewnątrz elementu.

Polecenie jest wyszarzone dla elementu, który nie może zawierać innych, chyba że jego widok już istnieje.
