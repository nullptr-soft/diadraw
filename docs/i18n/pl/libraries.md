# Biblioteki kształtów

Biblioteka to nazwany, wersjonowany zestaw **kształtów** (rysunków), **kształtów złożonych**
(rysowanych z innych kształtów), **rodzajów elementów** (innych niż wbudowane w DSL) oraz
**fragmentów** (kodu źródłowego DiaDraw do wstawienia), uzupełniony o **mapowania** nazw
stosowanych w innych narzędziach. Biblioteki służą do rozszerzania DiaDraw: wtyczka jest
biblioteką. Dokument wskazuje używane biblioteki, a aplikacja, która go otwiera, je odnajduje.
Ani renderowanie, ani importowanie nie wymaga dostępu do sieci i nigdy z niej nie korzysta.

```
use "c4@^1"
use "aws-icons@^2.1" as aws

style user { shape c4.person }
style fn { shape aws.lambda }

model {
  user = person "User"
  fn = component "Handler" classifier "Node"
  user -> fn
}
```

- `use "<name>[@<range>]" [as <alias>]` umieszcza się przed modelem. Bez `as` aliasem jest
  ostatni człon nazwy, w którym pozostałe znaki zastępuje się znakiem `_` (`@acme/cloud-shapes` →
  `cloud_shapes`). Aliasy muszą być unikatowe w obrębie dokumentu.
- `shape <alias>.<shape>` wskazuje zwykły lub złożony kształt z biblioteki. Jeśli aplikacja
  nie może go odnaleźć, rysuje element z kształtem typowym dla jego rodzaju. `diadraw check`,
  `diadraw render` i edytor zgłaszają wtedy ostrzeżenie.
- `<id> = <alias>.<kind>` deklaruje element rodzaju dodawanego przez bibliotekę (zob.
  [Rodzaje elementów](#rodzaje-elementów)). Element nieznanego rodzaju jest rysowany jako
  prostokąt i powoduje analogiczne ostrzeżenie.
- Zakresy wersji są zgodne z semver: `^1`, `~1.2`, `1.x`, `>=1.2 <2`, `1.2 - 1.6`, `^1 || ^2`
  lub konkretna wersja.

## Wybór wersji biblioteki

Dla deklaracji `use` wybierana jest kolejno:

1. Wersja przypisana dokładnie temu `name@range` w pliku `diadraw-lock.json` (najbliższym
   takim pliku w katalogu dokumentu lub w którymś z katalogów nadrzędnych), jeśli jest dostępna
   w pamięci podręcznej.
2. Najwyższa wersja w pamięci podręcznej spełniająca wymagania zakresu.
3. Najwyższa wersja wbudowana spełniająca wymagania zakresu.

Lokalizację pamięci podręcznej określa `$DIADRAW_CACHE`. Jeśli nie ustawiono tej zmiennej,
używany jest katalog `$XDG_CACHE_HOME/diadraw/libraries`, a w ostateczności
`~/.cache/diadraw/libraries`. Każdej wersji odpowiada w nim jeden pakiet JSON. Na tym
etapie nic nie jest pobierane: biblioteka, której nie ma w żadnym z tych miejsc, jest
zgłaszana jako niezainstalowana. Aplikacja internetowa ma tylko biblioteki wbudowane.

## Polecenia

```bash
diadraw lib init shapes --name team-shapes   # manifest, an example shape and fragment, README
diadraw lib build shapes                     # check and build → shapes/dist/library.json
diadraw lib pack shapes                      # → shapes/dist/team-shapes-0.1.0.ddlib and its integrity
diadraw lib add shapes/dist/team-shapes-0.1.0.ddlib   # install into the cache, pin in diadraw-lock.json
diadraw lib add https://example.com/libs/aws-icons-2.1.0.ddlib
diadraw lib add c4@^1                        # pin a built-in (or cached) library
diadraw lib install                          # make the cache hold everything the lockfile pins
diadraw lib list                             # built-in and installed libraries
diadraw lib build --drawio stencils.min.js --set aws4,flowchart -o libs
```

Polecenie `add` przyjmuje katalog biblioteki, plik `.ddlib` lub pakiet `.json`, adres URL
`http(s)` albo specyfikację `name[@range]` biblioteki wbudowanej lub znajdującej się
w pamięci podręcznej. Wypisuje wiersz `use` do wklejenia. Tylko `add` i `install` korzystają
z sieci, i to wyłącznie w przypadku adresów URL przekazanych do `add` lub zapisanych w pliku
blokady. Dla każdego pakietu `install` sprawdza zgodność z wartością `integrity`
(`sha256-…` kanonicznej postaci JSON pakietu) i wersją przypisaną w pliku blokady.

Plik blokady `diadraw-lock.json` należy zapisać w repozytorium:

```json
{
  "lockfileVersion": 1,
  "libraries": {
    "c4@^1": { "version": "1.0.0", "resolved": "builtin", "integrity": "sha256-…" },
    "team-shapes@^0.1.0": {
      "version": "0.1.0",
      "resolved": "libs/team-shapes-0.1.0.ddlib",
      "integrity": "sha256-…"
    }
  }
}
```

Wartością `resolved` jest ścieżka względem pliku blokady, adres URL, `builtin` lub
`cache:<name>@<version>` w przypadku biblioteki, która istniała wyłącznie w lokalnej
pamięci podręcznej (`install` nie może jej odtworzyć w innym miejscu).

## Manifest

W katalogu źródłowym biblioteki znajduje się plik `diadraw-library.json`:

```json
{
  "name": "team-shapes",
  "version": "0.1.0",
  "description": "Shapes for our services",
  "license": "MIT",
  "source": { "kind": "original" },
  "shapes": {
    "gateway": {
      "label": "API gateway",
      "category": "Edge",
      "kind": "component",
      "svg": "shapes/gateway.svg",
      "width": 48,
      "height": 48,
      "keywords": ["api", "ingress"]
    },
    "store": { "label": "Store", "base": "cylinder", "kind": "database" }
  },
  "kinds": {
    "edge": {
      "label": "Edge service",
      "description": "Anything that terminates client traffic",
      "shape": "gateway",
      "stereotype": "edge"
    },
    "topic": { "label": "Topic", "base": "hexagon", "fill": "#fde68a", "stroke": "#b45309" }
  },
  "composites": {
    "gateway_with_store": {
      "width": 120,
      "height": 48,
      "parts": [
        { "shape": "gateway", "x": 0, "y": 0, "width": 48, "height": 48 },
        { "shape": "store", "x": 72, "y": 0, "width": 48, "height": 48 }
      ]
    }
  },
  "fragments": {
    "edge": {
      "label": "Gateway in front of a service",
      "params": [{ "name": "service", "default": "api" }],
      "text": "fragments/edge.draw"
    }
  },
  "mappings": { "drawio": { "mxgraph.team.gateway": "gateway" } },
  "themes": {
    "corporate": {
      "extends": "default",
      "background": "#fafafa",
      "rules": [
        {
          "kind": "system",
          "style": { "fill": "#aa0000", "stroke": "#7a0000", "fontColor": "#ffffff" }
        },
        { "tag": "external", "style": { "fill": "#e5e5e5" } },
        { "target": "relationships", "style": { "stroke": "#4a4a4a" } }
      ]
    }
  },
  "dependencies": { "c4": "^1" }
}
```

| Pole              | Znaczenie                                                                                                                                                                                                                                                                                                                                                                                                                                               |
| ----------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `name`, `version` | Nazwa w stylu npm (małe litery, `-._`, opcjonalny prefiks `@scope/`), wersja semver.                                                                                                                                                                                                                                                                                                                                                                    |
| `license`         | Wyrażenie SPDX dotyczące rysunków; dodatkowe warunki podaje się w `licenseNotes`.                                                                                                                                                                                                                                                                                                                                                                       |
| `source`          | Pochodzenie rysunków: `original`, `drawio-stencils`, `plantuml-stdlib`, `svg`, `other`, z polami `url`, `commit`, `sets`.                                                                                                                                                                                                                                                                                                                               |
| `shapes`          | Identyfikator → `svg` (ścieżka do pliku lub kod osadzony w manifeście) albo `base` (kształt podstawowy mechanizmu renderującego), `label`, `category`, `kind` dla nowych elementów, rozmiar, `keywords`, `style`.                                                                                                                                                                                                                                       |
| `composites`      | Kształt rysowany z części (`parts`); każda jest kształtem z tej biblioteki (lub `dep.shape` z zależności) umieszczonym w obrębie kształtu złożonego.                                                                                                                                                                                                                                                                                                    |
| `kinds`           | Identyfikator → rodzaj elementu: `shape` (zwykły lub złożony kształt z tej biblioteki albo `dep.shape`) lub `base`, `kind` (rodzaj, na którym jest zbudowany), `fill`, `stroke`, `fontColor`, `stereotype`, `width` i `height` (domyślny rozmiar), `hideName`, `owns`, `closed`, `compartments`, `marks`, `factStyles` i `facts` (niżej), `label`, `description`, `category`, `keywords`, `abstract`, `drawing`, `on`.                                  |
| `parts`           | Identyfikator → `svg`: rysunki, z których składa się `drawing` rodzaju                                                                                                                                                                                                                                                                                                                                                                                  |
| `renamed`         | `kinds` i `relationships`, każdy stary identyfikator → co pisać teraz (`${alias}` oznacza alias, jak w `fragments`)                                                                                                                                                                                                                                                                                                                                     |
| `fragments`       | Kod źródłowy DiaDraw (plik `.draw` lub kod osadzony w manifeście) wstawiany do `model { … }`; `${param}` oznacza wartość parametru, a `${alias}` — alias, pod którym używana jest biblioteka.                                                                                                                                                                                                                                                           |
| `open`            | Akceptuje dowolną nazwę kształtu i rysuje go jako `base` (dla zestawów ikon, które nie wyliczają nazw).                                                                                                                                                                                                                                                                                                                                                 |
| `mappings`        | Dla każdego formatu (`plantuml`, `plantuml-include`, `plantuml-local`, `structurizr`, `drawio`, `bpmn`): nazwa zewnętrzna → identyfikator kształtu.                                                                                                                                                                                                                                                                                                     |
| `themes`          | Identyfikator → motyw jak w `theme … { … }` ([dsl.md](dsl.md#własne-motywy)): `extends` (motyw tej biblioteki, motyw wbudowany lub `dep.theme`; motyw tej biblioteki ma pierwszeństwo przed wbudowanym o tej samej nazwie, chyba że motyw rozszerza własną nazwę), klucze motywu, `rules` (obiekty z `target`, `kind`, `tag` i `style`, jak w JSON modelu: rodzaj jest wbudowany, własny tej biblioteki, odczytywany pod jej aliasem, albo `dep.kind`). |
| `dependencies`    | Biblioteki, z których korzystają kształty złożone: `name` → zakres wersji.                                                                                                                                                                                                                                                                                                                                                                              |

Pole `kind` zwykłego lub złożonego kształtu wskazuje rodzaj elementu dodawanego z palety.
Jeśli biblioteka definiuje własny rodzaj o tej nazwie, używany jest właśnie on; w przeciwnym
razie wybierany jest rodzaj wbudowany.

## Rodzaje elementów

DSL ma trzynaście wbudowanych rodzajów elementów (`person`, `system`, `container`, `component`,
`database`, `queue`, `process`, `decision`, `start`, `end`, `note`, `group` i `port`); rodzaje UML,
BPMN, ER i schematów blokowych należą do wbudowanych bibliotek `uml`, `bpmn`, `er` i `flowchart`. Biblioteka może dodać kolejne w sekcji
`kinds`. W dokumencie odwołuje się do nich przez alias:

```
use "team-shapes@^0.1" as team

model {
  lb = team.edge "Load balancer"
  orders = team.topic "Orders"
  lb -> orders
}
```

Rodzaj określa wygląd elementów. Wszystko inne (etykiety, `classifier`, elementy potomne, porty,
relacje, widoki) działa tak samo jak w przypadku pozostałych elementów.

- **Kształt.** `shape` rysuje element za pomocą rysunku z biblioteki (rozmiar i etykietę
  ustala tak jak dla odwołania `shape`); `base` używa jednego z kształtów podstawowych
  mechanizmu renderującego (`hexagon`, `cylinder`, …). Pierwszeństwo ma `shape` samego elementu.
- **Kolory.** `fill`, `stroke` i `fontColor` to własny wygląd rodzaju, tak jak w zadeklarowanym
  rodzaju: są rysowane na regułach motywu (także na jego regule dla rodzaju lub dla
  `tag "external"`), a bloki stylu dokumentu na nich.
- **Oparty na.** `kind` wskazuje inny rodzaj biblioteki, na którym ten się opiera: jego fakty i wygląd obowiązują także ten rodzaj, a reguły stylu i `include` dla tamtego rodzaju obejmują jego elementy (`style bpmn.event { … }` obejmuje każde zdarzenie BPMN). Na rodzaju `abstract` inne tylko się opierają: element takiego rodzaju jest błędem, który wymienia rodzaje do napisania.
- **Fakty.** `facts` to to, co jego elementy mówią o sobie (`trigger timer`), jak w [dsl.md](dsl.md); rodzaj oparty na innym ma też jego fakty.
- **Rysunek.** `drawing` składa notację rodzaju z `parts` biblioteki według faktów jego elementów: `width` i `height` (ramka), `labelPosition` (`inside`; inaczej nazwa jest pod spodem), `row` (`x`, `y` i `step`: gdzie są wyśrodkowane znaczniki wzdłuż krawędzi) i `layers`, rysowane po kolei. `part` warstwy wskazuje część albo, z `{fact}`, część dla wartości faktu (`marker_{trigger}` to `marker_timer` dla `trigger timer`; nazwa części mówi o wartości do następnego `_`, więc `marker_timer_filled` nie jest `marker_{trigger}`); `if` rysuje ją tylko dla tych wartości, `unlessStyle` nie rysuje, gdy styl elementu ma tę wartość (`{"gatewayMarker": "0"}`; klucz włącz/wyłącz przyjmuje `"1"` lub `"0"`, jak w stylu rodzaju), a `row: true` umieszcza ją w rzędzie. `lib build` sprawdza, że fakty wskazane przez warstwę należą do rodzaju lub do rodzaju, na którym się opiera.
- **Na innym elemencie.** `on: true` mówi, że jego elementy siedzą na krawędzi innego (`bpmn.boundary … on review`): element bez `on` daje ostrzeżenie, podobnie element z `on` innego rodzaju opartego na tej samej podstawie.
- **Rozmiar.** `width` i `height`, podane razem, to rozmiar, w jakim rysowane są elementy danego rodzaju, gdy widok go nie ustala (`size a 40, 40` ma pierwszeństwo): lizak biblioteki `uml` ma 24 × 24.
- **Bez nazwy.** `hideName: true` rysuje elementy bez nazwy, chyba że ją napisano: węzeł początkowy z `uml` to `begin = uml.initial`, a `begin = uml.initial "Start"` pokazuje Start.
- **Przegródki.** `compartments` wymienia przegródki, które rysują jego elementy, w kolejności: każda to nazwa (`"slot"`) albo `{ "name", "title", "keepEmpty", "placement" }`. Wiersz zapisuje się nazwą przegródki (`slot "id = 42"`), a słowo, dla którego rodzaj nie ma przegródki, jest błędem. `title` to nagłówek przegródki kursywą (`"extension points"`), `keepEmpty: true` rysuje ją także bez wierszy (atrybuty klasy), a `placement: "corner"` rysuje ją w przerywanej ramce w prawym górnym rogu (parametry szablonu klasy; najwyżej jedna przegródka). Nazwa nie może być nazwą innej klauzuli (`classifier`, `tag`, `on`, …), faktem końca (`composite`, …) ani kluczem stylu (`fill`, …). Zob. [Przegródki](dsl.md#przegródki).
- **Zamknięty.** `closed: true` czyni elementy podrzędne elementu jego definicją: widok wszystkiego (`*`, a w nim rodzaj lub tag) je pomija i rysuje sam element, a `view … of` tego elementu je rysuje. Widok, który nazywa jeden z nich, go pokazuje. Proces predefiniowany biblioteki `flowchart` jest zamknięty: główny schemat rysuje wywołanie, a widok procesu podprogram.
- **Tabele i wiersze.** Rodzaj na kształcie podstawowym `table` rysuje swoje elementy, gdy wszystkie ich elementy podrzędne są rysowane jako `row`, jako tabelę: nazwę w nagłówku i każdy element podrzędny pod nim jako wiersz, którego układ nie umieszcza jako osobnego prostokąta (tabela z innym elementem podrzędnym jest zwykłym kontenerem; port się nie liczy). Rodzaj na `row` to taki wiersz: nazwa w jednej linii, klasyfikatory po prawej i kolumna na jego `marks`, czyli to, co wiersz pokazuje dla faktu, który podaje (`"marks": { "key": { "text": "PK" } }` pokazuje `PK`; znacznik bez `text`, `"alternate": {}`, pokazuje wartość faktu, `AK1`). Elementy podrzędne wiersza to wcięte wiersze tej samej tabeli. Linia do wiersza wychodzi z tabeli z boku tego wiersza. Żaden z nich nie ma przegródek. Tak rysowane są encja i atrybut biblioteki `er`.
- **Zbiory kategorii i łuki wykluczające.** Rodzaj na kształcie podstawowym `category` jest rysowany z linii, które są `in` jego elementach, jako koło między elementem, który dzielą, a ich drugimi końcami (zob. [opis DSL](dsl.md#zbiory-kategorii-i-łuki-wykluczające)). Jego koło bierze znaki z faktów, które deklaruje rodzaj, zapisanych lub domyślnych: `o`, gdy `overlap` to `overlapping` (inaczej `d`), i podwójny trzon, gdy `complete` to `true`; rodzaj, który nie deklaruje żadnego z nich, rysuje `d` i pojedynczy trzon. Rodzaj na `arc` jest rysowany w poprzek swoich linii przy elemencie, który dzielą, i nie zajmuje miejsca w układzie. Tak rysowane są `category` i `arc` z biblioteki `er`.
- **Wygląd faktów.** `factStyles` podaje klucze stylu, które fakt dodaje do wyglądu rodzaju, gdy element go podaje i nie jest on `false`, pod blokami stylu: `"factStyles": { "key": { "fontStyle": "4" } }` podkreśla nazwę atrybutu kluczowego. W `relationships` działa to tak samo dla linii, a `endArrows` podaje grot, który krotność rysuje na swoim końcu zamiast tekstu (`"1..*": { "arrow": "ERoneToMany" }`, kurza stopka).
- **Fakty.** `facts` deklaruje, co element rodzaju może podać (`"key": { "type": "bool", "default": false }`). Dokument zapisuje je jako klauzule (`key true`, `alternate "AK1"`), zob. [Fakty](#fakty) niżej.
- **Co posiada.** `owns`, lista rodzajów biblioteki, to wszystko, co element danego rodzaju może mieć w sobie (rodzaj zbudowany na jednym z nich też się liczy); wszystko inne zadeklarowane w środku jest błędem, który pokazuje `in` do napisania zamiast tego. Tor z biblioteki `bpmn` ma `"owns": ["lane"]`: tor jest właścicielem swoich torów podrzędnych, a jego węzły przepływu zostają w puli i mówią `in` tor. Element `in` takiej grupie dostaje ostrzeżenie, gdy nie jest zadeklarowany bezpośrednio we właścicielu grupy, należy do dwóch grup jednego właściciela albo do grupy i grupy, która ją zawiera. Język sprawdza `owns` tylko dla bibliotek wbudowanych.
- **Stereotyp.** Element danego rodzaju, który ma elementy potomne, jest rysowany jako
  obramowanie z etykietą `Name [stereotype]`.
- **Dostępność w narzędziach.** Serwer językowy podpowiada po `=` rodzaje z przedrostkiem
  `alias.` i wskazuje ostrzeżeniem nazwę rodzaju, którego nie ma w bibliotece. Tak samo
  ostrzegają `diadraw check` i `render`. Paleta w aplikacji internetowej wyświetla rodzaje
  w sekcji _Kinds_; wybranie jednego z nich deklaruje element tego rodzaju.

W modelu rodzaje zachowują pełną nazwę z aliasem (`team.topic`), dzięki czemu pozostaje ona
również w dokumencie po zapisaniu modelu w postaci tekstu.

Kształt, którego wpis w manifeście ma `kind`, jest zarazem rodzajem rysowanym tym kształtem: `db = c4.database "Orders"` to baza danych. Rodzaj, który biblioteka wymienia w `renamed`, jest błędem pokazującym nową pisownię. `kind` rodzaju nazywa rodzaj, na którym jest zbudowany, wbudowany albo inny z tej biblioteki (`"merge": { "kind": "process", "base": "merge" }`): blok stylu lub selektor tego rodzaju sięga go jak rodzaju zadeklarowanego, a bez własnego `base` ani `shape` rysuje się jak tamten rodzaj: najbliższym `shape` w górę rodzajów, na których jest zbudowany, i najbliższym obrysem dla układu i eksportów. Jak rodzaj zadeklarowany przejmuje też przegródki rodzajów biblioteki, na których jest zbudowany (przed własnymi; przegródka, którą powtarza, zostaje na miejscu z bazy, a `lib build` ostrzega o tym), oraz ich najbliższe `width` i `height` oraz `hideName`, gdy sam ich nie podaje. Dokument może też deklarować własne rodzaje, oparte na rodzaju z biblioteki albo wbudowanym ([dsl.md](dsl.md#własne-rodzaje)).

### Fakty

Rodzaj, kształt rysujący rodzaj, rodzaj relacji i `plainRelationship` mogą deklarować `facts`: klauzule, które piszą ich elementy lub linie (`trigger message`, [dsl.md](dsl.md#fakty-rodzajów)). Każdy fakt to nazwa z przyjmowanymi `values` albo z `type`, do tego opcjonalnie `default` i `description`:

```json
{
  "name": "team-flows",
  "version": "1.0.0",
  "license": "MIT",
  "kinds": {
    "event": {
      "base": "ellipse",
      "facts": {
        "trigger": {
          "values": ["none", "message", "timer"],
          "default": "none",
          "description": "What starts it"
        },
        "interrupting": { "type": "bool", "default": true }
      }
    },
    "task": {
      "base": "rounded",
      "facts": { "loop": { "values": ["none", "standard"], "default": "none" } }
    },
    "end": { "base": "ellipse" },
    "exchange": {
      "base": "rect",
      "facts": { "party": { "type": "elements" }, "initiator": { "type": "element" } }
    }
  },
  "relationships": {
    "message": { "label": "Message", "facts": { "message": { "type": "element" } } }
  },
  "plainRelationship": {
    "facts": { "condition": { "type": "text" }, "default": { "type": "bool", "default": false } }
  }
}
```

- `type` to `bool` (`true` albo `false`), `text` (tekst w cudzysłowie), `element` albo `elements` (jeden element na klauzulę, klauzula powtórzona). `values` to słowa; fakt ma `values` albo `type`.
- `default` to jedna z `values`, `true` albo `false` dla `bool`, napis dla `text`; fakt z elementem go nie ma.
- Nazwa faktu to identyfikator, nie klauzula języka (`on`, `tag`, `shape`, `style`, `classifier`, `in`, `source`, `compartment`, …), nie fakt końca linii (`navigable`, `not`, `composite`, `shared`, `owned`, `qualifier`), nie `attribute` ani `method` (zarezerwowane dla zgodności) i nie klucz stylu, elementu czy linii (`fill`, `dashed`, `participant`, …), który jest wyglądem. Fakt `elements` ma nazwę w liczbie pojedynczej, bo pisze się go raz na element.
- Rodzaj zbudowany na innym (`kind` kształtu, rodzaj zadeklarowany w dokumencie) ma fakty każdego rodzaju w swojej linii, najbliższego najpierw.
- Fakt tekstowy i wiersz przegródki pisze się tak samo, `name "text"`, więc żaden rodzaj nie ma faktu i przegródki o tej samej nazwie, licząc rodzaje, na których jest zbudowany. Czym jest klauzula, mówi rodzaj: jego faktem, jeśli deklaruje fakt o tej nazwie, a inaczej jego przegródką.
- `lib build` i `lib add` zgłaszają fakt bez `values` i `type`, nieznany typ, wartość wymienioną dwa razy, wartość domyślną, której fakt nie przyjmuje, nazwę klauzuli i nazwę klucza stylu, a także fakt i przegródkę o tej samej nazwie w linii rodzaju.

Polecenie `lib build` wczytuje pliki SVG i oczyszcza je (usuwa skrypty, procedury obsługi
zdarzeń, obiekty obce i odwołania zewnętrzne; do identyfikatorów dodaje przedrostki zależne
od kształtu, by ikony na jednej stronie nie kolidowały ze sobą). Następnie osadza całość
w jednym pakiecie (`format: "diadraw-library"`, `formatVersion: 1`) i sprawdza, czy każdy
fragment przechodzi analizę składniową. Plik `.ddlib` to ten sam pakiet skompresowany gzipem.

## Licencje

Każda biblioteka ma licencję. Sprawdzają ją `lib build`, `lib add` oraz generator bibliotek
wbudowanych:

| Status       | Kiedy                                                                                                                                                                                                                                             | Skutek                                                                                |
| ------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------- |
| `allowed`    | Wszystkie składniki co najmniej jednego wariantu licencji są na liście dozwolonych (MIT, MIT-0, Apache-2.0, BSD-2/3-Clause, ISC, 0BSD, CC0-1.0, CC-BY-4.0, Unlicense) i nie ma dodatkowych warunków; lub jest to oryginalne dzieło tego projektu. | Bibliotekę można rozpowszechniać z DiaDraw.                                           |
| `restricted` | Dozwolone licencje z `licenseNotes`.                                                                                                                                                                                                              | Ostrzeżenie; biblioteki można używać lokalnie, ale nie jest dołączana do dystrybucji. |
| `disallowed` | W każdym wariancie występuje zakaz użytku komercyjnego lub tworzenia utworów zależnych albo licencja typu copyleft (CC-BY-NC/ND, GPL, AGPL, LGPL, SSPL, BUSL).                                                                                    | `lib build` kończy się błędem.                                                        |
| `unknown`    | Pozostałe przypadki.                                                                                                                                                                                                                              | Ostrzeżenie.                                                                          |

Do bibliotek wbudowanych trafiają z `assets/builtin/` wyłącznie biblioteki o statusie
`allowed`. Jedyny wyjątek to zestawy szablonów draw.io, które decyzją projektu są dołączane
mimo statusu `restricted` (zob. poniżej oraz `docs/decisions.md`).

## Biblioteki wbudowane

Źródła znajdują się w `assets/builtin/`. Polecenie `node tools/gen/builtin_libraries.mjs`
(wykonywane po `npm run build -w @diadraw/wasm`) buduje je za pomocą rdzenia i zapisuje
`src/library/src/builtin_libraries.inc`, który jest następnie wkompilowywany w rdzeń.

- **`c4`**: osoba, system oprogramowania, kontener, komponent, baza danych, kolejka,
  przeglądarka i aplikacja mobilna; każdy kształt ma też wariant zewnętrzny, o ile taki
  istnieje w C4. Ponadto kształt złożony „usługa z bazą danych” oraz fragmenty „kontekst
  systemu” i „aplikacja internetowa, API i baza danych”. Mapowania obejmują makra C4-PlantUML
  (`Person`, `System_Ext`, `ContainerDb`, `ComponentQueue`, …) oraz kształty Structurizr
  (`WebBrowser`, `Cylinder`, `Pipe`, …). Grafiki są oryginalne.
- **`drawio-*`**: 204 zestawy szablonów draw.io z ograniczeniami licencyjnymi; zob.
  [Szablony draw.io](#szablony-drawio).
- **`plantuml-aws`, `plantuml-azure`, `plantuml-gcp`, `plantuml-kubernetes`,
  `plantuml-tupadr3`, `plantuml-office`, `plantuml-cloudinsight`, `plantuml-logos`,
  `plantuml-material`, `plantuml-elastic`, `plantuml-osa`, `plantuml-cloudogu`, `plantuml-ibm`,
  `plantuml-archimate`**: zestawy ikon biblioteki standardowej PlantUML w postaci bibliotek
  otwartych na dowolne nazwy kształtów. Dzięki mapowaniom `plantuml-include` i `plantuml-local`
  importer PlantUML rozpoznaje `!include <awslib/…>`, typowe adresy URL i kopie dołączone do
  projektu. Makro ikony, np. `Lambda(fn, "Handler")`, jest importowane jako `style fn { shape aws.Lambda }`
  z deklaracją `use "plantuml-aws@^1" as aws`. Samych ikon nie dołączono (mają różne licencje),
  więc kształty te są rysowane jako prostokątne pola ikon.
- **`er`**: rodzaje encja-związek, `entity`, `attribute`, `relationship`, `associative`, `category` i `arc`, oraz rodzaje relacji `relates`, `participates` i `subtype`, z ich faktami. Rysowane w notacji kurzej stopki: encja to tabela jej atrybutów ze znacznikami `PK`, `FK` i `AK` i podkreślonymi kluczami, linia `relates` jest przerywana (ciągła, gdy `identifying`), a krotność każdego końca to kurza stopka (`"1"`, `"0..1"`, `"1..*"`, `"0..*"` oraz `"*"`, `"N"` i `"M"`; inne zostają tekstem). Linia do atrybutu wychodzi z tabeli z tego wiersza. Rodzaje nie mają przegródek: atrybuty encji to elementy w jej wnętrzu. Kategoria jest rysowana jako zbiór kategorii, a łuk jako łuk wykluczający, z linii, które są `in` nich.
- **`bpmn`**: BPMN 2.0, po jednym rodzaju na element: `task`, `usertask`, `servicetask`, `sendtask`, `receivetask`, `manualtask`, `businessruletask`, `scripttask`, `subprocess`, `transaction`, `adhocsubprocess`, `eventsubprocess`, `callactivity`, `start`, `catch`, `throw`, `boundary`, `end`, `exclusive`, `inclusive`, `parallel`, `complex`, `eventbased`, `dataobject`, `datainput`, `dataoutput`, `datastore`, `message`, `annotation`, `group`, `pool`, `lane`, `choreographytask`, `subchoreography`, `callchoreography`, `conversation`, `subconversation`, `callconversation`. Zdarzenia, bramki i dane opierają się na abstrakcyjnych `event`, `gateway` i `data`, a zadania z typem na `task`. To, co BPMN rysuje jako znacznik, jest faktem: `trigger`, `interrupting`, `loop`, `compensation`, `calls`, `instantiate`, `parallel`, `collection`, `state`, `multiple`, `party` i `initiator`; notacja jest z nich składana z oryginalnych grafik. Rodzaje relacji `messageflow`, `association` (z `towards`), `dataassociation` i `conversationlink` oraz fakty `condition "…"` i `default true` zwykłego `->`. Fragmenty „pętla zatwierdzania” i „zadanie z limitem czasu”. Mapowanie `bpmn` przypisuje rodzaj każdemu typowi elementu BPMN; import z draw.io czyta paletę BPMN draw.io jako te rodzaje (jej znaczniki jako fakty, jej tory jako grupy `in`). Nazwy sprzed wersji 1.1 są wymienione w `renamed`. Bibliotekę generuje `tools/gen/bpmn_library.mjs`.
  (początkowe, początkowe nieprzerywające, początkowe podprocesu zdarzeniowego, pośrednie
  przechwytujące, krawędziowe nieprzerywające, pośrednie generujące, końcowe) z każdym
  znacznikiem dozwolonym w danym miejscu przez BPMN; zadania każdego typu, czynności wywołania,
  podprocesy, podprocesy zdarzeniowe, transakcje i podprocesy ad hoc — każde bez znacznika
  oraz ze znacznikiem pętli, wielu instancji równoległych lub sekwencyjnych bądź kompensacji;
  wszystkie bramki; obiekty, kolekcje, wejścia, wyjścia i magazyny danych; komunikaty,
  adnotacje tekstowe, grupy, konwersacje i zadania choreografii. Kształty czynności mają
  etykietę wewnątrz. Biblioteka zawiera też kształt złożony „zadanie z czasomierzem” oraz
  fragmenty „pętla zatwierdzania” i „zadanie z limitem czasu”. Mapowanie `bpmn` przypisuje
  kształt każdemu typowi elementu BPMN. Bibliotekę generuje `tools/gen/bpmn_library.mjs`.
- **`flowchart`**: symbole schematów blokowych z Ecma-4, ISO 5807 i palety draw.io jako 27 `loop` jest rysowana wokół powtarzanych kroków, swoich elementów podrzędnych, z ograniczeniami początku i końca; proces `predefined` jest `closed`, jego elementy podrzędne są jego definicją: główny schemat rysuje go zamkniętego, a widok tego elementu – podprogram.
  rodzajów elementów (`use "flowchart@^1" as fc`, `read = fc.data "Read record"`). Operacje
  `predefined`, `preparation`, `manual`, `auxiliary`, `merge`, `extract`, `collate`, `sort` i
  `delay` są zbudowane na wbudowanym `process`, nośniki `document`, `documents`, `manualinput`,
  `card`, `carddeck`, `cardfile`, `papertape`, `tape`, `drum`, `disk`, `internal`, `stored`,
  `offline` i `display` na `data` biblioteki; do tego `parallel`, `loop` i `comment`. `process`,
  `decision`, `start` i `end` pozostają wbudowane. Rodzaje linii to `transport` (podwójny grot),
  `link` (zygzak), `deferred` (kropkowana), `jump` (strzałka z kreską) i `annotates` (przerywana
  linia komentarza).

## Szablony draw.io

Wszystkie zestawy szablonów draw.io są dostarczane jako biblioteki wbudowane o nazwach
`drawio-<set>` (`drawio-aws4`, `drawio-azure`, `drawio-cisco19`, `drawio-flowchart`, …).
Łącznie to 204 zestawy i 9088 kształtów z draw.io 32.6.9. Używa się ich jak każdej innej
biblioteki:

```
use "drawio-aws4@^32" as aws4

style fn { shape aws4.lambda_function }

model {
  fn = component "Handler"
}
```

**Obowiązują ograniczenia licencyjne.** Samo draw.io jest objęte licencją Apache-2.0, jednak
bez pisemnej zgody jego szablonów nie wolno używać w produktach ani na platformie handlowej
Atlassian, rozpowszechniać w celu użycia z nimi ani w nie włączać. Zestawy dostawców
(AWS, Azure, GCP, Cisco, IBM, …) podlegają ponadto ich warunkom dotyczącym znaków towarowych.
Zob. `assets/NOTICE`. Zarówno `diadraw lib list`, jak i paleta aplikacji internetowej oznaczają
każdy zestaw jako objęty ograniczeniami.

Zestawy są przechowywane w `assets/drawio/` w postaci skompresowanej gzipem i ładowane
na żądanie. Dopiero gdy dokument korzysta z zestawu lub zostanie on otwarty w palecie,
aplikacja odczytuje go (aplikacje natywne i środowiska WebAssembly, którym udostępniono
system plików za pomocą `setFileSystem(fs, { drawio })`) lub pobiera i dodaje przez
`addLibrary` (aplikacja internetowa).

Importer draw.io rysuje kształty z szablonów za pomocą tych bibliotek, w kolorach
wypełnienia i obrysu komórki (dotyczy to także kafelków z ikonami zasobów). Konwersja
odwzorowuje mxStencil: ścieżki, prostokąty, prostokąty z zaokrąglonymi rogami i elipsy
z obsługą wypełnienia, obrysu, kolorów, linii kreskowanych, przezroczystości oraz
zapisywania i przywracania stanu. Tekst, obrazy i zagnieżdżone szablony nie są rysowane,
a kształty rysowane przez kod draw.io nie są szablonami.

Ponowne generowanie na podstawie ustalonej wersji (`DRAWIO` w skrypcie):

```bash
npm run build -w @diadraw/wasm
node tools/gen/drawio_stencils.mjs                   # downloads the pinned files
node tools/gen/drawio_stencils.mjs --from ../drawio  # or a local checkout
```

Polecenie `diadraw lib build --drawio <stencils.min.js|set.xml> -o <dir>` nadal umożliwia
konwersję innych wersji lub pojedynczych zestawów na osobne biblioteki.

## Gdzie są dostępne biblioteki

- **Wiersz poleceń**: `render` i `check` odnajdują biblioteki dokumentu; `render` rysuje
  kształty biblioteczne.
- **Serwer językowy**: podpowiada nazwy bibliotek w `use "…"`, kształty po `shape`
  (wszystkie, jeśli jest ich najwyżej 400, w przeciwnym razie najpierw aliasy) i po
  przedrostkach `alias.`, a po `=` — rodzaje elementów z bibliotek. Wewnątrz `model { … }`
  proponuje wstawianie fragmentów kodu z polami do wypełnienia w miejscu parametrów.
  Brak biblioteki, nieznany kształt lub nieznany rodzaj elementu powodują ostrzeżenie.
- **Edytor internetowy**: przycisk **Shapes** otwiera paletę zwykłych i złożonych kształtów,
  rodzajów elementów i fragmentów z bibliotek wbudowanych, z wyszukiwaniem według nazwy
  i słów kluczowych. Kliknięcie kształtu dodaje element o tym kształcie (oraz deklarację
  `use` biblioteki, jeśli dokument jeszcze jej nie ma) jako jedną operację, którą można
  cofnąć. Kliknięcie fragmentu wstawia jego tekst na końcu modelu.
- **Motywy**: `theme alias.name` wybiera motyw biblioteczny; za jego odszukanie odpowiada
  `RenderOptions.themes` (`LibrarySet::theme_resolver()`). Wiersz poleceń i serwer językowy
  ostrzegają, jeśli biblioteka nie ma wskazanego motywu.
- **Mechanizm renderujący**: `RenderOptions.shapes` odnajduje rysunki wskazane przez
  odwołania; etykiety są umieszczane pod rysunkami. `RenderOptions.kinds` przypisuje
  rodzajom elementów z bibliotek kształt i kolory. `create_measure(theme, shapes, kinds)`
  odpowiednio dobiera ich rozmiary. `LibrarySet::renderer()` udostępnia oba mechanizmy.
