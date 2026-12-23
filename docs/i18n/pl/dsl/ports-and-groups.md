# Porty i grupy

## Porty

Port to punkt na krawędzi elementu, w którym kończą się linie. Jest dzieckiem wbudowanego rodzaju `port`, deklarowanym w ciele elementu, na którym leży:

```
model {
  api = component "API" {
    http = port
    admin = port "Admin"
  }
  client = container
  client -> api.http "calls"
}
style api.http { side north }
```

- `api.http` wskazuje port tak jak każde dziecko: jako koniec linii, w selektorze, bloku stylu lub wskazówce. Jako element port ma klauzule elementu (`classifier` dla swojego typu, tagi, opis). Port poza elementem albo z własnymi dziećmi jest błędem.
- Rysuje się go jako mały kwadrat na krawędzi właściciela, z nazwą na zewnątrz, obok. Właściciel pozostaje prostokątem: porty nie czynią go kontenerem. Widok, który rysuje właściciela, rysuje też jego porty, chyba że je wyklucza (`exclude api.http` albo `exclude port` dla wszystkich); widok, który wymienia port (`include api.http`, `include port`), rysuje razem z nim jego właściciela. Port, którego właściciela widok wyklucza albo rysuje tylko jako obrys sąsiada, zostaje pominięty, a linia do niego prowadzi, jak dla każdego dziecka, do elementu, który widok rysuje. W sekwencji port jest linią życia tylko wtedy, gdy wymienia go krok; wymieniony tylko w widoku, zastępuje linię życia swojego właściciela.
- Jego położenie to prezentacja, więc jest kluczem stylu: `side` (`north`, `south`, `east` lub `west`) umieszcza port na tej stronie, a linie do niego wychodzą i wchodzą właśnie tam; inne słowo daje ostrzeżenie. Bez `side` port leży tam, gdzie jego pierwsza linia spotyka właściciela, albo na stronie zachodniej, gdy nie ma linii. `pin api.http at X, Y` (zapisuje je przeciągnięcie na płótnie) przesuwa go wzdłuż jego `side` do najbliższego punktu, a bez `side` do najbliższego punktu krawędzi. Porty na jednej stronie zachowują odstęp.
- Rodzaj zbudowany na `port` także tworzy porty: `kind socket = port { … }` albo rodzaj z biblioteki zbudowany na nim.
- Zastąpiona klauzula `port http north` jest błędem, który pokazuje dziecko do zapisania, `http = port`, i blok stylu dla jego strony.
- Import z PlantUML zapisuje `port`, `portin` i `portout` wewnątrz komponentu jako jego porty.

## Przynależność do grup: `in`

Niektóre grupy przecinają drzewo elementów: partycje (tory) aktywności, region przerywalny, zbiór generalizacji. Element lub linia wymienia przez `in` grupy, do których należy, i zostaje tam, gdzie jest zadeklarowany:

```
kind partition = group { shape swimlane }
kind region = group { dashed true }

model {
  finance = partition "Finance"
  logistics = partition "Logistics"
  europe = partition "Europe"
  cancellable = region "Cancellable"

  bill = process "Bill" in finance europe cancellable
  pack = process "Pack" in logistics europe
  bill -> pack in cancellable          // a line is in a group too
}
```

- `in` wymienia jedną grupę lub więcej, każdą od najbardziej wewnętrznego zakresu na zewnątrz, zadeklarowaną przed lub po, w tym samym wierszu co `in`. Mogą go mieć elementy i linie; to jedna klauzula, zapisywana raz. Na linii stoi w nagłówku, przed wierszami `source` i `target` (zapisane w wierszu końca kończy fakty tego końca). Po pierwszej grupie słowo innej klauzuli lub fakt końca (`tag`, `source`, `shared` …), wiersz przegródki albo fakt tekstowy kończy listę; fakt, którego wartością jest słowo lub nazwa, jej nie kończy, więc fakty stoją przed `in` ([Fakty rodzajów](libraries-and-facts.md#fakty-rodzajów)). Dlatego tak nazwana grupa najwyższego poziomu idzie pierwsza, a zagnieżdżoną pisze się ścieżką z `.` (`p.source`) albo stawia pierwszą, gdy element w tym miejscu zajmuje każdą taką ścieżkę.
- Grupą może być dowolny element poza portem, a linia nigdy nią nie jest. Nie może to być sam element, to, co go zawiera, ani to, co on zawiera; dwukrotne wymienienie grupy daje ostrzeżenie. Port też nie należy do żadnej grupy: leży na krawędzi właściciela, więc `in` pisze się przy właścicielu. Usunięcie grupy zdejmuje ją z jej członków, a zmiana nazwy przepisuje ich `in`.
- Sposób rysowania grupy wynika z jej kształtu. W widoku `layered` grupa rysowana jako `swimlane` jest torem: jej członkowie są układani w jej pasie, a tory leżą obok siebie w poprzek przepływu. Gdy dwa tory mają wspólnego członka, krzyżują się i tworzą siatkę: jedne biegną w poprzek przepływu, drugie wzdłuż niego, jak dwuwymiarowe partycje aktywności. Gdy trzy tory mają każdy wspólnego członka z dwoma pozostałymi, nie mogą utworzyć siatki: z dwóch krzyżujących się torów, które biegłyby w tę samą stronę, tor zadeklarowany później jest rysowany jako ramka wokół swoich członków. Grupa o innym kształcie jest rysowana jako ramka wokół swoich członków, jak region przerywalny, z wyjątkiem zbioru kategorii lub łuku wykluczającego, które zawierają linie (niżej). W układach `tree`, `grid`, `radial` i `force` każda grupa jest ramką wokół swoich członków, a w widoku `fixed` także grupa, która nie jest przypięta; linia do grupy kończy się na jej ramce. Grupa w kontenerze pozostaje w jego wnętrzu.
- `in` to nie `group "Build" { … }`, które grupuje zapisane w nim deklaracje.

Tory i grupy BPMN są właśnie takimi grupami. Węzeł przepływu należy do swojej puli i mówi, który tor go wymienia, więc przeniesienie go na inny tor zmienia jedną klauzulę, a nie jego identyfikator:

```
use "bpmn@^1" as bpmn

model {
  shop = bpmn:pool "Shop" {
    sales = bpmn:lane "Sales"
    billing = bpmn:lane "Billing"
    review = bpmn:usertask "Review order" loop parallel in sales
    charge = bpmn:servicetask "Charge card" in billing audited
    review -> charge
  }
  audited = bpmn:group "Audited"    // grupa (wartość kategorii) zbiera elementy z różnych torów i pul
}
```

- `bpmn:lane` jest właścicielem tylko swoich torów podrzędnych (tor zagnieżdżony deklaruje się w jego torze). Wszystko inne zadeklarowane w torze jest błędem, który pokazuje `in` do napisania.
- Import i eksport BPMN czytają i zapisują członków toru jako jego `flowNodeRef`, a członków grupy jako `categoryValueRef` każdego należącego do niej elementu przepływu.
- Przynależność, której BPMN nie potrafi wyrazić, dostaje ostrzeżenie: tor innego procesu niż ten, w którym element jest zadeklarowany bezpośrednio (innej puli, puli wokół jego podprocesu albo tor na najwyższym poziomie modelu), dwa tory jednego zestawu torów (`in sales billing`) albo tor i tor, który go zawiera.
- Układ automatyczny nie rozmieszcza jeszcze torów zagnieżdżonych: tor zewnętrzny nie jest rysowany jako pas swoich torów podrzędnych. Widok o stałym układzie i każdy zaimportowany plik rysują je tam, gdzie są przypięte.

### Zbiory kategorii i łuki wykluczające

Dwa kształty rysuje się z linii, które są `in` nich, a nie wokół elementów: zbiór kategorii i łuk wykluczający. Tak rysowane są `er:category` i `er:arc` z biblioteki er, a także własne rodzaje dokumentu:

```
kind specialization = group { shape category }
kind exclusive = group { shape arc }

model {
  customer = system "Customer"
  individual = system "Person"
  company = system "Company"
  byKind = specialization "kind"
  individual -> customer "P" in byKind
  company -> customer "C" in byKind

  account = system "Account"
  owner = exclusive "owner"
  account -> individual "held by" in owner
  account -> company "held by" in owner
}
```

- **Zbiór kategorii** (`category`) to koło między elementem, który dzielą jego linie, a ich drugimi końcami. Gdy linie dzielą cel (specjalizacja: `individual -> customer`), jest nim nadtyp, rysowany nad kołem, a podtypy pod nim. Gdy dzielą źródło (suma, kategoria w EER: `vehicleOwner -> individual` i `vehicleOwner -> company`), nadtypy są nad kołem, jedyny podtyp pod nim, a koło pokazuje `∪`. Każda linia biegnie między kołem a swoim drugim końcem, a jedna linia, trzon, łączy koło ze wspólnym elementem. Wspólny element to ten, na którym kończy się najwięcej linii zbioru, cel przed źródłem; linia zbioru, która na nim się nie kończy, jest rysowana osobno, z ostrzeżeniem, a zbiór bez linii jest rysowany sam, z ostrzeżeniem. W widoku, który pomija wspólny element, zbiór nie ma trzonu, a jego linie biegną tak, jak je zapisano.
- Koło pokazuje `d` dla zbioru rozłącznego i `o` dla zachodzącego, a trzon jest podwójny, gdy zbiór jest zupełny: to fakty `overlap` i `complete`, które deklaruje rodzaj zbioru, tak jak `er:category` (`byKind = er:category "kind" complete true overlap overlapping` rysuje `o` i podwójny trzon). Fakt niezapisany przyjmuje wartość domyślną rodzaju, dla `er:category` rozłączny i częściowy. Rodzaj, który nie deklaruje żadnego z nich, jak własny rodzaj dokumentu na `group` z `shape category`, rysuje `d` i pojedynczy trzon bez względu na to, co podaje zbiór (z ostrzeżeniem, że nie ma takiego faktu); aby mieć te znaki, oprzyj rodzaj dokumentu na `er:category`. Nazwa zbioru, jego dyskryminator, jest zapisana obok koła, a etykieta linii to wartość dyskryminatora dla jej podtypu.
- **Łuk wykluczający** (`arc`) jest rysowany w poprzek swoich linii, blisko elementu, na którym wszystkie się kończą, z kropką na każdej: dla każdej instancji obowiązuje jedna z linii. Nie zajmuje miejsca w układzie, a jego nazwa nie jest rysowana. Łuk, którego linie nie dzielą żadnego elementu albo który ma jedną linię, nie jest rysowany, z ostrzeżeniem.
- Oba zawierają linie: element `in` jednym z nich, linia kończąca się na łuku i linia `in` zbiorze, na którym się kończy, dają ostrzeżenie. Zbiór lub łuk z elementami w środku jest rysowany jako ich kontener, z ostrzeżeniem.
- Linia zbioru może kończyć się na wierszu lub porcie: trzon kończy się wtedy przy boku tego wiersza w jego tabeli albo na porcie. Linia zbioru rysowana z `connector` dochodzi do koła przez swój łącznik na końcu, który dzielą linie zbioru.
- W widoku `fixed` linia zbioru jest prowadzona do koła lub od niego, więc `to NX, NY` w `route` na niej (w unii, której linie zaczynają się przy kole, jego `from EX, EY`) odnosi się do prostokąta koła, a trzon jest prosty.
