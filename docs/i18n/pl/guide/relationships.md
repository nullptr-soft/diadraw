# Relacje

Relacja to linia między dwoma elementami: wywołanie, przepływ danych, zależność. Deklarujesz ją raz w bloku `model`, a rysuje ją każdy widok, który pokazuje oba końce.

```diadraw example
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
    db  = container "Orders DB"
    web -> db "writes" classifier "SQL"
  }
  customer -> shop.web "places order"
}

view main {
  include customer shop.web shop.db
}
```

Po celu mogą stać etykieta oraz dowolne z `classifier`, `tag`, `style` i `prop`, tak jak przy elementach. Na linii diagram pokazuje etykietę i klasyfikatory.

W aplikacji internetowej i w aplikacji na komputer płótno zapisuje ten sam tekst za Ciebie:

| Aby                              | Zrób to                                                                      | Co zostaje zapisane   |
| -------------------------------- | ---------------------------------------------------------------------------- | --------------------- |
| Narysować linię                  | Przeciągnij okrągły uchwyt z prawej strony zaznaczonego elementu na inny     | `web -> db`           |
| Narysować ją bez przeciągania    | Wybierz **Connect** na pasku obok zaznaczenia, a potem kliknij drugi element | `web -> db`           |
| Dodać etykietę                   | Zaznacz linię i wybierz **Edit label** na pasku obok niej                    | `web -> db "writes"`  |
| Odwrócić ją                      | Wybierz **Reverse** na tym samym pasku                                       | `db -> web "writes"`  |
| Skierować ją na coś innego       | [Przeciągnij kółko na jednym z jej końców](reconnecting-lines.md)            | `web -> api "writes"` |
| Dać jej strzałkę na każdym końcu | Wybierz **Both ways** w polu **Arrow** panelu Properties                     | `web <-> db "writes"` |

## Strzałki

| Strzałka    | Jak jest rysowana                 | Typowe użycie                 |
| ----------- | --------------------------------- | ----------------------------- |
| `->`        | Linia ciągła, jeden grot          | Wywołanie, żądanie, zależność |
| `->>`       | Linia kreskowana (rodzaj `async`) | Przepływ asynchroniczny       |
| `<->`       | Groty na obu końcach              | Wymiana w obie strony         |
| `-[kind]->` | W notacji tego rodzaju            | To, co linia znaczy w UML     |

Rodzaj w `-[kind]->` mówi, co linia znaczy, i wnosi jej notację. Z biblioteką uml `-[uml:inherits]->` rysuje pusty trójkąt, a `-[uml:composes]->` wypełniony romb.

`->>` to skrót od `-[async]->`, a `<-[kind]->` ma groty na obu końcach. Zobacz [Rodzaje relacji](../dsl/relationship-kinds.md).

W modelu `-->` jest błędem: przepływ asynchroniczny zapisz jako `->>`, a zwykłą strzałkę jako `->`. W scenariuszu `-->` to odpowiedź (zobacz [Scenariusze](../dsl/scenarios.md)).

W panelu Properties pole **Arrow** zaznaczonej linii ustawia **One way** lub **Both ways**. Zapisuje strzałkę w tekście, a reszta linii zostaje (zobacz [Właściwości relacji](relationship-properties.md#sekcja-general)).

## Zakończenia i style linii

Strzałka daje linii zwykły wygląd. Aby uzyskać coś innego, na przykład otwartą strzałkę, romb, kurzą stopkę, linię kropkowaną, podwójną lub krzywą, nadaj relacji styl. Zobacz [Zakończenia i style linii](line-styles.md).

## Końce i porty

Końcem jest element, zapisany tak, jak wskazuje się go z miejsca, w którym zadeklarowano relację: `web` wewnątrz `shop { … }`, `shop.web` gdziekolwiek.

Port to dziecko rodzaju `port`, rysowane jako mały kwadrat na krawędzi właściciela. Linia do `api.http` dochodzi do tego portu:

```diadraw example
model {
  web = container "Web app"
  api = container "API" {
    http = port "HTTP"
  }
  web -> api.http "calls"
}

view main {
  include *
}
```

Blok stylu ustawia port po wybranej stronie: `style api.http { side north }` (zobacz [Porty](../dsl/ports-and-groups.md)).

### Dodawanie portów i interfejsów na płótnie

Zaznacz jeden element i wybierz polecenie w menu **Diagram**. Interfejs UML dodaje się do portu tak samo: najpierw zaznacz port.

| Polecenie                  | Co dodaje             | Co zostaje zapisane                                                               |
| -------------------------- | --------------------- | --------------------------------------------------------------------------------- |
| **Add port**               | Port na elemencie     | `port1 = port "New port"`, w treści elementu                                      |
| **Add provided interface** | Kulę obok elementu    | `interface1 = uml:interface "New interface"` i `api -[uml:provides]-> interface1` |
| **Add required interface** | Gniazdo obok elementu | To samo z `uml:requires`                                                          |

**Add port** jest też w menu prawego przycisku i pod **⋯** obok zaznaczenia. To, co dodasz, jest zaznaczone, więc od razu możesz zmienić nazwę w panelu Properties.

Dla portu obowiązuje to:

- Aby port nie miał nazwy (`port1 = port ""`), wyczyść jego etykietę na płótnie lub w panelu Properties.
- Port niczego nie mieści, więc nie może mieć własnych portów.
- **Side** w panelu Properties to strona właściciela, na której leży port.
- **From its line**, pierwsza możliwość w polu **Side**, zostawia decyzję jego pierwszej linii. Port bez linii leży po stronie zachodniej.

Dla interfejsu obowiązuje to:

- Jest zapisywany obok elementu albo obok właściciela portu, razem ze swoją linią.
- Dokument dostaje `import "uml"`, jeśli nie miał jeszcze biblioteki uml.
- Aby zmienić kulę w gniazdo lub odwrotnie, zaznacz jej linię i wybierz **Diagram ▸ Switch interface**.

To, jak zapisana jest linia, którą sam rysujesz między interfejsem a innym elementem, zależy od tego elementu:

| Drugi koniec                                                                                   | Linia jest zapisywana jako                              |
| ---------------------------------------------------------------------------------------------- | ------------------------------------------------------- |
| Port albo klasa, komponent, część, węzeł, urządzenie, środowisko wykonawcze lub artefakt z uml | Udostępnienie interfejsu przez ten element              |
| Cokolwiek innego, na przykład `component` z C4 lub komentarz                                   | Zwykła linia. Aby dać mu interfejs, użyj poleceń z menu |

Zobacz [Interfejsy udostępniane i wymagane](../dsl/provided-and-required-interfaces.md).

### Łączenie gniazda z kulą

Przeciągnij interfejs gniazda na interfejs kuli albo kulę na gniazdo i puść. Podczas przeciągania cel ma obrys oraz napis **join** z jego nazwą. Oba są potem rysowane jako jedna kula w gnieździe.

W tekście to jedna zmiana:

| Co                                                                | Co się z nim dzieje                           |
| ----------------------------------------------------------------- | --------------------------------------------- |
| Linie, które udostępniają lub wymagają przeciągniętego interfejsu | Przechodzą do drugiego interfejsu             |
| Przeniesiona linia, która co do słowa powtarza już istniejącą     | Znika, jeśli nie ma nazwy i niczego na sobie  |
| Przeciągnięty interfejs                                           | Też znika, chyba że coś go jeszcze potrzebuje |

Linia liczy się jako udostępniająca lub wymagająca także przez zadeklarowany rodzaj, na przykład `kind uses = uml:requires`.

Przeciągnięty interfejs zostaje w tekście w dwóch przypadkach:

- Mówi więcej niż nazwę: ma opis, znaczniki lub blok stylu.
- Coś jeszcze go wymienia: notatka lub wskazówka obok niego, linia innego rodzaju albo inny widok, który włącza go po nazwie.

Linia między tymi samymi dwoma elementami może dostać nowy identyfikator wyprowadzony z końców (`shop->pay#2`). Tych dwóch nie da się rozłączyć przeciągnięciem, bo interfejs jest jednym symbolem. Undo je przywraca, a linię można skierować na inny interfejs, przeciągając jej koniec.

## Przełączanie linii

Aby skierować linię na inny element, port lub linię, zaznacz ją i przeciągnij tam małe kółko na jednym z jej końców. Tekst zmienia się tylko tam, gdzie ten koniec jest zapisany. Strona [Przełączanie linii](reconnecting-lines.md) opisuje kroki, mówi, dokąd może trafić koniec i jak jest zapisywany.

## Kończenie linii na linii

Zależność od asocjacji albo kontrola wywołania kończy się na linii, a nie na elemencie. Upuść koniec na tej linii, a tekst poda go po nazwie linii: `audit -> calls`. Zobacz [Kończenie linii na linii](reconnecting-lines.md#kończenie-linii-na-linii).

## Rysowanie linii jako łączników

Długą linię albo taką, która przecina cały diagram, można narysować jako parę małych kółek z etykietą. Jedno jest przy źródle, z krótką linią do niego, a drugie przy celu, z krótką linią z niego.

1. Zaznacz linię i wybierz **Diagram ▸ Draw connectors…**.
2. Wpisz wspólną etykietę obu kółek, na przykład `A`. Aplikacja proponuje taką, której nie ma żaden inny łącznik w widoku.

Widok dostaje `connector "A" a -> b`. Jeśli linia miała w nim `route`, znika, bo łączniki nie mają punktów zgięcia.

| Aby                                | Zrób to                                                     |
| ---------------------------------- | ----------------------------------------------------------- |
| Zmienić etykietę                   | Wybierz **Draw connectors…** jeszcze raz i wpisz inną       |
| Narysować ją znów jako jedną linię | Wybierz **Draw connectors…** jeszcze raz i wyczyść etykietę |

Łączniki należą do widoku: w modelu i w każdym innym widoku linia zostaje taka, jaka jest. Widok sekwencji rysuje kroki, a nie linie, więc nie rysuje łączników. Zobacz [Łączniki](../dsl/connectors.md).

## Identyfikatory relacji

Każda relacja ma identyfikator. Na diagramie go nie widać, ale `route`, płótno i eksportowany SVG wskazują nim jedną konkretną linię.

| Linia                   | Jej identyfikator                                  |
| ----------------------- | -------------------------------------------------- |
| `web -> api`, bez nazwy | `web->api`, z jej końców. Zmienia się razem z nimi |
| `calls = web -> api`    | `calls`, na stałe                                  |

Resztę ma strona [Identyfikatory i nazwy relacji](relationship-ids.md): kiedy nazwać linię, jak wskazuje ją `route` i co robi z jednym i drugim przełączenie.

## Zobacz też

- [Dokumentacja DSL: semantyka](../dsl/semantics.md), z dokładnymi zasadami.
- [Trasy](../dsl/routes.md) o `route` i [Diagramy swobodne](../dsl/freeform.md) o pozostałych wskazówkach układu.
- [Rysowanie ręczne w widokach o stałym układzie](fixed-views.md) o zginaniu linii na płótnie.
- [Przełączanie linii](reconnecting-lines.md) o przenoszeniu końca linii na płótnie.
