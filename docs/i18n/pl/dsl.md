# Język DSL DiaDraw

Jedna gramatyka dla wszystkich typów diagramów: w bloku `model`, wzorowanym na Structurizr, definiujesz elementy i relacje tylko raz, a w blokach `view` wybierasz je, rozmieszczasz i określasz ograniczenia. Pliki z rozszerzeniem `.draw` są źródłem prawdy, dzięki czemu w Git łatwo porównywać wersje diagramów i przeglądać zmiany.

Gramatykę opisuje plik [`diadraw.grammar`](diadraw.grammar). Zapis w notacji Lezer służy jako specyfikacja; żaden program go nie kompiluje. Parser rdzenia (`src/dsl/src/syntax.cpp`) to napisany ręcznie, odporny na błędy parser z rekurencyjnym zstępowaniem. Buduje drzewo opisane przez gramatykę, z takimi samymi nazwami węzłów. Funkcja `parse(source)` (`src/dsl/src/lower.cpp`) przekształca drzewo składniowe w operacje na modelu i zwraca model, komunikaty diagnostyczne z numerami wierszy i kolumn oraz mapę źródła. Funkcja `print(model)` zapisuje tekst w postaci kanonicznej; dla każdego pliku z korpusu zapis i ponowne parsowanie dają niezmieniony model.

Ten dokument opisuje język. Do czego służą poszczególne funkcje i kiedy ich używać, wyjaśnia [podręcznik użytkownika](guide/README.md). Zasady, według których projektowany jest język, opisuje [dsl-principles.md](dsl-principles.md) (po angielsku).

## Przykład

```
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
    db  = database "Orders DB" classifier "Postgres"
  }
  customer -> shop.web "places order"
  shop.web -> shop.db "writes"
}

view checkout of shop {
  include *
  layout layered direction right
  pin shop.db below shop.web    // written by a canvas drag
}
```

`->` rysuje zwykłą linię, a `<->` linię z grotami na obu końcach. Relacja może też mówić, jakiego jest rodzaju, a rodzaj wnosi swój rysunek: `->>` to przepływ **asynchroniczny** (skrót od `-[async]->`, rysowany kreskami), a `book -[uml:inherits]-> item` to dziedziczenie, rysowane pustym trójkątem z biblioteki uml (zob. [Rodzaje relacji](#rodzaje-relacji)). W modelu `-->` jest błędem, który wskazuje `->>` i `->`; w scenariuszu `-->` oznacza odpowiedź (zob. [Scenariusze](#scenariusze)).

Słowa używane w tej dokumentacji:

- **Element** to coś w modelu (`web = container …`); płótno rysuje go jako **prostokąt**.
- **Relacja** łączy dwa elementy (`web -> db`); płótno rysuje ją jako **linię**.
- **Nazwa** elementu to identyfikator przed `=` (`web`), a jego **etykieta** to tekst w cudzysłowie po rodzaju (`"Web app"`), który pokazuje płótno. Bez etykiety pokazywana jest nazwa, a w przypadku rodzaju z biblioteki, który rysuje własną etykietę ([`kindLabel`](libraries.md#rodzaje-elementów)), etykieta rodzaju. Jego **identyfikator** to ścieżka nazw z kropkami (`shop.web`), w inspektorze jako Id. Model i JSON przechowują etykietę w polu `name`.
- **Etykieta** relacji to jej tekst w cudzysłowie (`"writes"`), a jej **nazwa** to opcjonalny identyfikator przed `=` (`writes = web -> db`), który staje się jej identyfikatorem.
- **Klasyfikator** (`classifier "…"`, dowolnie wiele razy) to krótki wiersz obok etykiety elementu: czym element jest (`entity`) albo z czego jest zbudowany (`Postgres`). To nie klasyfikator z UML, który oznacza sam typ elementu (klasę, interfejs); tutaj to wiersz, który UML nazywa stereotypem, a C4 technologią. Pokazuje go rysunek rodzaju: klasa lub obiekt umieszcza `«entity, Java»` nad nazwą, każdy inny rodzaj `[React, TypeScript]` pod nią, ramka `Shop [Kubernetes]` obok, a relacja `[HTTPS]` pod etykietą albo zamiast niej, gdy jej nie ma. Rodzaje C4 (`person`, `system`, `container`, `component`, `database`, `queue` i rodzaje [biblioteki c4](libraries.md#biblioteki-wbudowane)) piszą najpierw swój typ, tak jak C4: `[Container: React, TypeScript]`, `Shop [Software System: Kubernetes]`, a bez klasyfikatora `[Software System]`. Rodzaj z biblioteki może tak samo pisać najpierw swoją etykietę (`kindLabel`): `gcp:cloudsql "Orders" classifier "PostgreSQL 15"` pokazuje `[Cloud SQL: PostgreSQL 15]`. Każdy rodzaj z UML ujmuje go w cudzysłów ostrokątny, po własnym słowie kluczowym rodzaju, jeśli je ma: `uml:device "Phone" classifier "iOS"` pokazuje `«device, iOS»` nad nazwą, a `a -[uml:merges]-> b classifier "deep"` to przerywana strzałka z napisem `«merge, deep»`. Słowo kluczowe, któremu UML daje własny rodzaj, zapisuje się jako ten rodzaj, nie jako klasyfikator: `uml:enumeration`, nie `uml:class … classifier "enumeration"`, oraz `-[uml:includes]->`, nie `-[uml:depends]-> … classifier "include"`. Klasyfikator, który jest słowem kluczowym dowolnego rodzaju z UML, bez względu na wielkość liter, daje ostrzeżenie podające rodzaj do zapisania (`uml:node … classifier "device"` to `uml:device`), a taki, który powtarza słowo kluczowe własnego rodzaju (`uml:device … classifier "device"`), ostrzeżenie, że rodzaj już je rysuje. Rodzaj zadeklarowany na rodzaju z UML jest sprawdzany jak on.

## Diagramy swobodne

Diagramy rysowane ręcznie (lub importowane z draw.io) zachowują swoją geometrię w tekście:

```
style a { fill "#dae8fc" stroke "#6c8ebf" rounded true }
style b { shape rhombus }
style check { endArrow open dashed true edgeStyle orthogonalEdgeStyle }

model {
  a = process "Billing" prop "owner" "Ann"
  b = decision "Paid?"
  check = a -> b "check"
}

view page1 {
  include *
  layout fixed
  pin a at 40, 40 size 120, 60
  pin b at 240, 30 size 100, 80
  route check via 200, 70 200, 70 from 1, 0.5 to 0, 0.5
}
```

- Wygląd należy do bloku stylu, nigdy do deklaracji: `shape …` lub `style "…"` przy elemencie albo linii jest błędem, który pokazuje blok do zapisania, utworzony z części `key=value` lub `key: value` ciągu (`fillColor` z draw.io jako `fill`; klucze, których DiaDraw nie rysuje, są pomijane). Blok wskazuje element przez jego identyfikator (`style shop.db { shape cylinder }`), a linię przez jej nazwę, więc linia potrzebuje nazwy (`check = a -> b`), zanim może mieć własny wygląd. Zmiana nazwy lub usunięcie zabiera blok ze sobą. Jedynym wyjątkiem są diagramy zaimportowane z draw.io: ich obiekty mają `prop "drawio.id" "…"`, a przy deklaracji w `style "…"` zostaje tylko to, co należy wyłącznie do obiektu (zob. niżej).
- Klucze bloku określają wygląd (`key value` w bloku, `k=v;k=v` w `style "…"` zaimportowanego obiektu). Klucze elementu: `fill`, `stroke`, `strokeWidth`, `dashed`, `dashPattern`, `rounded`, `double` (podwójny obrys), `opacity` (0–100), `fontColor`, `fontSize`, `fontStyle` (pogrubienie 1, kursywa 2, podkreślenie 4), `align`, `verticalAlign`, `labelPosition`, `verticalLabelPosition`. Klucze relacji: `stroke`, `strokeWidth`, `dashed`, `dashPattern` (przy `dashed=1`: `1 3` oznacza linię kropkowaną, `8 3 1 3` — kreskowo-kropkową itd.), `double` (dwie linie), `curved`, `rounded` (zaokrąglone narożniki), `edgeStyle`, `startArrow`, `endArrow`, `startFill`, `endFill`. Zakończenia mają nazwy z draw.io: `classic`, `block`, `open`, `async`, `openAsync`, `doubleBlock`, `diamond`, `oval`, `box`, `circlePlus`, `halfCircle`, `baseDash`, `dash`, `cross`, `none` oraz zakończenia w notacji kurzej stopki: `ERone`, `ERmandOne`, `ERzeroToOne`, `ERmany`, `ERoneToMany`, `ERzeroToMany`. Ustawienie `startFill=0`/`endFill=0` pozostawia tylko kontur zakończenia. Import z draw.io z własnym stylem jest rysowany jak w draw.io (domyślnie białe wypełnienie i czarny obrys), a taki kontener przybiera własny kształt zamiast przerywanej ramki. `true` i `false` są odczytywane jako `1` i `0`, tak jak w bloku stylu (`dashed=true`). Nieznane klucze są zachowywane, dzięki czemu style z draw.io przechodzą bez zmian. Klucz różniący się od znanego o jedną lub dwie litery (`fontcolor`, `colour`) daje ostrzeżenie, podobnie jak słowo tam, gdzie klucz przyjmuje liczbę (`fontStyle=bold`, `dashed=yes`).
- `prop "key" "value"` zapisuje dowolną właściwość (może występować wielokrotnie). Wiersze przegródek i końce linii to osobne klauzule (zob. [Przegródki, końce i `on`](#przegródki-końce-i-on)).
- `shape` przyjmuje jeden z podstawowych kształtów: `rect rounded ellipse circle rhombus triangle hexagon octagon cylinder
parallelogram trapezoid document cloud actor person note card step arrow process stadium cube
swimlane folder queue interface text image invisible bar frame module lifeline port delay display
stored internal tape drum documents papertape manualinput manual merge extract collate sort
offline parallel bracket cardfile looplimit table row category arc`. `bar` to wypełniony pasek, rozwidlenie lub złączenie na diagramach czynności. `category` (koło zbioru kategorii) i `arc` (łuk wykluczający Barkera) są rysowane z linii, które są `in` nich (zob. [Zbiory kategorii i łuki wykluczające](#zbiory-kategorii-i-łuki-wykluczające)). `table` rysuje swoją nazwę w nagłówku, a swoje dzieci jako wiersze pod nim; `row` to taki wiersz (encja ER i jej atrybuty). Od `delay` do `cardfile` to kształty schematów blokowych rysowane przez rodzaje biblioteki flowchart, każdy nazwany jak rodzaj, który go rysuje (`tape` to szpula `fc:tape`, `papertape` pasek `fc:papertape`), z wyjątkiem `bracket`, nawiasu, który `fc:comment` rysuje obok swojego tekstu. `merge` to trójkąt `fc:merge`; węzeł scalenia UML (`uml:merge`) to romb, `rhombus`. `looplimit` to ograniczenie pętli w schemacie blokowym, prostokąt ze ściętymi górnymi rogami; z elementami podrzędnymi jest rysowany wokół nich jako pętla, z ograniczeniem początku nad nimi i ograniczeniem końca, ze ściętymi dolnymi rogami, pod nimi, z linią przepływu od ograniczenia początku do każdego elementu podrzędnego, do którego nie prowadzi żadna linia z pętli, i od każdego, z którego żadna linia w pętli nie wychodzi, do ograniczenia końca. Linie do pętli kończą się na jej ograniczeniu początku, a linie z niej zaczynają się na ograniczeniu końca. Linia między `fc:loop` a krokiem wewnątrz niej daje ostrzeżenie, bo ten przepływ jest już narysowany.
- `layout fixed` zachowuje dokładnie każde ustawienie `pin … at X, Y size W, H` (nieprzypięte węzły ustawiają się w szeregu poniżej; nazwa kontenera ustępuje dziecku przypiętemu na niej, wzdłuż nagłówka albo pod dziećmi). `route a -> b via X, Y … from EX, EY to NX, NY` ustala punkty załamania krawędzi oraz miejsca, w których wychodzi ona ze źródła i wchodzi do celu (względem prostokąta elementu, w zakresie 0–1). Linia prostokątna, której `from` lub `to` leży na boku nieobróconego elementu, dochodzi do tego boku pod kątem prostym: jeśli ostatnie załamanie prowadziłoby ją wzdłuż boku, najpierw skręca 20 pikseli przed bokiem. Zaimportowana linia draw.io (`prop "drawio.id"`) bez `via`, której `to` leży na boku zwróconym ku jej źródłu, załamuje się zamiast tego w połowie drogi między dwoma elementami, tak jak w draw.io. Linię wskazuje się tak, jak inne wskazówki wskazują elementy: przez jej końce, rozwiązywane w zakresie widoku (`route a -> b #2` to druga linia od `a` do `b` w kolejności deklaracji, przy czym linia `<->` liczy się w obu kierunkach) albo przez nazwę relacji (`route pay`); `print` i zmiany wprowadzone na płótnie zapisują nazwę, jeśli linia ją ma, a w przeciwnym razie jej końce. Identyfikator w cudzysłowie (`route "a->b#2"`) to dawny zapis: jest błędem, który pokazuje trasę do zapisania. Bez `from`/`to` krawędź wychodzi w kierunku pierwszego załamania. Przesunięcie węzła lub zmiana jego rozmiaru na płótnie widoku o stałym układzie aktualizuje jego `pin … at … size`, a przeciągnięcie punktów załamania aktualizuje `route` (zob. [Rysowanie ręczne w widokach o stałym układzie](guide/fixed-views.md)).

## Style i motywy

`theme` wybiera kolory używane do rysowania dokumentu. Bloki `style` nadają wspólny wygląd wszystkim elementom danego rodzaju, wszystkim obiektom z danym znacznikiem lub wszystkim relacjom:

```
theme dark

style container {
  fill "#438dd5"
  stroke "#3c7fc0"
}
style tag "external" { fill "#999999" dashed true }
style relationship async { endArrow open }   // every asynchronous flow

model { … }

view checkout of shop {
  include *
  theme default        // this view only
}
```

- Motywy: `default`, `dark` (ciemne tło) i `mono` (czerń na białym tle, szare wypełnienia, do druku), jasne `ocean`, `forest`, `sunset`, `lavender`, `sand`, `graphite`, `pastel`, `vivid`, `contrast` (czerń na bieli z większym tekstem, dla dostępności) oraz ciemne `blueprint`, `midnight`, `aurora`, `ember` i `terminal`. Ustawienie `theme` widoku ma pierwszeństwo przed ustawieniem dokumentu. Nieznana nazwa powoduje ostrzeżenie i użycie `default`. Bez instrukcji `theme` każdy widok używa `default`, tak jak wcześniej.
- Selektory: `*` (każdy element), rodzaj (`container`), identyfikator elementu (`shop.db`), `tag "…"`, rodzaj lub element i znacznik (`container tag "legacy"`), `relationship`, rodzaj relacji po nim (`relationship async`, `relationship uml:inherits`) oraz `relationship` lub rodzaj relacji ze znacznikiem (`relationship async tag "legacy"`). W selektorze `relationship` i `tag` są słowami kluczowymi, więc żaden rodzaj, element, linia, scenariusz ani alias biblioteki nie może nosić żadnej z tych nazw, a `include` i `exclude` czytają `tag` tak samo. Słowo znaczy jedną rzecz, bo nazwa rodzaju nie jest identyfikatorem (zob. [Semantyka](#semantyka)): nazwa rodzaju wybiera ten rodzaj i każdy rodzaj na nim zbudowany (`style container` obejmuje `kind store = container`, `style bpmn:task` zadania użytkownika), a każda inna nazwa wybiera jeden element, jedną linię albo jeden scenariusz o tej nazwie. Zmiana nazwy elementu zmienia też selektor. Zmiana nazwy, której nie dałoby się cofnąć, jest odrzucana: na nazwę bloku, której żaden element nie używa jako rodzaju, albo na używany rodzaj, gdy blok wskazuje element. Instrukcje `include` i `exclude` widoku przyjmują te same selektory elementów (zob. [Widoki i selektory](#widoki-i-selektory)). Rodzaj, który nie jest wbudowany, nie pochodzi z używanej biblioteki i nie ma go żaden element, daje ostrzeżenie, bo blok nie dotyczy niczego.
- Każdy wiersz bloku ma postać `key value`. Klucze są takie same jak w zapisie `style "…"` bezpośrednio przy obiekcie (wymieniono je wyżej; nieznane klucze są zachowywane). Wartością może być ciąg znaków, liczba, słowo lub nazwa z kropkami. Wartości `true` i `false` są przechowywane jako `1` i `0`, tak jak zapisuje je draw.io.
- `shape` w bloku elementu nadaje kształt tak jak klauzula `shape`: kształt podstawowy lub `alias:shape` (`style container { shape cylinder }`). Własny `shape` elementu ma pierwszeństwo, a sam blok wygrywa z kształtem rodzaju. W bloku `relationship` jest pomijany z ostrzeżeniem.
- Kolejność od najniższego priorytetu: motyw, wygląd zadeklarowanego rodzaju, bloki `*`, bloki rodzaju, bloki znacznika, bloki rodzaju ze znacznikiem, bloki wskazujące element, a potem takie, które mają też znacznik (w obrębie jednego poziomu wygrywa późniejszy blok), na końcu własny `style "…"` importu z draw.io. `notation` widoku zmienia w tym widoku wygląd rodzaju z biblioteki na poziomie wyglądu rodzaju: nad motywem, pod każdym blokiem stylu. Dla relacji: motyw, bloki `relationship`, rysunek jej rodzaju, w notacji widoku, jeśli ją ma (blok dla wszystkich linii nie usuwa więc trójkąta dziedziczenia), bloki rodzaju, znacznika, rodzaju ze znacznikiem, bloki, które nazywają linię, a na końcu własny `style "…"` importu z draw.io.
- Blok `style` zmienia tylko to, co jawnie ustawia: element zachowuje pozostałe kolory motywu i pogrubioną etykietę. Własny styl zaimportowanego obiektu (jego bloki tagów, bloki rodzaju z tagiem, bloki, które go nazywają, i jego `style "…"`) nadal nadaje pominiętym ustawieniom wygląd z draw.io (białe wypełnienie, czarny obrys). Import z draw.io zapisuje każdy wygląd raz, jako blok tagu nazwanego kolorem i kształtem (`style tag "blue ellipse" { … }`), i nadaje ten tag obiektom; dla obiektu z `prop "drawio.id"` jego bloki tagów, bloki rodzaju z tagiem i bloki, które go nazywają, są jego własnym stylem draw.io, a przy deklaracji zostaje tylko to, co należy do niego samego. Blok tagu, którego nie ma żaden obiekt, daje ostrzeżenie. Pliki zaimportowane wcześniej zachowują swoje ciągi stylu przy obiektach; ponowny import zapisuje bloki. Import zapisuje bloki stylów na końcu, po modelu i jego widokach, żeby diagram był pierwszy. Formatuj dokument zostawia je tam; ponowne wypisanie całego pliku w kolejności kanonicznej (`diadraw format` albo zmiana na płótnie, która formatuje plik od nowa) przenosi je z powrotem na początek. Import bez właściwości draw.io (`--drawio-properties drop` albo Import Without draw.io Properties w aplikacjach) pomija `drawio.style` i inne właściwości `drawio.*` i zachowuje tylko `drawio.id`: obiekt wygląda tak jak w draw.io, ale eksport zapisuje styl utworzony z jego wyglądu. W przypadku rodzaju z elementami podrzędnymi bloki zmieniają styl ramki (`fill`, `stroke`, `strokeWidth`, `dashed`, `rounded`, `fontColor`); rogi ramki są zaokrąglone, chyba że `rounded` ma wartość `false` albo rodzaj rysuje ikonę w rogu, a `rounded` nie jest ustawione. `c4:instance` rysowana jako inny element dostaje styl tego elementu, a potem, od poziomu rodzaju, styl z własnych bloków (najpierw rodzaju zadeklarowanego na niej, a więc ponad blokami `*`).
- `style` i `theme` są instrukcjami najwyższego poziomu; `theme` może też wystąpić w widoku. Wewnątrz `model { … }` pozostają zwykłymi nazwami, a `style "…"` przy obiekcie zaimportowanym z draw.io to jego własny styl.
- `print` zapisuje najpierw deklaracje motywów, następnie wybrany motyw, a potem bloki w kolejności wystąpienia, po jednej parze `key value` na wiersz.

### Własne motywy

W dokumencie można zadeklarować motyw, podając jego treść w bloku, a następnie wybrać go tak samo jak motyw wbudowany:

```
theme brand extends dark {
  background "#101418"
  fontFamily "IBM Plex Sans, sans-serif"
  style * { fill "#1e293b" }
  style person { fill "#08427b" stroke "#052e56" fontColor "#ffffff" }
  style tag "external" { fill "#444444" }
  style relationship { stroke "#9aa5b1" fontColor "#cbd5e1" }
}

theme brand
```

- `extends` wskazuje motyw wbudowany, inny zadeklarowany motyw lub motyw z biblioteki. Bez `extends` punktem wyjścia jest `default`. Każdy motyw zmienia tylko to, co jawnie ustawia.
- Klucze motywu: `background`, `fontFamily`, `fontSize`, `smallFontSize`, `boundary` i `boundaryText` (ramki kontenerów i grup), `surface` (paski aktywacji, niewypełnione groty), `dividerFill`, `labelText` (etykiety poza kształtem). `fontSize` to rozmiar tam, gdzie żadna reguła go nie ustawia; `fontSize` reguły wygrywa dla tego, czego reguła dotyczy.
- Wszystko inne to reguły `style`, zapisywane tak jak w dokumencie: `style *` dla każdego elementu, `style person` dla rodzaju (także rodzaju biblioteki, `style uml:class`), `style tag "external"`, `style relationship` dla każdej linii i `style relationship uml:inherits` dla rodzaju relacji, każda z opcjonalnym znacznikiem. `style note` koloruje też dekoracje notatek. Motyw służy każdemu dokumentowi, więc jego reguły wskazują rodzaje i znaczniki, nigdy element ani linię (błąd), i nie ustawiają `shape` (błąd: motyw koloruje to, co rysuje dokument). Rodzaj, którego nie zna żaden element, deklaracja, biblioteka ani rodzaj wbudowany, daje ostrzeżenie, tak jak w dokumencie. Reguły motywu są wcięte: `style` na początku wiersza kończy motyw, któremu brakuje `}`, tak jak w dokumencie.
- Motyw to najniższa warstwa wyglądu: pod wyglądem rodzaju (zadeklarowanego rodzaju lub kolorami rodzaju biblioteki) i pod blokami `style` dokumentu. W obrębie motywu reguły działają w tej samej kolejności co w dokumencie (`*`, rodzaj, znacznik, rodzaj ze znacznikiem; bliższy rodzaj najpierw), a reguły motywu idą po regułach motywu, który rozszerza, więc przy równej szczegółowości wygrywają jego własne. `fill`, `stroke` i `fontColor` motywu to kolory elementu, które zastępuje każdy blok `style` i wygląd rodzaju; etykieta rysowana poza swoim kształtem, na płótnie (ludzika z kresek, aktora lub pod ikoną), ma kolor `labelText`, chyba że dokument ustawi `fontColor`.
- `node kind { … }`, `edge` i `edgeText` to zapis sprzed reguł; są błędami, które podają regułę do zapisania: `node default` to `style *`, `node external` to `style tag "external"`, `edge` to `style relationship { stroke … }`, a `edgeText` to jej `fontColor`.
- Motywy mogą też pochodzić z bibliotek (zob. [biblioteki](libraries.md#manifest)): po deklaracji `use "acme-brand@^1" as acme` instrukcja `theme acme:corporate` wybiera taki motyw, a `theme mine extends acme:corporate { … }` tworzy na jego podstawie własny.
- Zgłaszane są nieznane klucze, nieznane motywy wskazane przez `extends`, powtórzone nazwy, użycie nazw wbudowanych i cykle `extends`. Jeśli nie da się ustalić definicji motywu, do rysowania używany jest `default`.

### Własne rodzaje

Dokument deklaruje rodzaj z bazą, kształtem i wyglądem, a elementy tego rodzaju deklaruje jak każde inne:

```
kind phase = process {
  shape ellipse
  fill "#fef3c7"
  strokeWidth 2
}

model {
  draft = phase "Draft"
  review = phase "In review"
}
```

- `= base` wskazuje rodzaj, którego jest odmianą: wbudowany, z biblioteki (`acme:service`) albo inny zadeklarowany. Jego elementy są rysowane jak elementy bazy, w kolorach motywu dla bazy, dopóki deklaracja nie stanowi inaczej. Rodzaj bez bazy jest rysowany jako prostokąt w domyślnych kolorach.
- `shape` to kształt jego elementów, gdy nie ustawiają własnego `shape`: kształt podstawowy albo `alias:shape` z biblioteki.
- `compartment name` deklaruje przegródkę, którą rysują jego elementy, w kolejności zapisu, po przegródkach bazy (zob. [przegródki](#przegródki)). Elementy dodają do niej wiersze jej nazwą: `compartment risk` pozwala zapisać `req = requirement "Login" risk "high"`. Element z wierszami przegródek podaje swoje klasyfikatory nad nazwą, jak klasa, więc przy rodzaju z biblioteki, który rysuje swoją etykietę pod nazwą ([`kindLabel`](libraries.md#rodzaje-elementów)), nie rysuje już tej etykiety. Rodzaj rysowany jako `table` lub `row` nie przyjmuje wierszy przegródek (jego wiersze to elementy w jego wnętrzu): przegródka na nim daje ostrzeżenie, a wiersz w niej błąd.
- Pozostałe klucze to klucze bloku stylu. Są rysowane na motywie (także na `style phase { … }` z motywu), a bloki stylu dokumentu na nich. Klucze rodzaju mają pierwszeństwo przed kluczami jego bazy.
- Rodzaj jest zbudowany na swojej bazie, więc blok stylu albo selektor rodzaju wybiera też rodzaje na nim zbudowane: `style process { … }` i `include process` obejmują fazy. Z dwóch bloków dla rodzajów z jednego łańcucha wygrywa blok bliższego rodzaju: `style phase` przed `style process`.
- `print` zapisuje deklaracje po motywach i przed blokami stylu. Zgłaszane są nazwy wbudowane i powtórzone, bazy, które nie są rodzajami, oraz rodzaje będące odmianą samych siebie.

### Rodzaje relacji

Rodzaj relacji mówi, co znaczy linia, i rysuje ją rysunkiem tego rodzaju. Zapisuje się go w strzałce:

```
use "uml@^1" as uml

kind weak = relationship { dashed true dashPattern "2 3" }
kind ping = async { stroke "#7c3aed" }

model {
  book -[uml:inherits]-> item
  library -[uml:composes]-> item "catalogue"
  orders ->> billing "order placed"      // -[async]->
  cache -[weak]-> store
  a <-[ping]-> b                         // both ends
}

style relationship uml:inherits { stroke "#999999" }
```

- `->>` to wbudowany rodzaj `async`, rysowany kreskami. `-[rodzaj]->` wskazuje dowolny rodzaj: `async`, zadeklarowany albo `alias:rodzaj` z biblioteki; `<-[rodzaj]->` ma groty na obu końcach, z wyjątkiem rodzaju, którego kierunek jest faktem: asocjację do obu końców pisze się `-[bpmn:association]-> … towards both`, a `<-[bpmn:association]->` daje ostrzeżenie.
- Biblioteka uml ma `associates`, `connects`, `inherits`, `realizes`, `substitutes`, `binds`, `composes`, `aggregates`, `depends`, `requires`, `provides`, `imports`, `merges`, `applies`, `deploys`, `manifests`, `flows`, `extension`, `extends`, `includes`, `annotates`, `transition`, `controlflow`, `objectflow` i `interrupts`, a biblioteka bpmn `messageflow`, `association`, `dataassociation` i `conversationlink`, a biblioteka flowchart `transport`, `link`, `deferred`, `jump` i `annotates`. Biblioteki deklarują własne w sekcji `relationships` manifestu (zob. [biblioteki](libraries.md#manifest)).
- Zależności ze słowem kluczowym z biblioteki uml piszą je na linii: `-[uml:imports]->` rysuje «import», tak jak `-[uml:includes]->` rysuje «include», a `-[uml:deploys]->` «deploy». `classifier` na linii idzie po słowie kluczowym (`-[uml:merges]-> classifier "deep"` rysuje «merge, deep»); inne słowo kluczowe zapisuje się jako `uml:depends` z tym klasyfikatorem, więc prywatny import to `-[uml:depends]-> classifier "access"`. Krawędź przerywająca (`uml:interrupts`) ma błyskawicę pośrodku.
- `kind nazwa = relationship { … }` deklaruje własny rodzaj relacji; `kind nazwa = async`, `= uml:depends` albo `= weak` buduje na innym. Klucze są takie jak w bloku stylu `relationship` i rysują się na rysunku bazy. Rodzaj relacji nie ma `shape`.
- Blok stylu dla rodzaju relacji zaczyna się od `relationship` (`style relationship uml:inherits { … }`), a blok rodzaju obejmuje rodzaje na nim zbudowane: `style relationship async` zmienia też `ping`, pod własnym blokiem `ping`. Samo `style async` jest błędem, który pokazuje tę pisownię, a rodzaj relacji biblioteki, którego ta biblioteka nie ma, daje ostrzeżenie z najbliższym. Nazwa linii pozostaje samym selektorem (`style calls { … }`).
- Nieznany rodzaj daje ostrzeżenie, podobnie rodzaj elementu w strzałce albo rodzaj relacji przy elemencie. Rodzaj z biblioteki, którego ta biblioteka nie ma, daje ostrzeżenie, gdy biblioteka zostanie rozwiązana.
- Znaczniki pozostają swobodnymi etykietami: nie zastępują już znaczenia linii.
- `print` zapisuje `->>` dla `async`, `-[rodzaj]->` dla innych rodzajów i `->` bez rodzaju.

## Widoki i selektory

`include` i `exclude` wybierają, co pokazuje widok, za pomocą tych samych selektorów co bloki stylów:

```
view services {
  include container component      // every container and component
  exclude tag "legacy"             // …but none tagged legacy
}
view people {
  include person tag "customer" shop.web
}
```

- `*` oznacza każdy element w zakresie widoku: w `view … of x` elementy podrzędne zakresu, w pozostałych widokach wszystkie elementy poza tymi wewnątrz elementu zamkniętego (rodzaju z biblioteki oznaczonego `closed`, jak `fc:predefined`): jego elementy podrzędne są jego definicją, którą pokazuje `view … of` ten element, więc widok wszystkiego rysuje go zamkniętym. Widok, który nazywa jeden z nich, go pokazuje. Rodzaj (`container`, `c4:browserapp`), znacznik (`tag "legacy"`) lub oba naraz (`container tag "legacy"`) wybierają spośród tych samych elementów. Rodzaj wybiera też rodzaje na nim zbudowane: `include bpmn:task` wybiera zadania użytkownika i zadania usługowe, a `include process` elementy rodzaju `kind phase = process`. `c4:instance` jest wybierana tak, jak jest zapisana: przez `c4:instance`, rodzaj zadeklarowany na niej i jej własne znaczniki, choć jest rysowana jako element wskazany przez jej `of`.
- Nazwa oznacza element, jeśli da się ją rozwiązać z zakresu widoku (`shop.web` lub `web` w `view … of shop`); w przeciwnym razie oznacza rodzaj, o ile jest wbudowany, pochodzi z używanej biblioteki lub ma go któryś element. Żaden element nie nosi nazwy rodzaju, więc te dwa przypadki nigdy się nie spotykają. Wszystko inne jest błędem `Unknown element`.
- `**` w `view … of x` dodaje do `*` sam zakres, rysowany jako obrys wokół jego elementów podrzędnych, oraz jego sąsiadów: elementy spoza zakresu, które mają linię do czegokolwiek w nim lub od czegokolwiek w nim, na dowolnej głębokości i w obu kierunkach. Każdy sąsiad jest rysowany jako on sam, w obrysie swojego rodzica (o jeden poziom wyżej i nie dalej); sąsiad najwyższego poziomu to zwykły prostokąt. Linie, które sięgają tylko takiego obrysu, nie są rysowane. Bez zakresu `**` oznacza `*`. Druga gwiazdka oznacza sąsiadów, a nie głębszy poziom: to, co jest w elementach podrzędnych, nadal jest podnoszone do nich.
- `exclude` usuwa z wszystkiego, co zawiera widok, także z sąsiadów i ich rodziców, a usunięty rodzic nie jest dodawany dla swojego sąsiada: `include **` z `exclude person` pomija osoby wokół systemu. `exclude **` oznacza `exclude *` i daje ostrzeżenie.
- Rodzaj lub znacznik w `include` albo `exclude`, który niczego w widoku nie wybiera, daje ostrzeżenie.
- Widok bez `include` uwzględnia `*`. Widok z zakresem, którego element nie ma elementów podrzędnych i który sam nie wskazuje żadnego elementu, daje ostrzeżenie: nic nie pokazuje.
- Widok rysuje między dwiema `c4:instance` w jednym `c4:environment` linię dla każdej linii między tym, czego są `of`, z jej etykietą, klasyfikatorami, rodzajem, znacznikami i wyglądem (także z bloków, które nazywają tę linię). Jak linia przeniesiona do widocznego przodka jest rysowana, a nie zapisywana: zmiana nazwy lub usunięcie linii kontenera zmienia każdy diagram wdrożenia, a linia zapisana między dwoma elementami jest rysowana zamiast niej. Linia między elementami wewnątrz tego, czego są `of`, albo widok, który rysuje tylko węzły, daje jedną linię między dwoma elementami, pierwszą, jak każda przeniesiona linia. Rysowanej linii nie można jeszcze wskazać w `route` ani `connector`.

```
view containers of shop {
  include **          // kontenery sklepu w obrysie sklepu i ci, którzy z nimi rozmawiają
}
```

## Scenariusze

Scenariusz to kroki jednej interakcji, na przykład logowania: kto wysyła jaki komunikat do kogo, po kolei. Znajduje się w modelu obok elementów, jako `name = scenario "Label" { … }`, a widok `of` tego scenariusza rysuje jego kroki jako diagram sekwencji albo jako ponumerowane linie między elementami (diagram dynamiczny C4). Ci sami uczestnicy mogą brać udział w wielu scenariuszach, a relacje w modelu nadal podsumowują, kto z kim się komunikuje.

```
model {
  user = person "User"
  web = container "Web"
  api = container "API"

  login = scenario "Log in" {
    user -> web "Log in"          // ->  call, ->> async, --> reply
    activate web
    alt "valid" {
      web --> user "Welcome"
      note "token issued" over web api
    } else "invalid" {
      web --> user "Error"
      note "logged" right of web
    }
    deactivate web
    divider "Later"
    delay "5 minutes"
    ref "Logout" over user web
    loop "every 30 s" { web ->> api "heartbeat" }
  }
}

view login of login {
  include user web api
  autonumber
}
```

- Kroki to komunikaty, aktywacje, notatki, `ref`, separatory, opóźnienia i ramki. Dostępne ramki to `alt`, `opt`, `loop`, `par`, `critical`, `break`, `group` oraz z UML `seq`, `strict`, `neg`, `assert`, `ignore` i `consider`; każda może zawierać opcjonalne sekcje `else "label" { … }`. Notatki i `ref` podają tekst na początku: `note "text" over a b`, `note "text" left of a`, `ref "text" over a b`. Notatka lub `ref` w dawnej kolejności, `note over a b "text"` lub `ref over a b "text"`, jest błędem, który pokazuje krok do zapisania.
- Kolejne kroki, dla diagramów sekwencji UML:

  ```
  sent = user -> web "Log in"          // a named message, for the constraints below
  web -> new session "open"            // creates session: its head is drawn at the message
  destroy session                      // ends session's lifeline with a cross
  web -> lost "ping"                   // a lost message; found -> web "tick" is a found one
  [ -> web "call"                      // a gate: in through the frame's left side
  web -> ] "reply"                     // and out through its right side
  coregion over web { … }              // steps on one lifeline, in any order
  continuation "Logged in" over user web
  invariant "{balance >= 0}" over web  // a state invariant, on one lifeline
  time "{t..t+3}" at sent              // a time constraint on a named message
  duration "{0..13}" from sent to got  // a duration constraint between two messages
  sent before got                      // a general ordering
  ```

  Komunikat ma uczestnika co najmniej na jednym końcu. `[` zaczyna komunikat, a `]` go kończy; `found` jest tylko źródłem, a `lost` tylko celem, a jeśli element nazywa się `lost` lub `found`, słowo i tak oznacza koniec, z ostrzeżeniem. `new` jest słowem kluczowym tylko wtedy, gdy w tym samym wierszu następuje po nim nazwa. Nazwy komunikatów są unikalne w scenariuszu, a `time`, `duration` i `before` wskazują jego komunikaty; inna nazwa jest błędem. Komunikat nie nosi nazwy elementu ani scenariusza ze swojego zasięgu, którą ograniczenie odczytałoby jako je. Usunięcie uczestnika usuwa jego komunikaty i ograniczenia, które je wskazują. Kroki czyta się w kolejności zapisu, także gałęzie ramki, łącznie z gałęziami `par`. Uczestnik tworzony przez `new` nie bierze udziału przed tym komunikatem, a kończony przez `destroy` — po nim; dwie gałęzie nie mogą więc obie tworzyć tego samego uczestnika. Komunikaty koregionu zaczynają się lub kończą na jego linii życia. `neg`, `assert`, `ignore` i `consider` mają jedną sekcję, bez `else`. Każdy z tych przypadków jest błędem, który mówi, co przenieść. Komunikat nie nosi nazwy słowa, od którego zaczyna się krok: `activate`, `deactivate`, `destroy`, `note`, `divider`, `delay`, `ref`, `coregion`, `continuation`, `invariant`, `time`, `duration`, `autonumber`, operatora ramki, `else` ani `before`. Krok, który kończy się nazwą (`activate`, `deactivate`, `destroy`, `time … at`, `duration … from … to`, `before`), ma ją w tym samym wierszu.

- Scenariusz deklaruje się w bloku modelu lub w elemencie. W elemencie jego identyfikator to identyfikator elementu i nazwa scenariusza (`shop.checkout`), a kroki wskazują elementy z tego miejsca, tak jak relacje elementu.
- Nazwa scenariusza należy do nazw elementów: żaden element nie może jej mieć, a użycie jej tam, gdzie oczekiwany jest element (`include login`, `a -> login`), jest błędem, który podpowiada, by narysować go przez `view … of login`.
- Widok decyduje, jak kroki są rysowane: o kolejności linii życia (najpierw elementy z `include`, w tej kolejności, potem każdy inny element wskazany w krokach), o `exclude`, które pomija uczestnika (w sekwencji jego kroki nie są wtedy rysowane, z ostrzeżeniem), oraz o `autonumber`, które numeruje komunikaty.
- Widok scenariusza jest rysowany z `layout sequence`; bez instrukcji `layout` dostaje go. Drukarka zapisuje układ każdego widoku scenariusza, także `layout layered`.
- Z układem elementów (`layered`, `fixed`, `grid`, …) widok rysuje scenariusz na elementach, tak jak diagramy dynamiczne C4: każdy element wskazany w krokach jest prostokątem, rysowanym jak w każdym widoku (z portami, wewnątrz rodzica, gdy widok pokazuje rodzica), a każdy komunikat to linia między dwoma elementami z etykietą złożoną z numeru i tekstu. Komunikaty są numerowane po kolei, `1.`, `2.`; ramka lub koregion bierze jeden numer i numeruje komunikaty w środku pod nim, przez wszystkie swoje sekcje, `3.1`, `3.2`, a ramkę w środku `3.2.1`. Widok rysuje tylko te linie, nie relacje modelu, więc `connector` lub `route` niczego w nim nie rysuje, z ostrzeżeniem. Komunikat asynchroniczny (`->>`) jest rysowany jako linia asynchroniczna, wywołanie i odpowiedź jako zwykłe linie. Komunikat do elementu, którego widok nie rysuje (`exclude bank.api.signin`), prowadzi, jak każda linia, do najbliższego rysowanego przodka: tak widok się oddala. Komunikat bez linii zachowuje numer. Ten, którego końca widok w ogóle nie rysuje, dostaje ostrzeżenie wskazujące go i ten koniec. Ten między elementem a nim samym lub elementem w jego wnętrzu nie dostaje ani linii, ani ostrzeżenia, tak jak zapisana tam linia. Komunikat zgubiony, znaleziony lub przez bramę nie ma elementu na jednym końcu, więc rysuje go tylko sekwencja, tak jak inne kroki: notatki, aktywacje, odwołania, separatory, opóźnienia, ograniczenia i etykiety ramek. Na elementach komunikaty są zawsze numerowane, więc `autonumber` daje tam ostrzeżenie. (`autonumber` sekwencji liczy komunikaty, które rysuje, `1`, `2`, bez hierarchii.)

  ```
  view signin of login {
    layout layered direction right
  }
  ```

- Scenariusz, którego nie rysuje żaden widok, i tak dostaje diagram: host dodaje widok nazwany jak scenariusz, przed domyślnym widokiem całości.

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

## Reguły leksykalne

- Białe znaki nie mają znaczenia; instrukcje nie wymagają separatorów.
- Komentarze: `// to end of line` oraz `/* block */`. Oba rodzaje pozostają w drzewie składniowym.
- Identyfikatory: `[A-Za-z_][A-Za-z0-9_]*`. Odwołania do zagnieżdżonych elementów zapisuje się z kropkami: `shop.web`.
- Ciągi znaków: w podwójnym cudzysłowie, z sekwencjami specjalnymi zaczynającymi się od `\` (`\n` to podział wiersza), w jednym wierszu. **Ciąg blokowy** obejmuje wiele wierszy: zaczyna się od `"""` i kończy na następnym `"""`, z tymi samymi sekwencjami specjalnymi. Reszta wiersza po otwierającym `"""` i wiersz zamykającego `"""` są pomijane, jeśli są puste, podobnie jak wcięcie wspólne dla pozostałych wierszy, więc tekst można wciąć razem z otaczającą instrukcją. Puste wiersze w środku zostają:

  ```
  db = container "Orders DB" description """
    Orders and their lines.

    Archived after two years.
  """
  ```

  Ciągi blokowe działają wszędzie tam, gdzie zwykłe ciągi. `format` zapisuje wielowierszowy `description` jako ciąg blokowy, a każdy inny ciąg z `\n`.

- Liczby: `-?digits(.digits)?`. `#` z liczbą (`#2`) wybiera w `route` lub `connector` jedną z kilku linii.
- Słowa kluczowe są kontekstowe: `use as model view of group classifier shape tag
description style prop include exclude layout direction spacing right left down up pin below
above at size rotate route via from to align horizontally vertically order scenario activate
deactivate note over divider delay ref autonumber alt opt loop par critical break else theme notation relationship extends node
kind text box around compartment multiplicity on source target navigable not composite shared owned
qualifier in new lost found destroy coregion continuation invariant time duration before seq
strict neg assert ignore consider connector` są słowami kluczowymi tam, gdzie gramatyka oczekuje słowa kluczowego, a wszędzie indziej — zwykłymi nazwami (`layout = container "Layout"` jest poprawne). Lista nazw (po `include`, `exclude`, `align`, `order` lub `around`) kończy się wraz z wierszem, więc następny wiersz zawsze zaczyna osobną instrukcję. Gdy w wierszu obie interpretacje są możliwe, na przykład po liście selektorów, po której następuje `layout …`, pierwszeństwo ma interpretacja jako słowo kluczowe, z wyjątkiem pierwszej nazwy po `include` lub `exclude`, która zawsze jest nazwą: `include layout web` wymienia elementy `layout` i `web`.

## Gramatyka (zapis nieformalny)

```
Document     := (Use | ThemeDef | Theme | KindDef | StyleBlock | ModelBlock | ViewBlock)*

Use          := "use" String ("as" Name)?          // see docs/libraries.md

Theme        := "theme" QName
ThemeDef     := "theme" Name ("extends" QName)? "{" (Name Value | "node" Name "{" (Name Value)* "}")* "}"
KindDef      := "kind" Name ("=" Kind)? "{" ("shape" QName | "compartment" Name | Name Value)* "}"
StyleBlock   := "style" StyleSelector Look
Look         := "{" (Name (String | Number | Ident | QName))* "}"
StyleSelector:= ("*" | "relationship" | Kind | QName) ("tag" String)? | "tag" String   // QName: an element

ModelBlock   := "model" ModelBody
ModelBody    := "{" ModelItem* "}"
ModelItem    := ElementDecl | Relationship | Scenario | Group

ElementDecl  := Name "=" Kind Label? Property* ModelBody?
Kind         := Ident | Alias ":" Ident               // built in, declared, or a library's kind
Relationship := (Name "=")? QName Arrow QName Label? Property*
Arrow        := "->" | "<->" (both ends) | "->>" (async) | "-[" Kind "]->" | "<-[" Kind "]->"
Scenario     := Name "=" "scenario" Label? SeqBody?
Group        := "group" Label ModelBody
Property     := "classifier" String               // repeats, as tag does
              | "shape" QName                      // a base shape, or alias:shape from a library
              | "tag" String
              | "description" String
              | "style" String                     // "key=value;key=value"
              | "prop" String String               // repeatable
              | Name String                        // wiersz przegródki Name, którą deklaruje
                                                   // rodzaj (attribute, method, slot …); powtarza się
              | "on" QName                         // the element this one is attached to
              | "in" QName+                        // grupy, do których należy; po faktach,
                                                   // bo bierze nazwy, które po nim stoją
              | End                                // on a line: what it says about one end
              | Name (String | QName)              // fakt, który deklaruje rodzaj z biblioteki.
                                                   // Name String to fakt rodzaju o tej nazwie,
                                                   // inaczej wiersz jego przegródki, a
                                                   // inaczej fakt
End          := ("source" | "target") String? EndFact*   // all on the keyword's line
EndFact      := "multiplicity" String | "navigable" | "not" "navigable" | "composite" | "shared"
              | "owned" | "qualifier" String          // qualifier repeats

ViewBlock    := "view" Name ("of" QName)? "{" ViewItem* "}"   // QName: an element or a scenario
ViewItem     := "include" Selector+
              | "exclude" Selector+
              | "layout" Algorithm ("direction" Dir | "spacing" Number)*
              | "pin" QName (Placement QName | "at" Coord ("size" Coord)?)
              | "route" Line ("via" Coord+)? ("from" Coord)? ("to" Coord)?
              | "size" QName Coord                 // width, height in this view
              | "rotate" QName Number              // degrees, clockwise
              | "connector" String Line            // the line drawn as connectors labelled so
              | "align" QName QName+ ("horizontally" | "vertically")?
              | "order" QName QName+
              | "autonumber"                       // in a scenario's view: number the messages
              | "theme" QName
              | "notation" QName                   // a library's notation, alias:name
              | "legend" Name? Anchor? Look?        // a key to what the view draws
              | ("note" | "text") Name? String Anchor? Look?
              | "box" Name? String? ("around" QName+ | "at" Coord "size" Coord) Look?
Selector     := "*" | "**" | QName | QName? "tag" String  // an element, or a kind and a tag
Line         := QName | QName Arrow QName ("#" Number)?  // name, or ends
Algorithm    := Name                               // layered (default), tree, grid, radial, force, fixed, sequence
Dir          := "right" | "left" | "down" | "up"
Placement    := "below" | "above" | "left" "of" | "right" "of"
Coord        := Number "," Number
Anchor       := Placement QName | "at" Coord ("size" Coord)?

SeqBody      := "{" SeqItem* "}"
SeqItem      := (Name "=")? End MessageArrow "new"? End Label?
              | ("activate" | "deactivate" | "destroy") QName
              | "note" Label ("over" QName+ | ("left" | "right") "of" QName)
              | "divider" Label?
              | "delay" Label?
              | "ref" Label "over" QName+
              | "continuation" Label "over" QName+
              | "invariant" Label "over" QName
              | "coregion" "over" QName SeqBody
              | "time" Label "at" Name
              | "duration" Label "from" Name "to" Name
              | Name "before" Name
              | FrameKind Label? SeqBody ("else" Label? SeqBody)*
End          := QName | "lost" | "found" | "[" | "]"
MessageArrow := "->" (call) | "->>" (async) | "-->" (reply)
FrameKind    := "alt" | "opt" | "loop" | "par" | "critical" | "break" | "group"
              | "seq" | "strict" | "neg" | "assert" | "ignore" | "consider"

Label        := String
QName        := Name ("." Name)* | Alias ":" Name    // an element's id, or a library's name
```

## Semantyka

| Składnia                                    | Model                                                                                                         |
| ------------------------------------------- | ------------------------------------------------------------------------------------------------------------- |
| `web = container "Web app"` wewnątrz `shop` | element `shop.web`, rodzaj `container`, nazwa `Web app`, rodzic `shop`                                        |
| brak etykiety                               | domyślną nazwą jest identyfikator                                                                             |
| `shape`, `description`                      | pola elementu lub relacji o tych samych nazwach                                                               |
| `classifier`, `tag`                         | listy `classifiers` i `tags`, w kolejności zapisu                                                             |
| `style "k=v;…"`, `prop "k" "v"`             | styl i właściwości elementu lub relacji                                                                       |
| `a -> b "label"`                            | relacja o identyfikatorze `a->b` (`a->b#2`, `#3`, … dla kolejnych wystąpień)                                  |
| `pay = a -> b`                              | relacja z jawnie nadanym identyfikatorem `pay`                                                                |
| `a.http -> b`                               | `http = port` w `a`: linia kończy się na tym porcie, na krawędzi `a` (zob. [Porty](#porty))                   |
| `group "Build" { … }`                       | grupa; zawarte w niej elementy mają ustawione pole `group`                                                    |
| `view v of shop`                            | widok, którego zakres obejmuje elementy podrzędne `shop`                                                      |
| `include *`                                 | każdy element w zakresie; widok bez `include` domyślnie uwzględnia `*`                                        |
| `include **`                                | w `view … of x`: `*`, `x` jako obrys i elementy z linią do `x`                                                |
| `include container tag "x"`                 | elementy w zakresie danego rodzaju z danym znacznikiem (`kind:container tag:x`)                               |
| `layout …`                                  | algorytm, kierunek i odstępy dla widoku (domyślny algorytm: `layered`)                                        |
| `pin a below b`                             | `PinHint` z położeniem `Below`                                                                                |
| `pin a at 10, 20 size 120, 60`              | `PinAtHint` z pozycją i opcjonalnym rozmiarem (jawny wybór swobodnego rozmieszczenia)                         |
| `route a -> b via 1, 2 from … to …`         | `RouteHint`: punkty załamania, wyjścia i wejścia (współrzędne 0–1 względem prostokąta)                        |
| `size a 200, 80`                            | `SizeHint`: rozmiar elementu w tym widoku, zachowywany w każdym układzie                                      |
| `rotate a 30`                               | `RotateHint`: obrót o 30° zgodnie z ruchem wskazówek zegara wokół środka elementu (tylko elementy bez dzieci) |
| `connector "A" a -> b`                      | `ConnectorHint`: linia narysowana jako para łączników albo jako łącznik międzystronicowy przy jednym końcu    |
| `align a b horizontally`                    | `AlignHint` (domyślnie oś pozioma)                                                                            |
| `order a b c`                               | `OrderHint`                                                                                                   |
| `login = scenario "Log in" { … }`           | `model.scenarios[]`: `{ id, name, steps }`; w elemencie identyfikator to `shop.login`                         |
| `view v of login`                           | `view.scenario`: widok rysuje scenariusz jako diagram sekwencji lub na elementach                             |
| `theme dark`                                | `model.theme` (w widoku: `view.theme`)                                                                        |
| `notation er:chen`                          | `view.notation`                                                                                               |
| `theme brand extends dark { … }`            | `model.themes[]`: `{ name, extends?, …keys, nodes? }`                                                         |
| `kind phase = process { … }`                | `model.kinds[]`: `{ name, base?, shape?, style?, compartments? }`                                             |
| `attribute "x"` pod elementem               | wiersz przegródki `attribute` elementu: `compartments[]`: `{ name, lines }`                                   |
| `style container { fill "#438dd5" }`        | `model.styles[]`: `{ target: 'elements', kind, tag?, style }`                                                 |
| `note n "x" right of a`                     | dekoracja `{ kind: 'note', name: 'n', placement: 'right-of' }`                                                |
| `box "x" around a b`                        | dekoracja `{ kind: 'box', around: [a, b] }`                                                                   |
| `legend below a`                            | dekoracja `{ kind: 'legend', placement: 'below', reference: a }`                                              |

Nazwa rodzaju nie jest identyfikatorem. Żaden element, żadna linia ani żaden scenariusz nie może nosić nazwy rodzaju, na żadnym poziomie zagnieżdżenia: rodzaju wbudowanego (`queue`, `decision`, …), `relationship`, `async`, `tag` (który w selektorze zaczyna znacznik), rodzaju zadeklarowanego w pliku, rodzaju, z którym zapisano element albo linię, ani aliasu biblioteki używanej w pliku (`uml`). Każdy taki konflikt jest błędem przy nazwie, podobnie linia nazwana jak element. Dzięki temu słowo w selektorze znaczy jedną rzecz. Importery nadają takiemu elementowi inny identyfikator (`queue1`).

Rodzaj elementu może być dowolnym identyfikatorem. Każdy rodzaj, który nie jest wbudowany, jest akceptowany z ostrzeżeniem; kolejne rodzaje mogą pochodzić z bibliotek (zob. niżej). Rodzaj mówi, czym jest element: bloki stylów i motywy wybierają według niego, a eksport BPMN go odczytuje. Wbudowanych jest trzynaście rodzajów, słów, które nie należą do żadnej notacji. Każdy rysuje własny kształt, który zastępuje `shape`:

| Rodzaj                             | Kształt    | Rodzaj         | Kształt   |
| ---------------------------------- | ---------- | -------------- | --------- |
| `person`                           | `person`   | `start`, `end` | `stadium` |
| `system`, `container`, `component` | `rounded`  | `note`         | `note`    |
| `database`                         | `cylinder` | `group`        | `rect`    |
| `queue`                            | `queue`    | `port`         | `port`    |
| `process`                          | `rounded`  |                |           |
| `decision`                         | `rhombus`  |                |           |

Element z elementami podrzędnymi jest rysowany jako granica wokół nich niezależnie od kształtu, chyba że ma `style` zapisany przy elemencie, kształt `frame`, `lifeline` lub `looplimit` (pętla, rysowana z ograniczeniami nad nimi i pod nimi) albo rodzaj z UML, który ma własny rysunek (niżej), albo jest `table`, której wszystkie elementy podrzędne są `row` (`er:entity` z jej `er:attribute`): rysuje je wtedy jako wiersze pod swoją nazwą. Wiersz umieszcza i wymiaruje jego tabela; `pin`, `size` lub `rotate` na wierszu oraz `route` linii do niego są zgłaszane jako zignorowane, a przeciąganie wiersza na płótnie nic nie zmienia. Port na tabeli nie liczy się jako element podrzędny; port na wierszu czyni tabelę zwykłym kontenerem, bo wiersz nie ma własnej krawędzi na port.

Rodzaj z biblioteki z własnym rysunkiem rysuje go w lewym górnym rogu ramki, z nazwą za nim (flaga `aws:region`); zob. [libraries.md](libraries.md#rodzaje-elementów).

Dalsze rodzaje C4 oraz rodzaje UML, BPMN, ER, schematów blokowych, AWS i Google Cloud należą do ich bibliotek i zapisuje się je, jak każdy rodzaj z biblioteki, z aliasem z wiersza `use`:

| Biblioteka                 | Rodzaje elementów                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 |
| -------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `use "uml@^1"`             | klasyfikatory: `uml:class`, `uml:interface`, `uml:datatype`, `uml:enumeration`, `uml:signal`, `uml:component`, `uml:object`, `uml:part`, `uml:association`, `uml:collaboration`, `uml:collaborationuse`; pakiety: `uml:package`, `uml:model`, `uml:profile`, `uml:stereotype`; adnotacje: `uml:comment`, `uml:constraint`, `uml:generalizationset`; wdrożenie: `uml:node`, `uml:device`, `uml:executionenvironment`, `uml:artifact`, `uml:deploymentspec`; maszyny stanów: `uml:state`, `uml:region`, `uml:initial`, `uml:final`, `uml:shallowhistory`, `uml:deephistory`, `uml:entrypoint`, `uml:exitpoint`, `uml:junction`, `uml:decision`, `uml:terminate`, `uml:fork`, `uml:join`; czynności: `uml:activity`, `uml:action`, `uml:callbehavior`, `uml:sendsignal`, `uml:acceptevent`, `uml:accepttime`, `uml:objectnode`, `uml:parameternode`, `uml:inputpin`, `uml:outputpin`, `uml:flowfinal`, `uml:merge`, `uml:partition`, `uml:interruptible`, `uml:structured`, `uml:expansionregion`, `uml:expansionnode`; przypadki użycia: `uml:usecase`, `uml:actor` |
| `use "aws@^1"`             | 302 usługi AWS według kategorii (`aws:lambda`, `aws:s3`, `aws:dynamodb`, `aws:sqs`, `aws:eks`, …, zbudowane na `database`, `queue`, `container` lub `component`) i 445 zasobów (`aws:ec2instance`, `aws:s3bucket`, `aws:iamrole`, …, zbudowane na rodzaju swojej usługi); inne obrazy jako kształty (`aws:users`, `aws:internetalt1`, …); `aws:service` (fakt `category`); grupy `aws:cloud`, `aws:region`, `aws:availabilityzone`, `aws:account`, `aws:publicsubnet`, `aws:privatesubnet`, `aws:securitygroup`, `aws:autoscalinggroup`, … (zbudowane na `group`)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 |
| `use "bpmn@^1"`            | `bpmn:task`, `bpmn:usertask`, `bpmn:servicetask`, `bpmn:sendtask`, `bpmn:receivetask`, `bpmn:manualtask`, `bpmn:businessruletask`, `bpmn:scripttask`, `bpmn:subprocess`, `bpmn:transaction`, `bpmn:adhocsubprocess`, `bpmn:eventsubprocess`, `bpmn:callactivity`, `bpmn:start`, `bpmn:catch`, `bpmn:throw`, `bpmn:boundary`, `bpmn:end`, `bpmn:exclusive`, `bpmn:inclusive`, `bpmn:parallel`, `bpmn:complex`, `bpmn:eventbased`, `bpmn:dataobject`, `bpmn:datainput`, `bpmn:dataoutput`, `bpmn:datastore`, `bpmn:message`, `bpmn:annotation`, `bpmn:group`, `bpmn:pool`, `bpmn:lane`, `bpmn:choreographytask`, `bpmn:subchoreography`, `bpmn:callchoreography`, `bpmn:conversation`, `bpmn:subconversation`, `bpmn:callconversation`                                                                                                                                                                                                                                                                                                                              |
| `use "c4@^1"`              | kontenery `c4:browserapp`, `c4:mobileapp` (zbudowane na `container`); wdrożenie `c4:environment`, `c4:node` (fakt `instances`), `c4:infrastructure`, `c4:instance` (fakt `of`)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    |
| `use "er@^1"`              | `er:entity`, `er:attribute`, `er:relationship`, `er:associative`, `er:category`, `er:arc`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                         |
| `use "gcp@^1"`             | 205 produktów Google Cloud według kategorii (`gcp:cloudrun`, `gcp:cloudsql`, `gcp:bigquery`, `gcp:pubsub`, `gcp:gke`, …, zbudowane na `database`, `queue`, `container` lub `component`); `gcp:product` (fakt `category`); granice `gcp:cloud`, `gcp:project`, `gcp:region`, `gcp:zone`, `gcp:subnet`, `gcp:instancegroup`, `gcp:pod` (zbudowane na `group`)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                       |
| `use "flowchart@^1" as fc` | `fc:predefined`, `fc:preparation`, `fc:manual`, `fc:auxiliary`, `fc:merge`, `fc:extract`, `fc:collate`, `fc:sort`, `fc:delay` (zbudowane na `process`); `fc:data` i zbudowane na nim `fc:document`, `fc:documents`, `fc:manualinput`, `fc:card`, `fc:carddeck`, `fc:cardfile`, `fc:papertape`, `fc:tape`, `fc:drum`, `fc:disk`, `fc:internal`, `fc:stored`, `fc:offline`, `fc:display`; `fc:parallel`, `fc:loop`, `fc:comment`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    |

Rodzaj, rodzaj relacji, kształt, motyw lub notację biblioteki zapisuje się `alias:name`, bez spacji wokół dwukropka (`uml:class`, `-[uml:inherits]->`, `shape c4:database`, `theme acme:corporate`, `notation er:chen`). Kropka łączy identyfikator elementu (`shop.web`), więc nazwa mówi, czym jest. Dawny zapis z kropką, `uml.class`, jest błędem, który pokazuje nowy, podobnie jak dwukropek tam, gdzie stoi element (`a -> shop:web`), który wskazuje kropkę.

Niosą swój rysunek: klasa lub obiekt to prostokąt z przegródkami, które deklaruje jego rodzaj (zob. [Przegródki](#przegródki); nazwa obiektu podkreślona), podobnie typ danych, wyliczenie, sygnał i stereotyp, ze słowem kluczowym nad nazwą («dataType»); `uml:initial` i `uml:junction` to kropki, a `uml:fork` i `uml:join` to belki, wypełnione kolorem tekstu motywu; `uml:final` to pierścień; `uml:interface` to lizak z nazwą zwykłą czcionką pod spodem; stany historii to koła z H lub H*, punkt wyjścia i koniec przepływu to przekreślone koła, a `uml:terminate` to krzyżyk; akcja wysłania sygnału ma szpic, akcja przyjęcia zdarzenia wcięcie, zdarzenie czasowe to klepsydra, a akcja wywołania zachowania ma grabie; komponent i artefakt mają swoje ikony, urządzenia, środowiska wykonawcze i specyfikacje wdrożenia swoje słowa kluczowe; piny, punkty wejścia i wyjścia oraz asocjacja n-arna mają nazwę pod spodem; pule i tory to swimlane z nazwą wzdłuż lewego boku, a partycja czynności to swimlane z nazwą u góry. `uml:comment` to notatka, która należy do modelu i łączy się z tym, co objaśnia, przez `-[uml:annotates]->`; `note` w widoku to uwaga o jednym obrazie. Element rodzaju UML, który zawiera inne, rysuje się rysunkiem swojego rodzaju: pakiet jako folder z nazwą w zakładce, węzeł jako prostopadłościan, stan jako zaokrąglony prostokąt z linią pod nazwą, czynność jako zaokrąglony prostokąt, a region przerywalny lub rozwinięcia jako przerywany. Każdy rodzaj schematu blokowego rysuje swój symbol (`fc:tape` szpulę, `fc:parallel` dwie belki bez nazwy, `fc:comment` swój tekst obok nawiasu, a linia narysowana do niego na płótnie jest zapisywana jako `-[fc:annotates]->` od niego), a rodzaj linii schematu swój znak (`-[fc:link]->` zygzak, `-[fc:transport]->` podwójny grot). Encja biblioteki `er` to tabela jej atrybutów, a jej rodzaje linii (`-[er:relates]->`, `-[er:participates]->`, `-[er:subtype]->`) rysują krotność końca jako kurzą stopkę zamiast tekstu. Ponieważ operacje schematu są zbudowane na `process`, a nośniki na `fc:data`, `style process { … }` i `include fc:data` sięgają ich wszystkich. `fc:loop` jest rysowana wokół powtarzanych kroków z ograniczeniami początku i końca, a `fc:predefined` to prostokąt z belką po każdej stronie, którego elementy podrzędne są jego definicją. Rysunek zależy od nazwy biblioteki, więc `u:class` po `use "uml@^1" as u` także rysuje klasę. Krótka nazwa, taka jak `class`, to nieznany rodzaj, z ostrzeżeniem, które mówi, która biblioteka go ma.

Rodzaje BPMN to po jednym na element BPMN; to, co BPMN rysuje jako znacznik, jest faktem podanym przez element: `late = bpmn:boundary "2 dni" on review trigger timer interrupting false`, `review = bpmn:usertask "Sprawdź" loop parallel`, `ok -> pay "tak" condition "zatwierdzone"`. Notacja jest z nich rysowana. `bpmn:event`, `bpmn:gateway` i `bpmn:data` są podstawami pozostałych, więc `style bpmn:event { … }` obejmuje każde zdarzenie; żaden element nie jest żadnym z nich. Nazwy sprzed tej wersji (`bpmn:user_task`, `-[bpmn:message]->`, …) są błędami pokazującymi, co teraz napisać; w regule stylu, deklaracji rodzaju lub selektorze widoku wskazują sam rodzaj i mówią, jak teraz zapisuje się jego elementy. Groty asocjacji to jej fakt `towards` (`none`, `target` lub `both`). `gatewayMarker false` rysuje `bpmn:exclusive` bez jego X.

Niektóre rodzaje mają też własny rozmiar, który zastępuje wiersz `size` widoku: lizak ma 24 × 24, aktor 48 × 64, a węzeł końcowy 32 × 32 (węzeł początkowy to kropka 28 × 28, jak każde koło bez nazwy); stany historii mają 28 × 28, `uml:decision` i `uml:merge` 40 × 40, pin 12 × 12, a punkt wejścia lub wyjścia 16 × 16. Węzły początkowy i końcowy, fork, join, złącze, `uml:decision`, `uml:merge`, stan historii, terminate, koniec przepływu i węzeł rozwinięcia nie rysują nazwy, chyba że się ją poda: `begin = uml:initial` to kropka, a `begin = uml:initial "Start"` kropka z nazwą Start.

- Rodzaj zapisany jako kształt (`a = cylinder "DB"`) lub inną wielkością liter (`Person`) daje ostrzeżenie, które wskazuje rodzaj rysujący ten kształt (`database`) albo rodzaj, z którym pomylono zapis.
- W rodzajach, których obrys niesie znaczenie, `shape` nadający im obrys innego takiego rodzaju daje ostrzeżenie: `style check { shape person }` dla `check = decision "In stock?"`. Rodziny to osoba (`person`, `actor`), decyzja (`rhombus`) oraz początek i koniec (`stadium`, `circle`, `ellipse`); w obrębie rodziny każdy kształt jest dozwolony (`start` z `shape circle`). Rodzaj wbudowanej biblioteki wnosi swój rysunek, więc jego obrys jest osobną rodziną, chyba że należy do jednej z powyższych: `style paid { shape person }` dla `uml:state` również daje ostrzeżenie; biblioteka wczytana z dysku nie jest jeszcze sprawdzana. Każdy inny rodzaj przyjmuje dowolny kształt.

Element `person` jest rysowany jako ludzik z kresek, z nazwą pod spodem. Ponieważ nazwa leży bezpośrednio na płótnie, jej kolor pochodzi z `labelText` motywu (ustawienie `fontColor` stylu ma pierwszeństwo, a `style` zapisany przy elemencie zachowuje czerń z draw.io). Wypełnienie elementu określa kolor głowy, a ustawienie motywu `style person { fontColor }` określa kolor nazwy tylko wtedy, gdy `shape` przedstawia osobę jako wypełniony prostokąt.

Dostępne algorytmy układu to `layered` (domyślny), `tree`, `grid`, `radial`, `force`, `fixed` i `sequence` (opis każdego z nich znajdziesz w [podręczniku użytkownika](guide/layouts.md)). Każda inna nazwa zostaje zachowana, ale uruchamiany jest silnik układu warstwowego, a w wierszu `layout` pojawia się ostrzeżenie.

## Przegródki, końce i `on`

Wiersze w przegródkach elementu, to, co linia mówi o swoich końcach, i element, do którego jest przypięte zdarzenie brzegowe, to klauzule języka, więc edytor je sprawdza, podpowiada i przemianowuje to, co wskazują:

| Klauzula           | W       | Co oznacza                                                                         |
| ------------------ | ------- | ---------------------------------------------------------------------------------- |
| `<przegródka> "…"` | element | jeden wiersz przegródki, którą nazywa to słowo; może występować wielokrotnie       |
| `source …`         | relacja | jej koniec źródłowy: rola i fakty końca (zob. [Końce linii](#końce-linii))         |
| `target …`         | relacja | jej koniec docelowy, tak samo                                                      |
| `on <element>`     | element | element lub linia, do których ten jest przypięty, np. zadanie zdarzenia brzegowego |
| `in <grupa> …`     | oba     | grupy, do których należy, nie będąc w nich rysowany                                |

```
use "uml@^1"

model {
  order = uml:class "Order" classifier "entity"
    attribute "id: UUID"
    attribute "total: Money"
    method "place()"
    method "cancel()"
  first = uml:object "first: Order"
    slot "id = 42"
  paid = uml:state "Paid"
    behavior "entry / notify()"
  line = uml:class "OrderLine"
  order -[uml:associates]-> line
    source "order" multiplicity "1" composite qualifier "id: UUID"
    target "lines" multiplicity "1..*" navigable
}
```

### Przegródki

Rodzaj deklaruje przegródki, które rysują jego elementy, w kolejności, a słowo dodające wiersz do każdej z nich to nazwa przegródki. Rodzaje biblioteki `uml` deklarują te:

| Rodzaj            | Przegródki, w kolejności rysowania                                                                |
| ----------------- | ------------------------------------------------------------------------------------------------- |
| `uml:class`       | `parameter` (parametry szablonu, w przerywanej ramce w prawym górnym rogu), `attribute`, `method` |
| `uml:object`      | `slot`                                                                                            |
| `uml:interface`   | `attribute`, `method`                                                                             |
| `uml:datatype`    | `attribute`, `method`                                                                             |
| `uml:enumeration` | `literal`, `attribute`, `method`                                                                  |
| `uml:signal`      | `attribute`                                                                                       |
| `uml:stereotype`  | `attribute`                                                                                       |
| `uml:state`       | `behavior` (entry, do, exit i przejścia wewnętrzne)                                               |
| `uml:usecase`     | `extension`, z nagłówkiem „extension points”                                                      |

Rodzaj zadeklarowany w dokumencie deklaruje własne przez `compartment name` (zob. [własne rodzaje](#własne-rodzaje)), po przegródkach rodzaju, na którym się opiera, a rodzaj z biblioteki przez `compartments` w manifeście (zob. [libraries.md](libraries.md#rodzaje-elementów)):

```
kind requirement = process {
  compartment risk
  compartment verify
}

model {
  login = requirement "Log in" risk "high" verify "by test"
}
```

- Wiersze przegródki to wolny tekst, który DiaDraw rysuje, ale nie czyta. Wiersz nie jest celem relacji: część albo zagnieżdżony stan, z którym łączą się inne elementy, jest elementem podrzędnym.
- Klauzule mogą stać w osobnych wierszach po nagłówku deklaracji, jak wyżej. Wiersze każdej przegródki zachowują kolejność zapisu, a kolejność rodzaju jest kolejnością rysowania.
- Element jest rysowany jako prostokąt z przegródkami, gdy ma wiersz w którejś z nich albo gdy jego rodzaj rysuje ją nawet pustą: `uml:class`, `uml:datatype`, `uml:signal` i `uml:stereotype` zawsze pokazują przegródkę atrybutów, `uml:enumeration` swoje literały, a `uml:object` swoje sloty. `uml:state` zachowuje zaokrąglone rogi; `uml:interface` z operacjami jest prostokątem, a bez nich lizakiem.
- Słowo, dla którego rodzaj nie ma przegródki, jest błędem, który mówi, jakie przegródki rodzaj ma albo o którą klauzulę chodziło (`tech "Go"` w kontenerze: classifier?), a wiersz jest pomijany. Rdzeń zna rodzaje wbudowane, zadeklarowane w dokumencie i rodzaje bibliotek wbudowanych; bibliotekę na dysku sprawdzają aplikacje i `diadraw check`, które tak samo zgłaszają wiersze jej rodzajów jako błędy. Wiersze rodzaju, którego nikt nie zna, są zachowywane, po ostrzeżeniu o nieznanym rodzaju.
- Przegródka nie może nosić nazwy innej klauzuli (`classifier`, `shape`, `tag`, `description`, `style`, `prop`, `multiplicity`, `on`, `source`, `target`), faktu końca (`navigable`, `not`, `composite`, `shared`, `owned`, `qualifier`), słowa rozpoczynającego instrukcję (`group`, `use`, `model`, `view`, `theme`, `kind`), `compartment` ani klucza stylu elementu (`fill`, …, klucze wymienione w [Diagramy swobodne](#diagramy-swobodne) oraz `abstract`, `interface`, `aspect`, `horizontal`, `whiteSpace`, `iconBackground`, `side`), bo każde z nich w osobnym wierszu czyta się jako ono samo. Rodzaj, który ponownie deklaruje przegródkę swojej bazy, dostaje ostrzeżenie.
- Relacja nie ma przegródek: słowo przegródki w relacji jest błędem.

### `on`

- `on` wskazuje element tak jak koniec linii: od najbliższego zakresu na zewnątrz, zadeklarowany wcześniej lub później, w tym samym wierszu co `on`. Mówi, do czego element należy, a nie gdzie jest rysowany: umieszcza go widok. Nie może wskazywać samego elementu, tego, co on zawiera, ani elementu, który z kolei jest przypięty do niego. Usunięcie elementu usuwa to, co jest do niego przypięte, a zmiana jego nazwy przepisuje `on`. Wiersze przegródek i `on` należą do elementów, a `source` i `target` do linii; zapisane przy niewłaściwym są błędem.
- Import z PlantUML zapisuje składniki klas jako wiersze `attribute` i `method` (składniki obiektu jako `slot`, wartości wyliczenia jako `literal`), liczności jako końce, a stereotypy jako klasyfikatory. Import z draw.io zapisuje wiersze ramki klasy (stosowej listy draw.io ze składnikiem UML, separatorem lub «słowem kluczowym» w nagłówku) tak samo, a eksport zapisuje je z powrotem jako wiersze. Składniki rodzaju bez przegródek (`class Dev <<device>> { … }`) są pomijane z uwagą. Ramka klasy draw.io ma dwie sekcje, więc eksport pomija pozostałe przegródki rodzaju (`parameter` klasy, `attribute` wyliczenia, `behavior` stanu). Import BPMN zapisuje `attachedToRef` zdarzenia brzegowego jako `on`, a eksport BPMN zapisuje `on` z powrotem jako `attachedToRef`.
- `in` opisuje [Przynależność do grup: `in`](#przynależność-do-grup-in).
- Klucze właściwości, które te klauzule zastępują (`uml.attributes`, `uml.methods`, `uml.sourceMultiplicity`, `uml.targetMultiplicity`, `bpmn.attachedTo` i `bpmn.attachedToRef`), są błędami, które pokazują klauzulę do zapisania.
- Podobnie klucze BPMN, które zastępują rodzaje i fakty biblioteki bpmn (`bpmn.type`, `bpmn.loop`, `bpmn.loopType`, `bpmn.eventDefinitions`, `bpmn.parallelMultiple`, `bpmn.isInterrupting`, `bpmn.cancelActivity`, `bpmn.isForCompensation`, `bpmn.triggeredByEvent`, `bpmn.instantiate`, `bpmn.eventGatewayType`, `bpmn.isCollection`, `bpmn.initiatingParticipantRef`, `bpmn.default`, a na linii `bpmn.isDefault`, `bpmn.condition`, `bpmn.associationDirection`): każdy błąd pokazuje, co zapisać (`loop parallel`, `trigger timer`, `default true`, `condition "approved"`). `bpmn.condition` zdarzenia warunkowego pozostaje właściwością: to jest to, co nazywa wyzwalacz zdarzenia. Przy rodzaju biblioteki bpmn, który nie ma takiego faktu, błąd mówi, by usunąć klucz, z wyjątkiem `bpmn.triggeredByEvent "true"` podprocesu ad hoc lub transakcji, atrybutu BPMN, którego nie przechowuje żaden fakt: zachowuje się go jako `prop "bpmn.attr.triggeredByEvent"`, tak jak robi to import BPMN. Zachowany `bpmn.attr.<name>` to ten sam błąd tam, gdzie fakt rodzaju mówi ten atrybut przy jego typie BPMN (`isInterrupting` zdarzenia początkowego, `default` bramki, `associationDirection` asocjacji), aby fakt miał jeden zapis, oraz błąd tam, gdzie eksport sam zapisuje atrybut: z właściwości, którą pokazuje błąd (`id` przy każdym elemencie, `processRef` puli, `calledElement` czynności wywołania, `dataObjectRef` odwołania do obiektu danych, `messageRef` przepływu komunikatów, chyba że mówi go jego fakt `message`), albo z samego elementu (`name`, który błąd pokazuje jako nazwę lub etykietę linii, `sourceRef` i `targetRef` linii, `categoryValueRef` grupy, także jako `prop "bpmn.<name>"`). `prop "bpmn.messageRef"` przepływu komunikatów obok jego faktu `message` to także błąd. Atrybut schematu BPMN (`implementation`, `messageRef`, `startQuantity`…), który eksport zapisuje z powrotem z `prop "bpmn.<name>"`, ma tylko ten zapis, tak jak zapisuje go import (`prop "bpmn.messageRef"` zadania wysłania), a jego `bpmn.attr.<name>` to błąd, który go pokazuje. Atrybut dostawcy, atrybut o wycofanym kluczu i atrybut, który eksport czyta do czegoś innego (`messageRef` zdarzenia, należący do definicji komunikatu; `isExecutable`, należący do procesu puli), pozostają `bpmn.attr.<name>`, tak jak zachowuje je import. Asocjacja danych nie ma w BPMN nazwy, więc jej etykieta nie jest zapisywana. Te zasady obowiązują też elementy rodzajów spoza bibliotek, według typu BPMN, który nadaje im eksport (`group` i rodzaj na nim zadeklarowany to grupa), bez zasad faktów. Typ zwykłej linii wynika przy eksporcie z jej końców, więc jej `name` w obu zapisach jest tylko usuwany. `prop "bpmn.isExecutable"` bez przedrostka poza pulą oraz `prop "bpmn.messageRef"` zdarzenia bez wyzwalacza komunikatu to błędy, które pokazują zachowany zapis (wyzwalacz komunikatu to `trigger message` albo `trigger multiple` lub `parallelmultiple`, którego `bpmn.triggers` wymienia message lub nic), albo `trigger message` dla zdarzenia rodzaju bpmn, które nie zapisuje wyzwalacza.

### Linie na liniach

Linię, która ma nazwę, można wskazać tam, gdzie wskazuje się element: w `on` elementu i jako koniec innej linii. Klasa asocjacyjna UML i notatka o linii siedzą `on` niej, a zależność może się na niej kończyć:

```
use "uml@^1"

model {
  student = uml:class "Student"
  course = uml:class "Course"
  enrol = student -[uml:associates]-> course "enrols in"
  enrolment = uml:class "Enrolment" on enrol
    attribute "grade: Grade"
  rule = note "Closes at week 3" on enrol
  audit = uml:class "Audit"
  audit -[uml:depends]-> enrol
}
```

- Wskazać można tylko linię zadeklarowaną z nazwą (`enrol = …`), i tylko tą nazwą: linia zadeklarowana w bloku elementu to nadal `enrol`, bez ścieżki bloku. Linia bez nazwy nie ma czego zapisać, więc najpierw ją nazwij. Nazwa elementu ma pierwszeństwo przed taką samą nazwą linii. Linia może być zadeklarowana przed tym, co ją wskazuje, albo po nim.
- To, co jest `on` linii, jest rysowane z przerywanym łącznikiem od swojej krawędzi do środka linii, tak jak UML rysuje klasę asocjacyjną i kotwicę notatki. Linia, która kończy się na linii, jest prowadzona do jej środka jako osobna linia, z grotem. Notatkę o linii zapisuje się więc `on` niej.
- Linia nie może kończyć się na sobie ani na linii, która z kolei kończy się na niej.
- Widok rysuje łącznik albo linię na linii, gdy pokazuje tę linię i drugi koniec.
- Usunięcie linii usuwa linie, które się na niej kończą, tak jak usunięcie elementu usuwa linie, które go dotykają. Element na niej zostaje, na niczym. Element `on` elementu (zdarzenie brzegowe) należy do niego i znika razem z nim, ale klasa czy notatka na linii ma własne składniki i tekst, których usunięcie linii nie powinno zabierać. Zmiana nazwy linii przepisuje to, co ją wskazuje, a linia, którą coś wskazuje, zachowuje nazwę.
- Import z draw.io czyta pierwszą przerywaną krawędź bez strzałek i etykiety od kształtu do krawędzi jako `on`, a każdą inną krawędź, której końcem jest krawędź, jako linię na tej linii. Eksport zapisuje oba z powrotem jako krawędzie.

### Końce linii

`source` i `target` mówią, co linia mówi o każdym ze swoich końców, tak jak UML mówi o końcach asocjacji. Po słowie kluczowym stoi opcjonalna rola, a potem fakty końca, w dowolnej kolejności, wszystkie w wierszu słowa kluczowego:

| Fakt               | Mówi                                                                       | Rysunek                                           |
| ------------------ | -------------------------------------------------------------------------- | ------------------------------------------------- |
| `"rola"`           | rolę, jaką gra element na tym końcu, zaraz po słowie kluczowym             | obok końca                                        |
| `multiplicity "…"` | ile ich jest na tym końcu: `1`, `0..1`, `1..*`                             | obok końca, naprzeciw; kurza stopka na linii `er` |
| `navigable`        | drugi koniec sięga tego                                                    | otwarty grot                                      |
| `not navigable`    | nie sięga                                                                  | krzyżyk                                           |
| `composite`        | element na tym końcu to całość, do której należą części na drugim końcu    | wypełniony romb                                   |
| `shared`           | element na tym końcu trzyma drugi, który żyje sam                          | pusty romb                                        |
| `owned`            | koniec należy do elementu na drugim końcu                                  | kropka                                            |
| `qualifier "…"`    | klucz, który wybiera element na drugim końcu; może występować wielokrotnie | prostokąt przy elemencie końca                    |

- `composite` i `shared` stoją przy końcu całości, gdzie rysowany jest romb, a kwalifikator przy końcu, przy którego elemencie rysowany jest jego prostokąt. Tekst mówi to, co widzi czytelnik; import lub eksport dla narzędzia UML, którego metamodel trzyma agregację na drugim końcu, to tłumaczy.
- Romb, grot lub krzyżyk końca należy do wyglądu linii, tak jak rysunek jej rodzaju: leży nad wyglądem rodzaju i motywem, a pod blokami stylu, które nazywają linię, więc `style pay { startArrow none }` nadal go usuwa. Koniec, który nie mówi nic o nawigowalności ani agregacji, zachowuje grot z wyglądu linii.
- Koniec pisze się raz, ze wszystkimi faktami. Fakt podany dwa razy to ostrzeżenie, tak samo jak koniec, który nic nie mówi, albo pusty tekst (`multiplicity ""`); `composite` razem z `shared` albo `navigable` razem z `not navigable` to błąd. Za każdym razem wygrywa ostatni.
- Urwany fakt (`multiplicity` bez tekstu, `not` bez `navigable`), błędnie napisany, rola zapisana po faktach albo fakt bez swojego końca (`a -> b composite`) to błąd, który pokazuje, co napisać.
- `navigable` ma dwie pisownie, bo koniec ma trzy stany: nic nie mówi (decyduje wygląd linii), jest nawigowalny (grot) albo nie jest (krzyżyk). `not navigable` to słowo samego UML na trzeci, a `not` nie przyjmuje niczego innego.
- Fakty kończą się z wierszem słowa kluczowego, więc następny wiersz zawsze zaczyna własną klauzulę lub instrukcję. `source` i `target` są gdzie indziej nazwami: w osobnym wierszu, a po nich `=`, `.` lub strzałka, zaczynają deklarację lub linię (`source = queue "In"`, `target -> db`).
- `uml:associates` z biblioteki uml to asocjacja, rysowana jako zwykła linia. `uml:composes` i `uml:aggregates` to asocjacje, których koniec źródłowy jest z góry ustawiony na `composite` lub `shared`: `a -[uml:composes]-> b` mówi to samo, co `a -[uml:associates]-> b source composite`. Własne fakty linii mają pierwszeństwo przed faktami jej rodzaju, z ostrzeżeniem, gdy któryś przeczy rodzajowi wbudowanej biblioteki (`-[uml:composes]-> … source shared`), a biblioteka podaje końce ustawione przez swoje rodzaje w polu `ends` manifestu (zob. [biblioteki](libraries.md#the-manifest)).
- `<->` rysuje grot na każdym końcu i nic nie mówi o końcach; na asocjacji `navigable` mówi, którego końca sięga drugi.
- `print` zapisuje każdy koniec, który coś mówi, w osobnym wierszu pod nagłówkiem linii, a jego fakty w kolejności z tabeli.
- Stare `multiplicity "src" "tgt"` przy linii jest błędem, który pokazuje końce do zapisania (`source multiplicity "1" target multiplicity "*"`); jego wartości są nadal czytane, więc rysunek zostaje, dopóki plik nie zostanie poprawiony. Koniec zmieniony w inspektorze zapisuje oba końce na jego miejscu.
- Import z draw.io czyta linię jako `uml:associates` z końcami, gdy ma romb lub krzyżyk na końcu albo liczność w etykiecie przy jednym z końców i żadnego grotu poza otwartym (numerowane kroki na strzałkach schematu blokowego zostają etykietami). Wypełniony romb to `composite`, pusty `shared`, krzyżyk `not navigable`, otwarty grot `navigable`, a etykieta przy końcu, także własna etykieta linii, tak jak umieszczają ją szablony UML draw.io, to jego liczność, a w przeciwnym razie jego rola. Groty, które czytają końce, mówią wtedy końce, więc własny styl linii zachowuje tylko te, których nie czyta żaden koniec (np. klasyczny, wypisany tam, gdzie draw.io rysuje go domyślnie). Koniec, który później mówi o nawigowalności lub agregacji tam, gdzie ten styl wciąż ustawia inny grot lub wypełnienie, daje ostrzeżenie, bo własny styl linii wygrywa. Eksport do draw.io zapisuje końce z powrotem jako groty, ponad stylem draw.io zaimportowanej linii, i jako etykiety przy końcach.
- Import z PlantUML czyta asocjacje diagramu klas tak samo: `*--`, `o--`, `x--` oraz `-->` i `--` między prostokątami klas (klasami, obiektami, typami danych, wyliczeniami, sygnałami i stereotypami) albo z licznością to `uml:associates` z końcami.
- Na stronie z paletą Entity Relation z draw.io import czyta zamiast tego kurze łapki (`ERmandOne`, `ERone`, `ERzeroToOne`, `ERoneToMany`, `ERzeroToMany`, `ERmany`) i etykiety Chena przy końcach (`1`, `N`, `M`, `(1,1)`) jako liczności linii `er:relates` i `er:participates` (zob. [biblioteki](libraries.md#biblioteki-wbudowane)); eksport nie zapisuje etykiety dla liczności, którą jej kurza łapka już rysuje, i na nowo rysuje kurzą łapkę końca zmienionego od tamtej pory.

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

- `in` wymienia jedną grupę lub więcej, każdą od najbardziej wewnętrznego zakresu na zewnątrz, zadeklarowaną przed lub po, w tym samym wierszu co `in`. Mogą go mieć elementy i linie; to jedna klauzula, zapisywana raz. Na linii stoi w nagłówku, przed wierszami `source` i `target` (zapisane w wierszu końca kończy fakty tego końca). Po pierwszej grupie słowo innej klauzuli lub fakt końca (`tag`, `source`, `shared` …), wiersz przegródki albo fakt tekstowy kończy listę; fakt, którego wartością jest słowo lub nazwa, jej nie kończy, więc fakty stoją przed `in` ([Fakty rodzajów](#fakty-rodzajów)). Dlatego tak nazwana grupa najwyższego poziomu idzie pierwsza, a zagnieżdżoną pisze się ścieżką z `.` (`p.source`) albo stawia pierwszą, gdy element w tym miejscu zajmuje każdą taką ścieżkę.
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

## Właściwości odczytywane przez DiaDraw

`prop "key" "value"` zapisuje dowolny klucz. `drawio.id` oznacza element zaimportowany z draw.io, którego wygląd to jego bloki tagów, bloki rodzaju z tagiem, bloki, które go nazywają, i własny `style "…"`, a klucze zaczynające się od `bpmn.` przechowują szczegóły BPMN na potrzeby importu i eksportu BPMN. Wśród nich, dopóki szczegóły wyzwalacza nie są faktami: `bpmn.triggers` wymienia, co łączy zdarzenie `trigger multiple` (`"message,timer"`), `bpmn.definitionIds` identyfikatory jego definicji zdarzeń, a `bpmn.timer`, `bpmn.messageRef` i podobne to, co każda z nich nazywa. Przepływ komunikatów nazywa niesiony komunikat faktem `message`, gdy diagram rysuje ten komunikat, a w przeciwnym razie zachowuje `bpmn.messageRef`. `bpmn.element` mówi, jakim typem BPMN był element, gdy jego rodzaj obejmuje kilka typów (`"implicitThrowEvent"` dla `bpmn:throw`, `"dataStore"` dla `bpmn:datastore`); typ, którym rodzaj nie może być, albo klucz przy rodzaju spoza biblioteki bpmn daje ostrzeżenie i zapisywany jest własny typ rodzaju. `bpmn.multiplicity` zachowuje granice puli z `multiple true` jako `"min..max"`, gdy nie są 2..2 (`"0..10"`, `".."` gdy ich brak), a `bpmn.attr.<name>` każdy inny atrybut, zapisywany z powrotem tak, jak był. W wierszu zaimportowanym z tabeli Entity Relation z draw.io `drawio.key` to tekst jego kolumny klucza, gdy mówi więcej niż fakty wiersza (numerowany `FK1`; eksport zapisuje go, dopóki mówi te same fakty co wiersz, a w przeciwnym razie oznaczenia faktów wiersza, `PK,FK`), a `drawio.keyWidth` i `drawio.nameWidth` to szerokości jego komórek klucza i nazwy; eksport do draw.io odtwarza z nich komórki wiersza, a typowi dodanemu od czasu importu daje połowę wiersza obok klucza, gdy zachowana szerokość nazwy nie zostawia mu miejsca, a w przeciwnym razie co najmniej jej ćwierć. Zachowują wygląd wiersza z draw.io; to, czym wiersz jest (`key true`, `alternate "AK1"`), zapisuje się jako jego fakty. Na zaimportowanym kształcie er zachowany `drawio.style` podąża przy eksporcie za elementem: jego podkreślenie, kreski, podwójna elipsa i podwójny romb mówią to, co element deklaruje. `drawio.derived "1"` oznacza element, który import z draw.io utworzył dla czegoś, co draw.io rysuje jako część innego kształtu (zdarzenie początkowe podprocesu zdarzeniowego); eksport do draw.io go pomija, chyba że prowadzi do niego linia.

## Rodzaje elementów z bibliotek

Biblioteka może dodawać rodzaje elementów (pole `kinds` w manifeście, zob. [libraries.md](libraries.md#rodzaje-elementów)). Dokument odwołuje się do nich przez alias biblioteki, tak samo jak do jej kształtów:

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

- Element rodzaju z biblioteki przybiera kształt przypisany do tego rodzaju (rysunek z biblioteki lub kształt podstawowy) i jego kolory, chyba że określa własny `shape` lub `style`. Jeśli ma elementy podrzędne, jest rysowany jako ramka z etykietą zawierającą jego klasyfikatory, a bez nich stereotyp rodzaju (`Jobs [queue]`), tak jak rodzaje C4, z rysunkiem rodzaju, jeśli go ma, w rogu. Rodzaj rysowany jako `looplimit` jest rysowany jako pętla wokół nich, a elementy podrzędne rodzaju zamkniętego są jego definicją, rysowaną tylko w widoku tego elementu (zob. `*` w [Widokach i selektorach](#views-and-selectors)).
- Rodzaj jest przechowywany w zapisanej postaci, `acme:topic`, więc zachowuje się zarówno w modelu, jak i w tekście generowanym na jego podstawie.
- Jeśli aliasu rodzaju nie zadeklarowano w żadnym `use`, parser zgłasza ostrzeżenie. Jeśli biblioteka nie ma takiego rodzaju, `diadraw check`, `diadraw render` oraz edytor zgłaszają ostrzeżenie, tak jak w przypadku nieznanego kształtu, a element jest rysowany jako prostokąt w domyślnych kolorach. W obu przypadkach dokument nadal jest przekształcany w model.
- Rodzaje z bibliotek mają zawsze nazwę kwalifikowaną, więc nigdy nie kolidują z rodzajami wbudowanymi ani ze sobą nawzajem.
- Biblioteka, która oferuje kilka notacji (`notations` w manifeście), pozwala widokowi rysować jej rodzaje inaczej za pomocą `notation alias:nazwa`, na przykład `notation er:chen`. Notacja zmienia tylko sposób rysowania rodzajów tej biblioteki w danym widoku (kształt, rozmiar, klucze stylu oraz to, czy krotności linii rysują się jako kurze stopki, czy jako tekst), nigdy model; pozostałe rodzaje rysują się jak zwykle. Nazwa bez aliasu (`notation chen`) jest błędem, a notacja, której biblioteka nie ma, ostrzeżeniem. Bez `notation` widok rysuje rodzaje tak, jak rysuje je sama biblioteka. Biblioteka `er` oferuje `er:chen` (atrybuty jako owale wokół encji, związek binarny jako romb), `er:idef1x` (obszar klucza, kropki z P i Z, zaokrąglone encje zależne) i `er:barker` (podtypy wewnątrz nadtypu bez własnych atrybutów). Taka notacja rysuje inne pola i linie niż model; eksport do draw.io zapisuje te strony we własnym rysunku biblioteki. Import z draw.io zapisuje `notation er:chen` na stronie narysowanej rombami i owalami Chena lub kołami specjalizacji EER, a `notation er:barker` na stronie z zagnieżdżonymi podtypami Barkera, gdy nic na stronie nie należy do innej notacji; owal Chena zachowuje swoje miejsce z draw.io jako `pin`, a koło EER staje się zbiorem kategorii (zob. [Zbiory kategorii i łuki wykluczające](#zbiory-kategorii-i-łuki-wykluczające)).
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

`team-flows` to przykładowy manifest z [libraries.md](libraries.md#fakty).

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

## Odwołania

Identyfikator relacji pochodzi od jej punktów końcowych, chyba że nadano jej nazwę. Identyfikatory wyprowadzone z końców relacji zależą od krawędzi: zmiana punktu końcowego zmienia identyfikator, a usunięcie pierwszej z dwóch równoległych krawędzi zmienia `a->b#2` w `a->b`. Trasa wskazuje linię przez jej końce, `route a -> b #2`, nigdy przez wyprowadzony identyfikator: zmiana nazwy elementu zmienia końce także w trasie, a przepięcie linii na płótnie zapisuje na nowo końce jej trasy. Nadanie krawędzi nazwy, `pay = a -> b`, przypisuje jej identyfikator `pay` na stałe: zmiana punktów końcowych ani kolejności go nie zmienia, więc `route pay …` nadal obowiązuje (o tym, kiedy nazywać krawędzie, przeczytasz w sekcji [Identyfikatory relacji](guide/relationships.md#identyfikatory-relacji) w podręczniku użytkownika). Nazwa jest używana bez zmian niezależnie od miejsca deklaracji relacji (nie jest poprzedzana ścieżką elementu nadrzędnego). Musi być unikatowa wśród relacji, ale może się pokrywać z nazwą elementu. Nadanie nazwy jednej krawędzi nie przesuwa wyprowadzonych identyfikatorów pozostałych. Funkcja `print` zapisuje identyfikator będący nazwą jako `name = …`; identyfikatorów, które nie są nazwami (np. pochodzących z JSON), nie da się zapisać i po ponownym odczycie zostaną wyprowadzone z punktów końcowych.

Odwołanie z kropkami jest rozwiązywane od najbardziej wewnętrznego zakresu ku zewnętrznym: wewnątrz `shop { … }` zapis `web` oznacza `shop.web`, a `shop.web` działa wszędzie. Selektory i wskazówki w widoku są rozwiązywane w taki sam sposób względem zakresu widoku, więc `view checkout of shop { pin db below web }` i `view checkout of shop { route web -> db … }` są poprawne. Port jest dzieckiem, więc `api.http` wskazuje port `http` elementu `api` tak jak każde dziecko.

## Diagnostyka

Parsowanie nigdy nie zgłasza wyjątków. Parser sam wznawia pracę po błędzie składni: oznacza instrukcję, której nie udało się rozpoznać, i pomija tekst do końca jej bloku lub do następnego wiersza rozpoczynającego poprawną w tym miejscu instrukcję. Dzięki temu pozostała część pliku nadal jest przekształcana w model. Wiersz rozpoczynający wewnątrz bloku instrukcję najwyższego poziomu (`view v {`, `style …`) kończy ten blok, więc brakujący `}` kosztuje jeden komunikat, a następny blok nadal jest parsowany.

Każdy błąd składni mówi, czego parser oczekiwał i co znalazł (`Expected an element kind after =, such as container, found "}"`), a pominięty tekst cytuje raz i w całości (`Unexpected text "Handles orders"`). Wiersz dostaje jeden błąd składni, dla pierwszej pomyłki. Nawyki z innych języków dostają podpowiedź: dwukropek przed etykietą, komentarze `#`, `fill #fff` i `fill:` w blokach stylów, przecinki w listach, `person a "A"` zamiast `a = person "A"`, `technology` zamiast `classifier`, łącznik w nazwie, strzałki `<-` i `--`, `a -> b -> c`, `a -> b` poza `model`, tytuł widoku, `layout layered right` oraz ramki zakończone `end`.

Błędy modelu pochodzą z operacji rdzenia i z rozwiązywania odwołań. Wskazują fragment tekstu, którego dotyczy problem: nieznane elementy (z elementem, z którym nazwę prawdopodobnie pomylono, albo ze sposobem jego zadeklarowania), nieznane relacje w `route` i `connector`, powtórzone identyfikatory, port poza elementem lub z własnymi dziećmi, usunięta klauzula `port http north` (błąd pokazuje dziecko do zapisania i jego blok stylu), niepoprawne nazwy w `use`, powtórzone aliasy lub alias `tag` albo `relationship`.

Ostrzeżenia dotyczą wierszy, które w przeciwnym razie nic by nie zrobiły albo zrobiłyby coś innego, niż mówią:

- nieznany rodzaj elementu (z rodzajem, o który prawdopodobnie chodzi, albo z rodzajem rysującym kształt użyty jako rodzaj), rodzaj biblioteczny bez aliasu zadeklarowanego w `use` oraz `shape` sprzeczny z rodzajem;
- klucz stylu bliski znanemu, słowo tam, gdzie klucz stylu przyjmuje liczbę, blok stylu dla rodzaju, którego nie ma żaden element, `side` portu inne niż `north`, `south`, `east` lub `west` oraz `side` w bloku dla elementu lub rodzaju, który nie jest portem;
- `classifier`, `description`, `shape` lub `style` zapisane dwa razy w jednej deklaracji oraz `layout`, `theme` lub `notation` dwa razy w jednym widoku (obowiązuje ostatnie);
- `notation` widoku z aliasem, którego nie deklaruje żadne `use`, lub notacja, której jej biblioteka nie ma;
- uczestnik wykluczony przez widok sekwencji, `autonumber` w widoku, który nie rysuje scenariusza, a w widoku, który rysuje scenariusz na elementach, `autonumber` (tam numeracja jest zawsze), `connector` lub `route` oraz każdy komunikat z końcem, którego widok nie rysuje;
- widok z zakresem, który nie może nic pokazać;
- zamknięty element z elementami podrzędnymi (proces predefiniowany), którego wnętrza nie rysuje żaden widok (ani `view … of` niego, ani widok wymieniający krok w nim), oraz linia między `fc:loop` a krokiem wewnątrz niej;
- drugi `connector` dla jednej linii w widoku (wygrywa ostatni), `route` dla linii, którą widok rysuje jako łączniki, łącznik z pustym opisem lub z opisem, który mają już linie do innych elementów, łącznik, którego widok nie może narysować, oraz łącznik na linii kończącej się na linii (zob. [Łączniki](#łączniki));
- `shape` lub `description` w relacji (ignorowane).

Wiersze i kolumny są numerowane od 1. Kolumny liczy się w jednostkach kodowych UTF-16, tak jak w edytorach. Polecenie `diadraw check file.draw` wypisuje komunikaty w postaci `file:line:column: error|warning: message`.

## Zasady edycji i ponownego zapisu

1. **Bezstratne parsowanie.** Drzewo zachowuje komentarze i białe znaki.
2. **Zmiany semantyczne stają się poprawkami w tekście.** Dodanie obiektu, zmiana nazwy lub przepięcie krawędzi na płótnie zmienia najmniejszy możliwy fragment tekstu we właściwym miejscu. Przepięcie aktualizuje tylko przeniesiony punkt końcowy, zapisując go jako najkrótsze odwołanie wskazujące nowy element z miejsca deklaracji relacji. Aktualizuje też każdą trasę `route` tej linii, zapisując jej nowe końce (nazwana relacja zachowuje identyfikator i swoje `route nazwa`; identyfikatory wyprowadzone są ustalane od nowa, więc numeracja równoległych krawędzi może się zmienić; zob. [podręcznik użytkownika](guide/relationships.md#przepinanie-linii)). Edycja właściwości elementu w inspektorze (rodzaju, nazwy, `classifier`, `shape`, `tag`, `description`, `style`, `prop`) aktualizuje tylko zmienione klauzule: zmieniona wartość jest zastępowana na miejscu, wyczyszczona — usuwana, a nowa — dopisywana po ostatniej klauzuli deklaracji. Komentarze, kolejność klauzul i treść bloku elementu pozostają bez zmian (zob. [podręcznik użytkownika](guide/element-properties.md)). W taki sam sposób edytowane są etykieta relacji, `classifier`, strzałka, `tag`, `style` i `prop`. Nowa nazwa jest dopisywana na początku wiersza jako `name = ` (lub usuwana wraz z tym zapisem). Każda trasa `route` tej linii podąża za zmianą: nowa nazwa trafia do trasy, a trasa wskazująca usuniętą nazwę jest zapisywana przez końce linii. Edycja bloków stylów i motywów z płótna działa podobnie, wpis po wpisie: zmieniona wartość jest zastępowana na miejscu, wpis usuniętego klucza znika, nowy klucz jest dopisywany na końcu bloku, a nowe bloki i instrukcje motywów trafiają obok innych wpisów tego samego rodzaju (zob. [podręcznik](guide/styles-and-themes.md)). Kroki scenariusza edytowane w panelu Kroki zmieniają tylko wiersze kroków, których dotyczy zmiana: zmieniony krok jest zapisywany w swoim wierszu z zachowaniem wcięcia i komentarza na końcu wiersza, nowy krok trafia do osobnego wiersza, a przeniesiony krok zabiera ze sobą komentarze nad nim. Jeśli blok nie zapisuje każdego kroku w osobnym wierszu (na przykład ramka w jednym wierszu lub komentarz blokowy), jest zapisywany od nowa, bez komentarzy w jego wnętrzu, a aplikacja o tym informuje (zob. [podręcznik](../../guide/scenario-steps.md)).
3. **Zmiany geometrii stają się wskazówkami, nie współrzędnymi.** Przeciągnięcie zapisuje `pin`, `align` lub `order`.
4. **Swobodne obiekty również mają zapis tekstowy.** Notatki, tekst, ramki i legendy należą do widoku (`note`, `text`, `box`, `legend`; zob. [Notatki i dekoracje](#notatki-i-dekoracje)).
5. **Import zamiast zgodności składniowej.** Diagramy PlantUML, Mermaid, Structurizr i draw.io są importowane do modelu; ich składnia nie jest natywnie analizowana przez parser.

## Pułapki dla użytkowników Structurizr

- **`*` i `**`.** W `view … of shop` `include *` obejmuje tylko elementy podrzędne sklepu. `include **` dodaje sklep jako obrys wokół nich oraz elementy spoza niego, które mają linię do czegokolwiek w nim lub od czegokolwiek w nim. Druga gwiazdka oznacza sąsiadów, a nie głębszy poziom.
- **Sąsiedni system nie jest jednym prostokątem.** Structurizr rysuje system obok widoku kontenerów jako jeden prostokąt. DiaDraw rysuje sąsiada, do którego sięga linia, na przykład kontener, w obrysie jego systemu.
- **`softwareSystem` to `system`.** Wbudowane rodzaje to `person`, `system`, `container` i `component`, a obok nich `database` i `queue`; [biblioteka c4](libraries.md) dodaje kolejne.
- **`technology` to klasyfikator.** `container "API" classifier "Go"` zapisuje to, co Structurizr nazywa technologią, zarówno przy elementach, jak i przy liniach, a element może mieć kilka klasyfikatorów.
- **Kształty to rodzaje.** Style `cylinder` i `pipe` ze Structurizr to rodzaje `database` i `queue`: `db = database "Orders"` zamiast stylu na kontenerze ze znacznikiem.
- **Instancje dziedziczą linie w widoku.** `c4:instance` przejmuje linie tego, czego jest `of`, rysowane między instancjami w jednym `c4:environment`; nie ma czego kopiować, a linia zapisana między dwiema instancjami jest rysowana zamiast przejętych.

Import ze Structurizr (zob. [Architektura](architecture.md#integrations)) zapisuje to wszystko za Ciebie, z `include *` i sąsiadami wymienionymi po kolei.

## Otwarte kwestie

Otwarte zadania dotyczące języka DSL i jego edycji z płótna są śledzone na [liście zadań](backlog.md#dsl).
