# Identyfikatory i nazwy relacji

Każda relacja ma identyfikator. Na diagramie go nie widać, ale inne części DiaDraw wskazują nim jedną konkretną linię. Linia, której nadasz nazwę, zachowuje identyfikator, gdy zmieniają się jej końce. Ta strona mówi, kiedy ma to znaczenie.

| Co używa identyfikatora | Jak                                                                                                                                      |
| ----------------------- | ---------------------------------------------------------------------------------------------------------------------------------------- |
| Trasa ułożona ręcznie   | `route` w widoku zapisuje kształt linii i wskazuje linię                                                                                 |
| Zmiany na płótnie       | Zaznaczanie linii, zmiana jej etykiety i usuwanie działają przez jej identyfikator, podobnie jak zmiany, które płótno zapisuje w tekście |
| Eksportowany SVG        | Każda linia jest rysowana jako grupa z jej identyfikatorem                                                                               |
| Przeglądy zmian         | Przy stałym identyfikatorze porównanie pokazuje, że linia prowadzi teraz gdzie indziej, a nie że jedną usunięto, a drugą dodano          |

`route` powstaje, gdy [przeciągasz punkty zgięcia linii](fixed-views.md#zginanie-linii) na płótnie lub importujesz diagram z draw.io. Wskazuje linię po nazwie (`route calls via …`) albo po końcach (`route web -> db via …`), tak jak `pin` wskazuje elementy: zobacz [Wskazywanie linii po nazwie](#wskazywanie-linii-po-nazwie).

W eksportowanym SVG strona internetowa, test lub arkusz stylów może znaleźć linię po identyfikatorze, na przykład aby wyróżnić `[data-id="checkout"]`:

```html
<g class="dd-edge" data-id="checkout">…</g>
```

## Identyfikatory wyprowadzone

Jeśli nie nadasz relacji nazwy, jej identyfikator pochodzi z jej końców:

| Piszesz                                   | Jej identyfikator                   |
| ----------------------------------------- | ----------------------------------- |
| `web -> db`                               | `web->db`                           |
| `web -> api.http`                         | `web->api.http`                     |
| `web -> db` wewnątrz `shop { … }`         | `shop.web->shop.db`                 |
| Drugą linię między tymi samymi elementami | `web->db#2`, potem `#3` i tak dalej |

To wygodne, ale identyfikator zależy od końców. Zmienia się, gdy:

- **przełączysz linię**: `web -> legacy` staje się `web -> api`, więc identyfikator zmienia się z `web->legacy` na `web->api`;
- **usuniesz wcześniejszą linię równoległą**: gdy są dwie linie `order -> billing`, usunięcie pierwszej zmienia numer drugiej z `order->billing#2` na `order->billing`.

`route` wskazuje linię bez nazwy po jej końcach, nigdy po tym identyfikatorze, i tylko wtedy, gdy żadna inna linia nie łączy tych samych końców. Jedną z kilku równoległych prowadzi się po nazwie (zobacz [Wskazywanie linii po nazwie](#wskazywanie-linii-po-nazwie)). Dlatego edycja tekstu nigdy nie przenosi trasy na inną linię.

To, co znajduje linię po identyfikatorze spoza pliku, na przykład w eksportowanym SVG, widzi nowy identyfikator.

## Relacje z nazwą

Zapisz przed relacją nazwę i `=`, aby dać jej własny identyfikator:

```
model {
  web    = container "Web"
  api    = container "API"
  legacy = container "Legacy API"

  calls = web -> legacy "REST" classifier "HTTPS"
}

view main {
  route calls via 200, 80
}
```

Teraz identyfikatorem jest na stałe `calls`. Zmień linię na `calls = web -> api`, a trasa nadal działa.

Linię możesz też nazwać na płótnie. Zaznacz ją i wpisz nazwę w polu **Name**, w sekcji **Advanced** panelu Properties, co zmienia też jej trasy. Zobacz [nadawanie nazwy w panelu Properties](relationship-properties.md#nadawanie-relacji-nazwy).

Linie z nazwą i bez niej mogą stać obok siebie:

```
order -> billing "charge"
refund = order ->> billing "refund"
order -> billing "audit"
```

Mają one identyfikatory `order->billing`, `refund` i `order->billing#2`. Nazwanie jednej linii nie zmienia numerów pozostałych.

### Zasady dla nazw

| Zasada                                      | W praktyce                                                                                |
| ------------------------------------------- | ----------------------------------------------------------------------------------------- |
| Nazwa jest identyfikatorem                  | Litery, cyfry i `_`, bez cyfry na początku                                                |
| Jest używana dokładnie tak, jak ją zapisano | `writes = web -> db` wewnątrz `shop { … }` ma identyfikator `writes`, a nie `shop.writes` |
| Nie powtarza się wśród relacji              | Drugie `x = …` to błąd                                                                    |
| Nie jest identyfikatorem elementu           | `web = …` to błąd, jeśli na najwyższym poziomie jest element `web`                        |
| Nie jest nazwą rodzaju                      | `port`, `queue` lub `group` nie może być nazwą linii                                      |
| Inne słowa języka są dozwolone              | `layout` lub `view` może nią być: strzałka mówi DiaDraw, że to relacja                    |

Nazwa może powtarzać nazwę elementu wewnątrz kontenera, na przykład `enrol` obok `shop.enrol`. W tym kontenerze oznacza ona wtedy element: zobacz [Gdy tę nazwę ma też element](reconnecting-lines.md#gdy-tę-nazwę-ma-też-element).

## Wskazywanie linii po nazwie

`route` może wskazać linię na dwa sposoby:

```
model {
  shop = system {
    web = container
    db  = database
    api = container
    web -> db "reads"
    web -> api "authenticate"
    submit = web -> api "submit"
  }
}

view main of shop {
  layout fixed
  route web -> db via 200, 80        // the one line from web to db
  route submit via 240, 160          // one of the lines from web to api, by its name
}
```

Końce są rozpoznawane w zakresie widoku, jak w każdej innej wskazówce, więc `web` w `view … of shop` to `shop.web`. Końce wskazują linię tylko wtedy, gdy nie łączy ich żadna inna. Liczy się każda linia od `web` do `db`, z nazwą lub bez, a linia `<->` liczy się w obu kierunkach.

| Piszesz                                        | Co dostajesz                                                          |
| ---------------------------------------------- | --------------------------------------------------------------------- |
| `route web -> api`, gdy łączą je dwie linie    | Błąd, który prosi o nazwanie właściwej linii i wskazanie jej tą nazwą |
| `route web -> api #2`                          | Też błąd: linie mają nazwy, a nie numery                              |
| `route "web->db"`, identyfikator w cudzysłowie | Błąd, który pokazuje, co napisać. Tak wyglądał dawny zapis            |
| Trasa, której linii nie można znaleźć          | Błąd, który o tym mówi albo mówi, że linia biegnie w drugą stronę     |

Numer nie trzymałby się swojej linii. Druga linia stawałaby się inną, gdy tylko usunięto by którąś przed nią, a trasa po cichu przeszłaby na nią. Linie, do których nic się nie odwołuje, nie potrzebują nazwy.

Zmiana nazwy elementu zmienia też końce w trasie, a przeciąganie punktów zgięcia na płótnie zostawia początek trasy tak, jak go zapisano.

### Co zapisują płótno i import

Płótno, `format` i import zapisują nazwę linii, jeśli ją ma, a w przeciwnym razie jej końce.

Gdy przeciągasz punkty zgięcia linii bez nazwy, która ma wspólne końce z inną, płótno najpierw ją nazywa. Nazwa pochodzi z etykiety (`authenticate = web -> api "authenticate"`) albo z końców (`web_api`), a płótno zapisuje `route authenticate`.

Import robi to samo dla równoległych linii, którym zapisuje trasę. `connector` wskazuje linię w ten sam sposób.

## Kiedy nadać relacji nazwę

Nazwij relację, gdy zależy od niej coś poza samą linią:

- jest jedną z kilku linii między tymi samymi elementami i odwołuje się do niej `route` lub `connector` (DiaDraw wymaga wtedy nazwy);
- kończy się na niej inna linia albo element wskazuje ją przez `on` (nazwa też jest wtedy wymagana);
- poprowadzono ją ręcznie albo masz to w planach;
- spodziewasz się ją przełączać, gdy projekt będzie się zmieniał, na przykład przy przechodzeniu z jednej usługi na drugą;
- odwołuje się do niej strona, test lub arkusz stylów przez eksportowany SVG.

Jeśli nic z tego nie zachodzi, zostaw ją bez nazwy: wyprowadzony identyfikator wystarczy, a tekst jest krótszy.

## Co przełączenie robi z identyfikatorami

Gdy [przełączasz linię](reconnecting-lines.md) na płótnie:

| Linia                                                 | Co się dzieje                                                             |
| ----------------------------------------------------- | ------------------------------------------------------------------------- |
| Ma nazwę                                              | Zachowuje ją: `calls = web -> legacy` staje się `calls = web -> api`      |
| Nie ma nazwy                                          | Przyjmuje identyfikator nowych końców: `web->legacy` staje się `web->api` |
| Jest prowadzona po końcach i zyskuje linię równoległą | Dostaje nazwę, a jej trasa jest przepisywana na tę nazwę                  |
| Każda z nich                                          | Zostaje zaznaczona, pod nowym identyfikatorem                             |

`route calls …` linii z nazwą nadal działa. `route web -> legacy …` linii bez nazwy jest przepisywane na `route web -> api …`, więc punkty zgięcia zostają przy linii.

Linia zyskuje linię równoległą, gdy inna zostaje przeniesiona na jej końce. Jeśli prowadzono ją po końcach, jak w `route order -> billing`, ta trasa nie wskazywałaby wtedy żadnej z nich.

Dlatego linia z trasą dostaje nazwę, `charge = order -> billing "charge"`, a jej trasa staje się `route charge`. Trasa nigdy nie trafia na tę drugą linię.

### Co zostaje, a co znika

Trasa zachowuje punkty zgięcia, gdy jej linia jest przełączana. Narysowano je dla starych końców, więc linia może teraz iść okrężną drogą. Przeciągnij punkty zgięcia jeszcze raz albo usuń z widoku wiersz `route`, aby poprowadził ją układ.

Jeśli trasa w [widoku o stałym układzie](fixed-views.md) mówi też, gdzie przeniesiony koniec dochodzi do prostokąta (`from` lub `to`), ta część znika: było to miejsce na prostokącie, który koniec opuścił.

Trasy to jedyne miejsce, w którym tekst wskazuje linię bez nazwy, więc tylko one są przepisywane. Strona, test lub arkusz stylów, który znajduje linię w eksportowanym SVG po `data-id`, jest poza plikiem i się nie zmienia. Jeśli coś takiego zależy od linii, nadaj jej nazwę.

## Identyfikatory, których nie można zapisać jako nazw

Model można też wczytać z JSON albo zbudować w programie, a identyfikatory jego relacji mogą nie być poprawnymi nazwami (na przykład `edge-1`). Gdy taki model jest zapisywany jako tekst, te linie są zapisywane bez nazwy, więc po ponownym odczytaniu mają identyfikatory wyprowadzone z końców.

## Zobacz też

- [Relacje](relationships.md) o strzałkach, portach i łącznikach.
- [Przełączanie linii](reconnecting-lines.md) o przenoszeniu końca linii na płótnie.
- [Dokumentacja DSL: semantyka](../dsl/semantics.md), z dokładnymi zasadami.
- [Trasy](../dsl/routes.md) o `route` i [Diagramy swobodne](../dsl/freeform.md) o pozostałych wskazówkach układu.
- [Rysowanie ręczne w widokach o stałym układzie](fixed-views.md) o zginaniu linii na płótnie.
