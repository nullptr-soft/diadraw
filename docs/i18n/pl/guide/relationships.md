# Relacje

Relacja to linia łącząca dwa elementy. Może oznaczać wywołanie, przepływ danych lub zależność. Podobnie jak elementy, relacje deklarujesz raz w bloku `model`. Pojawią się w każdym widoku, w którym widać oba ich końce.

```
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
    db  = container "Orders DB"
    web -> db "writes" classifier "SQL"
  }
  customer -> shop.web "places order"
}
```

## Strzałki

| Strzałka            | Wygląd                            | Typowe zastosowanie           |
| ------------------- | --------------------------------- | ----------------------------- |
| `->`                | linia ciągła z jednym grotem      | wywołanie, żądanie, zależność |
| `->>`               | linia kreskowana (rodzaj `async`) | przepływ asynchroniczny       |
| `<->`               | groty na obu końcach              | wymiana dwukierunkowa         |
| `-[uml:inherits]->` | w notacji rodzaju relacji         | co linia znaczy w UML         |

Rodzaj w `-[…]->` mówi, co znaczy linia, i wnosi swoją notację: `inherits` z biblioteki uml rysuje pusty trójkąt, `composes` wypełniony romb. `->>` to skrót od `-[async]->`, a `<-[rodzaj]->` ma groty na obu końcach. Zob. [Rodzaje relacji](../dsl/styles-and-themes.md#rodzaje-relacji). W modelu `-->` jest błędem: napisz `->>` dla przepływu asynchronicznego albo `->` dla zwykłej strzałki. W scenariuszu `-->` oznacza odpowiedź (zob. [Scenariusze](../dsl/views-and-scenarios.md#scenariusze)).

Po elemencie docelowym możesz podać etykietę oraz dowolne spośród właściwości `classifier`, `tag`, `style` i `prop`, tak jak dla elementów. Na linii na diagramie widać etykietę i klasyfikatory.

## Zakończenia i style linii

Strzałka określa domyślny wygląd linii. Aby uzyskać inny efekt, np. otwarty grot, romb, zakończenie w notacji kurzej stopki, linię kropkowaną, podwójną lub zakrzywioną, nadaj relacji styl. Zobacz [Zakończenia i style linii](line-styles.md).

## Punkty końcowe i porty

Punktem końcowym jest element. Zapisz odwołanie do niego tak, jak wymaga tego miejsce deklaracji relacji: `web` wewnątrz `shop { … }`, a `shop.web` w dowolnym miejscu. Port jest dzieckiem rodzaju `port` (`api = container { http = port }`), więc zapis `api.http` przyłącza linię do tego portu, małego kwadratu na krawędzi `api`. Blok stylu umieszcza go na wybranej stronie: `style api.http { side north }` (zob. [Porty](../dsl/ports-and-groups.md#porty)).

Aby dodać port na kanwie, zaznacz element i wybierz **Edycja > Dodaj port** (w aplikacji webowej **Port on selected** na karcie **Edit** wstążki). Nowy port zostaje zapisany w treści elementu (`port1 = port "New port"`) i zaznaczony, więc można zmienić jego nazwę w inspektorze. Port niczego nie zawiera, dlatego port nie może dostać własnego portu. Edytor stylów portu ma pole **Strona**: stronę właściciela, po której leży port, albo **Według linii**, by zdecydowała jego pierwsza linia (zachodnia, gdy nie ma linii).

## Przepinanie linii

Aby skierować linię do innego elementu lub portu, kliknij ją. Na każdym końcu zaznaczonej linii pojawi się małe kółko. Przeciągnij jedno z nich na inny element lub port i upuść. Podczas przeciągania element lub port pod wskaźnikiem jest podświetlony. Jeśli upuścisz kółko w pustym miejscu lub na elemencie, którego linia już dotyka, nic się nie zmieni.

Tekst zmienia się tylko w miejscu, w którym zapisano ten koniec:

```
web -> legacy "REST" classifier "HTTPS"  // being migrated
```

po przeciągnięciu grotu z Legacy API na API zmienia się w:

```
web -> api "REST" classifier "HTTPS"  // being migrated
```

Etykieta, `classifier`, tagi, komentarze i strzałka pozostają bez zmian. Nowy koniec zostaje zapisany w najkrótszej postaci, która wskazuje element z miejsca deklaracji linii: `api` wewnątrz `shop { … }`, a `shop.api` poza tym blokiem. W rzadkich przypadkach żadna nazwa nie pozwala wskazać elementu z tego miejsca (np. wewnątrz `shop` element `shop.db` przesłania `db` z najwyższego poziomu). Aplikacja formatuje wtedy plik na nowo i informuje o tym na pasku stanu.

Warto pamiętać o kilku zasadach:

- **Porty.** Upuszczenie końca na port (`api.http`) lub kilka pikseli od niego przyłącza linię do tego portu; w innym miejscu na `api` linia przyłącza się do samego `api`. Koniec przyłączony do portu przechodzi w ten sam sposób na inny port tego samego elementu. Upuszczenie go na element, do którego należy port, zachowuje port: aby odłączyć linię od portu, edytuj tekst.
- **Możesz też wskazać kontener.** Upuszczenie końca na obramowanie kontenera, z dala od elementów w środku, przyłącza linię do kontenera.
- **Bez pętli własnych.** Nie możesz upuścić jednego końca na element, do którego przyłączony jest drugi, ani na żaden z jego portów.
- **Nie można przepiąć linii narysowanych przez sam widok.** Gdy widok ukrywa element, jego linie prowadzą do najbliższego widocznego przodka (jest to relacja domniemana). W takiej postaci nie są zapisane w tekście, więc nie mają uchwytów. Przepnij rzeczywistą linię w widoku pokazującym oba końce lub zmień tekst.
- **Cofnij** (⌘Z lub Ctrl+Z) przywraca poprzedni koniec zarówno w tekście, jak i na płótnie, podobnie jak przy innych zmianach dokonanych na płótnie.

To, co stanie się z identyfikatorem linii i odwołaniami do niego, zależy od tego, czy linia ma nazwę. W następnej sekcji opisano identyfikatory, a dalej — [wpływ przepięcia na identyfikatory](#wpływ-przepięcia-na-identyfikatory).

## Rysowanie linii jako łączników

Długą linię, albo taką, która przecina cały diagram, można narysować jako parę małych opisanych kółek: jedno przy źródle, do którego wchodzi krótka linia, i drugie przy celu, z którego krótka linia wychodzi. Zaznacz linię i wybierz **Edycja > Rysuj jako łączniki…** (w aplikacji webowej **Connectors…** na karcie **Edit** wstążki). Wpisz etykietę wspólną dla obu kółek, na przykład `A`; okno podpowiada taką, której nie ma żaden inny łącznik w widoku. Widok dostaje `connector "A" a -> b`, a `route` tej linii w widoku znika, bo łączniki nie mają punktów załamania. Ponowny wybór polecenia zmienia etykietę. **Edycja > Rysuj jako linię** (w aplikacji webowej pusta etykieta) znów rysuje ją jako jedną linię.

Łączniki należą do widoku: linia pozostaje bez zmian w modelu i w każdym innym widoku. Widok sekwencji rysuje kroki, a nie linie, więc nie rysuje łączników. Zob. [Łączniki](../dsl/decorations-and-connectors.md#łączniki).

## Identyfikatory relacji

Każda relacja ma identyfikator. Nie widać go na diagramie, ale inne części DiaDraw używają go, aby wskazać konkretną linię:

- **Ręczne wyznaczanie trasy.** Gdy [przeciągasz punkty załamania linii](fixed-views.md#zaginanie-linii) na płótnie lub importujesz diagram z draw.io, kształt linii zostaje zapisany w widoku jako `route`, który wskazuje linię przez jej nazwę (`route calls via …`), a w przeciwnym razie przez jej końce (`route web -> db via …`), tak jak `pin` wskazuje elementy (zob. [Trasy według nazw](#trasy-według-nazw)).
- **Edycja na płótnie.** Identyfikator wskazuje linię podczas zaznaczania, zmiany etykiety i usuwania. Służy też do wprowadzania drobnych zmian, które edytor płótna zapisuje w pliku tekstowym.
- **Eksport do SVG.** Każda linia jest rysowana jako `<g class="dd-edge" data-id="<id>">`. Strona internetowa, test lub arkusz stylów może więc ją odnaleźć, np. w celu wyróżnienia `[data-id="checkout"]`.
- **Przegląd zmian.** Dzięki stałemu identyfikatorowi w porównaniu wersji widać, że linia prowadzi teraz gdzie indziej, a nie że jedną linię usunięto, a drugą dodano.

### Identyfikatory wyprowadzone z końców relacji

Jeśli nie nadasz relacji nazwy, jej identyfikator wynika z punktów końcowych: `web -> db` ma identyfikator `web->db`, a `web -> api.http` — `web->api.http`. Druga linia między tymi samymi elementami ma identyfikator `web->db#2`, następna dostaje przyrostek `#3` itd.

To wygodne, ale taki identyfikator zależy od końców linii. Zmieni się, gdy:

- **przepniesz linię**: `web -> legacy` zmienia się w `web -> api`, więc identyfikator zmienia się z `web->legacy` na `web->api`;
- **usuniesz wcześniejszą linię równoległą**: jeśli po `order -> billing` występuje drugi wpis `order -> billing`, usunięcie pierwszego zmienia numerację i druga linia dostaje zamiast `order->billing#2` identyfikator `order->billing`.

Wpis `route` wskazuje linię bez nazwy przez jej końce, a nie przez ten identyfikator, więc edycja tekstu go zachowuje, dopóki końce i kolejność linii pozostają takie same. To, co odnajduje linię po identyfikatorze spoza pliku, np. w wyeksportowanym SVG, zobaczy nowy identyfikator.

### Nazwane relacje

Aby nadać relacji własny identyfikator, poprzedź jej zapis nazwą i znakiem `=`:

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

Teraz `calls` jest stałym identyfikatorem. Nawet jeśli zmienisz linię na `calls = web -> api`, trasa nadal będzie obowiązywać. Możesz też nadać linii nazwę na płótnie: zaznacz ją i wpisz nazwę w polu Nazwa w inspektorze, a trasy zostaną zaktualizowane automatycznie (zobacz [Nadawanie nazwy relacji w inspektorze](element-properties.md#nadawanie-nazwy-relacji-w-inspektorze)). Linie z nazwą i bez niej mogą występować obok siebie:

```
order -> billing "charge"
refund = order ->> billing "refund"
order -> billing "audit"
```

Ich identyfikatory to `order->billing`, `refund` i `order->billing#2`. Nadanie nazwy jednej linii nie zmienia numeracji pozostałych.

Zasady nadawania nazw:

- Nazwa jest identyfikatorem (litery, cyfry i `_`; nie może zaczynać się cyfrą).
- Nazwa obowiązuje dokładnie w zapisanej postaci, nawet wewnątrz elementu: `writes = web -> db` wewnątrz `shop { … }` ma identyfikator `writes`, nie `shop.writes`.
- Nazwa musi być unikatowa wśród relacji; drugi wpis `x = …` jest błędem. Może natomiast być taka sama jak nazwa elementu, ponieważ elementy i relacje mają odrębne identyfikatory.
- Słowa takie jak `group` i `layout` mogą być nazwami: po strzałce DiaDraw rozpoznaje, że wiersz opisuje relację. Nazwa rodzaju, na przykład `port` czy `queue`, nie może.

### Trasy według nazw

`route` może wskazać swoją linię na dwa sposoby:

```
view main of shop {
  layout fixed
  route web -> db via 200, 80        // the line from web to db
  route web -> db #2 via 220, 120    // the second line from web to db
  route calls via 240, 160           // a named relationship
}
```

Końce są rozwiązywane w zakresie widoku, jak każda inna wskazówka, więc `web` w `view … of shop` to `shop.web`. `#2` liczy linie z `web` do `db` w kolejności deklaracji, łącznie z nazwanymi, a linia `<->` liczy się w obu kierunkach. Zmiana nazwy elementu zmienia też jego końce w trasie, a przeciąganie punktów załamania na płótnie zachowuje początek trasy w takiej postaci, w jakiej go zapisano. Linia, której trasa nie może znaleźć, jest błędem, który podaje, ile jest linii, albo że linia biegnie w przeciwną stronę. Płótno zapisuje nazwę linii, jeśli ją ma, a w przeciwnym razie jej końce. Identyfikator w cudzysłowie, `route "web->db"`, to dawny zapis: jest błędem, który pokazuje trasę do zapisania.

### Kiedy nadać relacji nazwę

Nadaj relacji nazwę, jeśli coś poza samą linią od niej zależy:

- trasę linii wyznaczono ręcznie lub zamierzasz to zrobić;
- między tymi samymi elementami jest kilka linii i być może usuniesz niektóre z nich lub zmienisz ich kolejność;
- spodziewasz się przepiąć linię w miarę zmian projektu, np. podczas migracji z jednej usługi do innej;
- strona, test lub arkusz stylów odwołuje się do linii w wyeksportowanym SVG.

Jeśli żaden z tych przypadków nie zachodzi, pozostaw linię bez nazwy: wystarczy identyfikator wyprowadzony z jej końców, a tekst będzie krótszy.

### Wpływ przepięcia na identyfikatory

Gdy przepinasz linię na płótnie:

- **Nazwana linia zachowuje nazwę.** Zapis `calls = web -> legacy` zmienia się w `calls = web -> api`, a `route calls …` nadal obowiązuje.
- **Linia bez nazwy otrzymuje identyfikator wynikający z nowych końców.** Identyfikator `web->legacy` zmienia się w `web->api`, a jej `route web -> legacy …` zmienia się w `route web -> api …`. Punkty załamania pozostają więc przypisane do tej samej linii.
- **Zmienia się numeracja linii równoległych, a wraz z nią odwołania w trasach.** Jeśli masz dwie linie `order -> billing` bez nazwy i przepniesz pierwszą do `ledger`, identyfikator drugiej zmieni się z `order->billing#2` na `order->billing`. Trasa pierwszej linii zmieni się w `route order -> ledger`, a drugiej — z `route order -> billing #2` w `route order -> billing`, więc żadna z tras nie przejdzie na drugą linię. Działa to również w drugą stronę: jeśli przepniesz linię do pary elementów, między którymi biegnie już linia zapisana dalej w tekście, ta późniejsza linia otrzyma przyrostek `#2`.
- **Linia pozostaje zaznaczona** pod nowym identyfikatorem.

Po przepięciu linii jej trasa zachowuje punkty załamania. Wyznaczono je względem poprzednich końców, więc linia może teraz biec okrężną drogą. Przeciągnij punkty załamania w nowe miejsca lub usuń wiersz `route` z widoku, aby algorytm układu wyznaczył trasę.

Tylko wpisy tras wskazują w tekście linię bez nazwy, więc tylko te odwołania zostają przepisane. Strona, test lub arkusz stylów wyszukujący linię w wyeksportowanym SVG za pomocą `data-id` znajduje się poza plikiem i nie zostanie zaktualizowany. Jeśli istnieje takie odwołanie, nadaj linii nazwę.

### Identyfikatory, których nie można zapisać jako nazw

Model można też wczytać z JSON lub utworzyć programowo. Identyfikatory jego relacji mogą nie być poprawnymi nazwami (np. `edge-1`). Przy zapisie takiego modelu w postaci tekstu te linie nie otrzymują nazwy, więc po ponownym wczytaniu tekstu ich identyfikatory zostaną wyprowadzone z końców relacji.

## Zobacz też

- [Dokumentacja DSL: semantyka](../dsl/semantics.md) — dokładne zasady.
- [Diagramy swobodne](../dsl/freeform.md) — `route` i inne wskazówki dla algorytmu układu.
- [Rysowanie ręczne w widokach o stałym układzie](fixed-views.md) — zaginanie linii na płótnie.
