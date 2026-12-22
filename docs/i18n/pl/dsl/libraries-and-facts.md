# Właściwości, rodzaje z bibliotek i fakty rodzajów

## Właściwości odczytywane przez DiaDraw

`prop "key" "value"` zapisuje dowolny klucz. `drawio.id` oznacza element zaimportowany z draw.io, którego wygląd to jego bloki tagów, bloki rodzaju z tagiem, bloki, które go nazywają, i własny `style "…"`, a klucze zaczynające się od `bpmn.` przechowują szczegóły BPMN na potrzeby importu i eksportu BPMN. Wśród nich, dopóki szczegóły wyzwalacza nie są faktami: `bpmn.triggers` wymienia, co łączy zdarzenie `trigger multiple` (`"message,timer"`), `bpmn.definitionIds` identyfikatory jego definicji zdarzeń, a `bpmn.timer`, `bpmn.messageRef` i podobne to, co każda z nich nazywa. Przepływ komunikatów nazywa niesiony komunikat faktem `message`, gdy diagram rysuje ten komunikat, a w przeciwnym razie zachowuje `bpmn.messageRef`. `bpmn.element` mówi, jakim typem BPMN był element, gdy jego rodzaj obejmuje kilka typów (`"implicitThrowEvent"` dla `bpmn:throw`, `"dataStore"` dla `bpmn:datastore`); typ, którym rodzaj nie może być, albo klucz przy rodzaju spoza biblioteki bpmn daje ostrzeżenie i zapisywany jest własny typ rodzaju. `bpmn.multiplicity` zachowuje granice puli z `multiple true` jako `"min..max"`, gdy nie są 2..2 (`"0..10"`, `".."` gdy ich brak), a `bpmn.attr.<name>` każdy inny atrybut, zapisywany z powrotem tak, jak był. W wierszu zaimportowanym z tabeli Entity Relation z draw.io `drawio.key` to tekst jego kolumny klucza, gdy mówi więcej niż fakty wiersza (numerowany `FK1`; eksport zapisuje go, dopóki mówi te same fakty co wiersz, a w przeciwnym razie oznaczenia faktów wiersza, `PK,FK`), a `drawio.keyWidth` i `drawio.nameWidth` to szerokości jego komórek klucza i nazwy; eksport do draw.io odtwarza z nich komórki wiersza, a typowi dodanemu od czasu importu daje połowę wiersza obok klucza, gdy zachowana szerokość nazwy nie zostawia mu miejsca, a w przeciwnym razie co najmniej jej ćwierć. Zachowują wygląd wiersza z draw.io; to, czym wiersz jest (`key true`, `alternate "AK1"`), zapisuje się jako jego fakty. Na zaimportowanym kształcie er zachowany `drawio.style` podąża przy eksporcie za elementem: jego podkreślenie, kreski, podwójna elipsa i podwójny romb mówią to, co element deklaruje. `drawio.derived "1"` oznacza element, który import z draw.io utworzył dla czegoś, co draw.io rysuje jako część innego kształtu (zdarzenie początkowe podprocesu zdarzeniowego); eksport do draw.io go pomija, chyba że prowadzi do niego linia.

## Rodzaje elementów z bibliotek

Biblioteka może dodawać rodzaje elementów (pole `kinds` w manifeście, zob. [libraries.md](../libraries.md#rodzaje-elementów)). Dokument odwołuje się do nich przez alias biblioteki, tak samo jak do jej kształtów:

```
use "acme-platform@^1" as acme

model {
  orders = acme:service "Orders" classifier "Go"
  events = acme:topic "Order events"
  jobs = acme:queue "Jobs" {
    worker = component "Worker"
  }
  orders -> events "publishes"
}
```

- Element rodzaju z biblioteki przybiera kształt przypisany do tego rodzaju (rysunek z biblioteki lub kształt podstawowy) i jego kolory, chyba że określa własny `shape` lub `style`. Jeśli ma elementy podrzędne, jest rysowany jako ramka z etykietą zawierającą jego klasyfikatory, a bez nich stereotyp rodzaju (`Jobs [queue]`), tak jak rodzaje C4, z rysunkiem rodzaju, jeśli go ma, w rogu. Rodzaj rysowany jako `looplimit` jest rysowany jako pętla wokół nich, a elementy podrzędne rodzaju zamkniętego są jego definicją, rysowaną tylko w widoku tego elementu (zob. `*` w [Widokach i selektorach](views-and-scenarios.md#widoki-i-selektory)).
- Rodzaj jest przechowywany w zapisanej postaci, `acme:topic`, więc zachowuje się zarówno w modelu, jak i w tekście generowanym na jego podstawie.
- Jeśli aliasu rodzaju nie zadeklarowano w żadnym `use`, parser zgłasza ostrzeżenie. Jeśli biblioteka nie ma takiego rodzaju, `diadraw check`, `diadraw render` oraz edytor zgłaszają ostrzeżenie, tak jak w przypadku nieznanego kształtu, a element jest rysowany jako prostokąt w domyślnych kolorach. W obu przypadkach dokument nadal jest przekształcany w model.
- Rodzaje z bibliotek mają zawsze nazwę kwalifikowaną, więc nigdy nie kolidują z rodzajami wbudowanymi ani ze sobą nawzajem.
- Biblioteka, która oferuje kilka notacji (`notations` w manifeście), pozwala widokowi rysować jej rodzaje inaczej za pomocą `notation alias:nazwa`, na przykład `notation er:chen`. Notacja zmienia tylko sposób rysowania rodzajów tej biblioteki w danym widoku (kształt, rozmiar, klucze stylu oraz to, czy krotności linii rysują się jako kurze stopki, czy jako tekst), nigdy model; pozostałe rodzaje rysują się jak zwykle. Nazwa bez aliasu (`notation chen`) jest błędem, a notacja, której biblioteka nie ma, ostrzeżeniem. Bez `notation` widok rysuje rodzaje tak, jak rysuje je sama biblioteka. Biblioteka `er` oferuje `er:chen` (atrybuty jako owale wokół encji, związek binarny jako romb), `er:idef1x` (obszar klucza, kropki z P i Z, zaokrąglone encje zależne) i `er:barker` (podtypy wewnątrz nadtypu bez własnych atrybutów). Taka notacja rysuje inne pola i linie niż model; eksport do draw.io zapisuje te strony we własnym rysunku biblioteki. Import z draw.io zapisuje `notation er:chen` na stronie narysowanej rombami i owalami Chena lub kołami specjalizacji EER, a `notation er:barker` na stronie z zagnieżdżonymi podtypami Barkera, gdy nic na stronie nie należy do innej notacji; owal Chena zachowuje swoje miejsce z draw.io jako `pin`, a koło EER staje się zbiorem kategorii (zob. [Zbiory kategorii i łuki wykluczające](ports-and-groups.md#zbiory-kategorii-i-łuki-wykluczające)).
- Kształt z biblioteki, który podaje, jaki rodzaj elementu rysuje (jego `kind` w manifeście), też jest rodzajem: `db = team:store "Orders"` rysuje ten kształt tak jak `db = database "Orders"` ze `style db { shape team:store }`. Kształty biblioteki c4 go nie podają: są wyglądem (`style db { shape c4:database }`), a elementy C4 to rodzaje wbudowane i własne rodzaje biblioteki.
- Rodzaj z biblioteki, któremu biblioteka zmieniła nazwę, jest błędem pokazującym nową pisownię, a rodzaj, na którym inne tylko się opierają (`bpmn:event`), błędem wymieniającym rodzaje na nim oparte.

## Fakty rodzajów

Rodzaj z biblioteki może deklarować fakty: klauzule, którymi jego elementy (lub linie) mówią coś o sobie, na przykład co uruchamia zdarzenie albo czy przepływ jest domyślny. Fakt pisze się po deklaracji, jak inne klauzule: nazwa i dokładnie jedna wartość:

```
use "team-flows@^1" as flow

model {
  buyer = person
  seller = person
  paid = flow:event "Paid" trigger message
  review = flow:task "Review" loop standard
  late = flow:event "2 days" on review trigger timer interrupting false
  done = flow:end "Done"
  deal = flow:exchange "Deal" party buyer party seller initiator buyer
  review -> paid "rework" condition "missing items"
  review -> done default true
}
```

`team-flows` to przykładowy manifest z [libraries.md](../libraries.md#fakty).

| Typ faktu  | Zapis                                            | Przykład                    |
| ---------- | ------------------------------------------------ | --------------------------- |
| wartości   | jedno ze słów, które wymienia rodzaj             | `trigger message`           |
| `bool`     | `true` albo `false`                              | `interrupting false`        |
| `text`     | tekst w cudzysłowie                              | `condition "missing items"` |
| `element`  | element, nazwany jak koniec linii                | `initiator buyer`           |
| `elements` | jeden element na klauzulę; klauzula się powtarza | `party buyer party seller`  |

- Manifest rodzaju mówi, jakie ma fakty i jakiego typu. Element rodzaju zbudowanego na rodzaju z biblioteki (zadeklarowanego rodzaju albo kształtu biblioteki, który rysuje rodzaj) ma też fakty tamtego rodzaju.
- Linia bez rodzaju (`->` albo `<->`) ma fakty linii z biblioteki, z której pochodzi rodzaj jej elementu źródłowego (`plainRelationship` w manifeście). Linia rodzaju z biblioteki (`-[flow:message]->`) ma fakty tego rodzaju.
- Fakt, którego rodzaj nie deklaruje, wartość, której nie przyjmuje, słowo zamiast tekstu (lub odwrotnie) i jednowartościowy fakt napisany dwa razy to ostrzeżenia, które wymieniają, co rodzaj przyjmuje; element nadal jest tłumaczony, a liczy się pierwsza wartość. Element wskazany przez fakt, którego nie ma w modelu, to błąd, podobnie jak nazwa faktu bez wartości na końcu wiersza. Fakty biblioteki na dysku sprawdzają edytor, `diadraw check` i `render`.
- Fakt, którego nie napisano, ma wartość domyślną rodzaju, jeśli manifest ją podaje.
- Klauzule mogą stać w osobnych wierszach pod nagłówkiem deklaracji, po kilka w wierszu (`party buyer party seller`). Wiersz, który czyta się jak instrukcję, jest nią: `b person "B"` to deklaracja bez `=`, podobnie `b person`, gdy fakty rodzaju są znane i żaden nie jest bliski `b`. Fakt zachowuje swoje miejsce przy edycji, a wydruk pisze fakty po `on` i przed tagami oraz `in`.
- Fakt, którego wartością jest słowo lub nazwa, stoi przed `in` w tym samym wierszu, bo lista grup wzięłaby inaczej jego słowa za grupy: `a = er:attribute "a" key true in g`. Fakt tekstowy kończy listę, jak wiersz przegródki. Napisany po `in` jest błędem, który to mówi (`` `key` is a fact of er:attribute: write it before `in` ``). Na linii fakt stoi w nagłówku albo w osobnym wierszu, nie po `source` czy `target`, których fakty sięgają do końca wiersza (`` `identifying` is a fact of the line: write it before `source`, or on a line of its own ``). Edycja, która dodaje fakt, stawia go przed `in`, a podpowiedzi nie proponują faktów po `in`.
- Fakt tekstowy czyta się jak wiersz przegródki (`alternate "AK1"`). Przy elemencie jest faktem, gdy rodzaj deklaruje fakt o tej nazwie; inaczej wierszem przegródki, gdy rodzaj ma tę przegródkę, własną albo z biblioteki przekazanej przez hosta; inaczej faktem, gdy rodzaj deklaruje fakty. Dlatego literówka `alternat "AK1"` to ostrzeżenie, które pyta `did you mean alternate?` i wymienia też przegródki rodzaju. Rodzaj z biblioteki, której parser nie dostał (wiązanie, które parsuje bez bibliotek swojego hosta), zachowuje wiersz przegródki. Linia nie ma przegródek, więc tam jest to fakt, chyba że słowo jest nazwą przegródki i nie jest faktem linii: to błąd, który mówi, że przegródki należą do elementów. Biblioteka nigdy nie daje rodzajowi faktu i przegródki o tej samej nazwie, licząc rodzaje, na których jest zbudowany, a rodzaj dokumentu deklarujący przegródkę o nazwie faktu swojej bazy to ostrzeżenie.
- Fakty to nie wygląd: żaden fakt nie może nazywać się jak klucz stylu, elementu czy linii, a klucz stylu napisany jako klauzula (`fill "#fde68a"` albo samo `fill`) to błąd, który radzi regułę stylu.
- Fakt pisze się jako klauzulę, nie jako właściwość: `prop "trigger" "timer"` przy rodzaju z wbudowanej biblioteki, który deklaruje `trigger`, to ostrzeżenie pokazujące klauzulę.
- Fakt z elementem nazywa element od najgłębszego zakresu na zewnątrz, jak `on`. Zmiana nazwy elementu przepisuje fakt, a usunięcie elementu usuwa go z faktu. Dotyczy to też biblioteki na dysku, gdy host przekazuje parserowi swoje biblioteki, jak robią to edytory, serwer języka, MCP i CLI.
- Inspektor pokazuje fakty w polu _Facts_, jedna klauzula `name value` na wiersz, a pod nim to, co deklaruje rodzaj, oraz pod polem _Facts_ elementu listę rozwijaną dla każdego faktu jego rodzaju, który wskazuje jeden element; ustawia ona wiersz tego faktu: inne elementy, a dla `of` w `c4:instance` systemy, kontenery, bazy danych i kolejki (rodzaje, których może być instancją). Uzupełnianie po `of` (lub nazwie innego takiego faktu) proponuje te same elementy.
- W JSON-ie modelu `facts` elementu lub linii to lista `{ "name", "values", "valueKind" }`; `valueKind` to `text` albo `element` i nie ma go przy słowie.
