# Style i motywy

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
- Selektory: `*` (każdy element), rodzaj (`container`), identyfikator elementu (`shop.db`), `tag "…"`, rodzaj lub element i znacznik (`container tag "legacy"`), `relationship`, rodzaj relacji po nim (`relationship async`, `relationship uml:inherits`) oraz `relationship` lub rodzaj relacji ze znacznikiem (`relationship async tag "legacy"`). W selektorze `relationship` i `tag` są słowami kluczowymi, więc żaden rodzaj, element, linia, scenariusz ani alias biblioteki nie może nosić żadnej z tych nazw, a `include` i `exclude` czytają `tag` tak samo. Słowo znaczy jedną rzecz, bo nazwa rodzaju nie jest identyfikatorem (zob. [Semantyka](semantics.md)): nazwa rodzaju wybiera ten rodzaj i każdy rodzaj na nim zbudowany (`style container` obejmuje `kind store = container`, `style bpmn:task` zadania użytkownika), a każda inna nazwa wybiera jeden element, jedną linię albo jeden scenariusz o tej nazwie. Zmiana nazwy elementu zmienia też selektor. Zmiana nazwy, której nie dałoby się cofnąć, jest odrzucana: na nazwę bloku, której żaden element nie używa jako rodzaju, albo na używany rodzaj, gdy blok wskazuje element. Instrukcje `include` i `exclude` widoku przyjmują te same selektory elementów (zob. [Widoki i selektory](views-and-scenarios.md#widoki-i-selektory)). Rodzaj, który nie jest wbudowany, nie pochodzi z używanej biblioteki i nie ma go żaden element, daje ostrzeżenie, bo blok nie dotyczy niczego.
- Każdy wiersz bloku ma postać `key value`. Klucze są takie same jak w zapisie `style "…"` bezpośrednio przy obiekcie (wymieniono je wyżej; nieznane klucze są zachowywane). Wartością może być ciąg znaków, liczba, słowo lub nazwa z kropkami. Wartości `true` i `false` są przechowywane jako `1` i `0`, tak jak zapisuje je draw.io.
- `shape` w bloku elementu nadaje kształt tak jak klauzula `shape`: kształt podstawowy lub `alias:shape` (`style container { shape cylinder }`). Własny `shape` elementu ma pierwszeństwo, a sam blok wygrywa z kształtem rodzaju. W bloku `relationship` jest pomijany z ostrzeżeniem.
- Kolejność od najniższego priorytetu: motyw, wygląd zadeklarowanego rodzaju, bloki `*`, bloki rodzaju, bloki znacznika, bloki rodzaju ze znacznikiem, bloki wskazujące element, a potem takie, które mają też znacznik (w obrębie jednego poziomu wygrywa późniejszy blok), na końcu własny `style "…"` importu z draw.io. `notation` widoku zmienia w tym widoku wygląd rodzaju z biblioteki na poziomie wyglądu rodzaju: nad motywem, pod każdym blokiem stylu. Dla relacji: motyw, bloki `relationship`, rysunek jej rodzaju, w notacji widoku, jeśli ją ma (blok dla wszystkich linii nie usuwa więc trójkąta dziedziczenia), bloki rodzaju, znacznika, rodzaju ze znacznikiem, bloki, które nazywają linię, a na końcu własny `style "…"` importu z draw.io.
- Blok `style` zmienia tylko to, co jawnie ustawia: element zachowuje pozostałe kolory motywu i pogrubioną etykietę. Własny styl zaimportowanego obiektu (jego bloki tagów, bloki rodzaju z tagiem, bloki, które go nazywają, i jego `style "…"`) nadal nadaje pominiętym ustawieniom wygląd z draw.io (białe wypełnienie, czarny obrys). Import z draw.io zapisuje każdy wygląd raz, jako blok tagu nazwanego kolorem i kształtem (`style tag "blue ellipse" { … }`), i nadaje ten tag obiektom; dla obiektu z `prop "drawio.id"` jego bloki tagów, bloki rodzaju z tagiem i bloki, które go nazywają, są jego własnym stylem draw.io, a przy deklaracji zostaje tylko to, co należy do niego samego. Blok tagu, którego nie ma żaden obiekt, daje ostrzeżenie. Pliki zaimportowane wcześniej zachowują swoje ciągi stylu przy obiektach; ponowny import zapisuje bloki. Import zapisuje bloki stylów na końcu, po modelu i jego widokach, żeby diagram był pierwszy. Formatuj dokument zostawia je tam; ponowne wypisanie całego pliku w kolejności kanonicznej (`diadraw format` albo zmiana na płótnie, która formatuje plik od nowa) przenosi je z powrotem na początek. Import bez właściwości draw.io (`--drawio-properties drop` albo Import Without draw.io Properties w aplikacjach) pomija `drawio.style` i inne właściwości `drawio.*` i zachowuje tylko `drawio.id`: obiekt wygląda tak jak w draw.io, ale eksport zapisuje styl utworzony z jego wyglądu. W przypadku rodzaju z elementami podrzędnymi bloki zmieniają styl ramki (`fill`, `stroke`, `strokeWidth`, `dashed`, `rounded`, `fontColor`); rogi ramki są zaokrąglone, chyba że `rounded` ma wartość `false` albo rodzaj rysuje ikonę w rogu, a `rounded` nie jest ustawione. `c4:instance` rysowana jako inny element dostaje styl tego elementu, a potem, od poziomu rodzaju, styl z własnych bloków (najpierw rodzaju zadeklarowanego na niej, a więc ponad blokami `*`).
- `style` i `theme` są instrukcjami najwyższego poziomu; `theme` może też wystąpić w widoku. Wewnątrz `model { … }` pozostają zwykłymi nazwami, a `style "…"` przy obiekcie zaimportowanym z draw.io to jego własny styl.
- `print` zapisuje najpierw deklaracje motywów, następnie wybrany motyw, a potem bloki w kolejności wystąpienia, po jednej parze `key value` na wiersz.

## Własne motywy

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
- Motywy mogą też pochodzić z bibliotek (zob. [biblioteki](../libraries.md#manifest)): po deklaracji `use "acme-brand@^1" as acme` instrukcja `theme acme:corporate` wybiera taki motyw, a `theme mine extends acme:corporate { … }` tworzy na jego podstawie własny.
- Zgłaszane są nieznane klucze, nieznane motywy wskazane przez `extends`, powtórzone nazwy, użycie nazw wbudowanych i cykle `extends`. Jeśli nie da się ustalić definicji motywu, do rysowania używany jest `default`.

## Własne rodzaje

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
- `compartment name` deklaruje przegródkę, którą rysują jego elementy, w kolejności zapisu, po przegródkach bazy (zob. [przegródki](compartments-and-ends.md#przegródki)). Elementy dodają do niej wiersze jej nazwą: `compartment risk` pozwala zapisać `req = requirement "Login" risk "high"`. Element z wierszami przegródek podaje swoje klasyfikatory nad nazwą, jak klasa, więc przy rodzaju z biblioteki, który rysuje swoją etykietę pod nazwą ([`kindLabel`](../libraries.md#rodzaje-elementów)), nie rysuje już tej etykiety. Rodzaj rysowany jako `table` lub `row` nie przyjmuje wierszy przegródek (jego wiersze to elementy w jego wnętrzu): przegródka na nim daje ostrzeżenie, a wiersz w niej błąd.
- Pozostałe klucze to klucze bloku stylu. Są rysowane na motywie (także na `style phase { … }` z motywu), a bloki stylu dokumentu na nich. Klucze rodzaju mają pierwszeństwo przed kluczami jego bazy.
- Rodzaj jest zbudowany na swojej bazie, więc blok stylu albo selektor rodzaju wybiera też rodzaje na nim zbudowane: `style process { … }` i `include process` obejmują fazy. Z dwóch bloków dla rodzajów z jednego łańcucha wygrywa blok bliższego rodzaju: `style phase` przed `style process`.
- `print` zapisuje deklaracje po motywach i przed blokami stylu. Zgłaszane są nazwy wbudowane i powtórzone, bazy, które nie są rodzajami, oraz rodzaje będące odmianą samych siebie.

## Rodzaje relacji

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
- Biblioteka uml ma `associates`, `connects`, `inherits`, `realizes`, `substitutes`, `binds`, `composes`, `aggregates`, `depends`, `requires`, `provides`, `imports`, `merges`, `applies`, `deploys`, `manifests`, `flows`, `extension`, `extends`, `includes`, `annotates`, `transition`, `controlflow`, `objectflow` i `interrupts`, a biblioteka bpmn `messageflow`, `association`, `dataassociation` i `conversationlink`, a biblioteka flowchart `transport`, `link`, `deferred`, `jump` i `annotates`. Biblioteki deklarują własne w sekcji `relationships` manifestu (zob. [biblioteki](../libraries.md#manifest)).
- Zależności ze słowem kluczowym z biblioteki uml piszą je na linii: `-[uml:imports]->` rysuje «import», tak jak `-[uml:includes]->` rysuje «include», a `-[uml:deploys]->` «deploy». `classifier` na linii idzie po słowie kluczowym (`-[uml:merges]-> classifier "deep"` rysuje «merge, deep»); inne słowo kluczowe zapisuje się jako `uml:depends` z tym klasyfikatorem, więc prywatny import to `-[uml:depends]-> classifier "access"`. Krawędź przerywająca (`uml:interrupts`) ma błyskawicę pośrodku.
- `kind nazwa = relationship { … }` deklaruje własny rodzaj relacji; `kind nazwa = async`, `= uml:depends` albo `= weak` buduje na innym. Klucze są takie jak w bloku stylu `relationship` i rysują się na rysunku bazy. Rodzaj relacji nie ma `shape`.
- Blok stylu dla rodzaju relacji zaczyna się od `relationship` (`style relationship uml:inherits { … }`), a blok rodzaju obejmuje rodzaje na nim zbudowane: `style relationship async` zmienia też `ping`, pod własnym blokiem `ping`. Samo `style async` jest błędem, który pokazuje tę pisownię, a rodzaj relacji biblioteki, którego ta biblioteka nie ma, daje ostrzeżenie z najbliższym. Nazwa linii pozostaje samym selektorem (`style calls { … }`).
- Nieznany rodzaj daje ostrzeżenie, podobnie rodzaj elementu w strzałce albo rodzaj relacji przy elemencie. Rodzaj z biblioteki, którego ta biblioteka nie ma, daje ostrzeżenie, gdy biblioteka zostanie rozwiązana.
- Znaczniki pozostają swobodnymi etykietami: nie zastępują już znaczenia linii.
- `print` zapisuje `->>` dla `async`, `-[rodzaj]->` dla innych rodzajów i `->` bez rodzaju.
