# Biblioteki kształtów

Biblioteka to nazwany, wersjonowany zestaw **kształtów** (rysunków), **kształtów złożonych**
(rysowanych z innych kształtów), **rodzajów elementów** (innych niż wbudowane w DSL) oraz
**fragmentów** (kodu źródłowego DiaDraw do wstawienia), uzupełniony o **mapowania** nazw
stosowanych w innych narzędziach. Biblioteki służą do rozszerzania DiaDraw: wtyczka jest
biblioteką. Dokument wskazuje używane biblioteki, a aplikacja, która go otwiera, je odnajduje.
Ani renderowanie, ani importowanie nie wymaga dostępu do sieci i nigdy z niej nie korzysta.

```
use "c4@^1"
use "cloud-icons@^2.1" as icons

style user { shape c4:person }
style fn { shape icons:function }

model {
  user = person "User"
  fn = component "Handler" classifier "Node"
  user -> fn
}
```

- `use "<name>[@<range>]" [as <alias>]` umieszcza się przed modelem. Bez `as` aliasem jest
  ostatni człon nazwy, w którym pozostałe znaki zastępuje się znakiem `_` (`@acme/cloud-shapes` →
  `cloud_shapes`). Aliasy muszą być unikatowe w obrębie dokumentu.
- `shape <alias>:<shape>` wskazuje zwykły lub złożony kształt z biblioteki. Jeśli aplikacja
  nie może go odnaleźć, rysuje element z kształtem typowym dla jego rodzaju. `diadraw check`,
  `diadraw render` i edytor zgłaszają wtedy ostrzeżenie.
- `<id> = <alias>:<kind>` deklaruje element rodzaju dodawanego przez bibliotekę (zob.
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

| Pole              | Znaczenie                                                                                                                                                                                                                                                                                                                                                                                                                                                                 |
| ----------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `name`, `version` | Nazwa w stylu npm (małe litery, `-._`, opcjonalny prefiks `@scope/`), wersja semver.                                                                                                                                                                                                                                                                                                                                                                                      |
| `license`         | Wyrażenie SPDX dotyczące rysunków; dodatkowe warunki podaje się w `licenseNotes`.                                                                                                                                                                                                                                                                                                                                                                                         |
| `source`          | Pochodzenie rysunków: `original`, `drawio-stencils`, `plantuml-stdlib`, `svg`, `other`, z polami `url`, `commit`, `sets`.                                                                                                                                                                                                                                                                                                                                                 |
| `shapes`          | Identyfikator → `svg` (ścieżka do pliku lub kod osadzony w manifeście) albo `base` (kształt podstawowy mechanizmu renderującego), `label`, `category`, `kind` dla nowych elementów, rozmiar, `keywords`, `style`.                                                                                                                                                                                                                                                         |
| `composites`      | Kształt rysowany z części (`parts`); każda jest kształtem z tej biblioteki (lub `dep:shape` z zależności) umieszczonym w obrębie kształtu złożonego.                                                                                                                                                                                                                                                                                                                      |
| `kinds`           | Identyfikator → rodzaj elementu: `shape` (zwykły lub złożony kształt z tej biblioteki albo `dep:shape`) lub `base`, `kind` (rodzaj, na którym jest zbudowany), `fill`, `stroke`, `fontColor`, `stereotype`, `width` i `height` (domyślny rozmiar), `hideName`, `kindLabel`, `owns`, `closed`, `compartments`, `marks`, `factStyles` i `facts` (niżej), `label`, `description`, `category`, `keywords`, `abstract`, `drawing`, `on`.                                       |
| `parts`           | Identyfikator → `svg`: rysunki, z których składa się `drawing` rodzaju                                                                                                                                                                                                                                                                                                                                                                                                    |
| `renamed`         | `kinds` i `relationships`, każdy stary identyfikator → co pisać teraz (`${alias}` oznacza alias, jak w `fragments`)                                                                                                                                                                                                                                                                                                                                                       |
| `fragments`       | Kod źródłowy DiaDraw (plik `.draw` lub kod osadzony w manifeście) wstawiany do `model { … }`; `${param}` oznacza wartość parametru, a `${alias}` — alias, pod którym używana jest biblioteka.                                                                                                                                                                                                                                                                             |
| `open`            | Akceptuje dowolną nazwę kształtu i rysuje go jako `base` (dla zestawów ikon, które nie wyliczają nazw).                                                                                                                                                                                                                                                                                                                                                                   |
| `mappings`        | Dla każdego formatu (`plantuml`, `plantuml-include`, `plantuml-local`, `structurizr`, `drawio`, `bpmn`): nazwa zewnętrzna → identyfikator kształtu.                                                                                                                                                                                                                                                                                                                       |
| `themes`          | Identyfikator → motyw jak w `theme … { … }` ([dsl.md](dsl/styles-and-themes.md#własne-motywy)): `extends` (motyw tej biblioteki, motyw wbudowany lub `dep:theme`; motyw tej biblioteki ma pierwszeństwo przed wbudowanym o tej samej nazwie, chyba że motyw rozszerza własną nazwę), klucze motywu, `rules` (obiekty z `target`, `kind`, `tag` i `style`, jak w JSON modelu: rodzaj jest wbudowany, własny tej biblioteki, odczytywany pod jej aliasem, albo `dep:kind`). |
| `dependencies`    | Biblioteki, z których korzystają kształty złożone: `name` → zakres wersji.                                                                                                                                                                                                                                                                                                                                                                                                |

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
  lb = team:edge "Load balancer"
  orders = team:topic "Orders"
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
- **Oparty na.** `kind` wskazuje inny rodzaj biblioteki, na którym ten się opiera: jego fakty i wygląd obowiązują także ten rodzaj, a reguły stylu i `include` dla tamtego rodzaju obejmują jego elementy (`style bpmn:event { … }` obejmuje każde zdarzenie BPMN). Na rodzaju `abstract` inne tylko się opierają: element takiego rodzaju jest błędem, który wymienia rodzaje do napisania.
- **Fakty.** `facts` to to, co jego elementy mówią o sobie (`trigger timer`), jak w [dsl.md](dsl/README.md); rodzaj oparty na innym ma też jego fakty.
- **Rysunek.** `drawing` składa notację rodzaju z `parts` biblioteki według faktów jego elementów: `width` i `height` (ramka), `labelPosition` (`inside`; inaczej nazwa jest pod spodem), `row` (`x`, `y` i `step`: gdzie są wyśrodkowane znaczniki wzdłuż krawędzi) i `layers`, rysowane po kolei. `part` warstwy wskazuje część albo, z `{fact}`, część dla wartości faktu (`marker_{trigger}` to `marker_timer` dla `trigger timer`; nazwa części mówi o wartości do następnego `_`, więc `marker_timer_filled` nie jest `marker_{trigger}`); `if` rysuje ją tylko dla tych wartości, `unlessStyle` nie rysuje, gdy styl elementu ma tę wartość (`{"gatewayMarker": "0"}`; klucz włącz/wyłącz przyjmuje `"1"` lub `"0"`, jak w stylu rodzaju), a `row: true` umieszcza ją w rzędzie. `lib build` sprawdza, że fakty wskazane przez warstwę należą do rodzaju lub do rodzaju, na którym się opiera. Element tego rodzaju z elementami podrzędnymi jest rysowany jako ramka wokół nich, z rysunkiem 24 × 24 w lewym górnym rogu i nazwą za nim (flaga `aws:region`, ikona `gcp:gke`), chyba że `labelPosition` rysunku to `inside` albo blok stylu nadaje elementowi `shape`. Taka ramka ma kwadratowe rogi, chyba że jej styl mówi `rounded`.
- **Na innym elemencie.** `on: true` mówi, że jego elementy siedzą na krawędzi innego (`bpmn:boundary … on review`): element bez `on` daje ostrzeżenie, podobnie element z `on` innego rodzaju opartego na tej samej podstawie.
- **Rozmiar.** `width` i `height`, podane razem, to rozmiar, w jakim rysowane są elementy danego rodzaju, gdy widok go nie ustala (`size a 40, 40` ma pierwszeństwo): lizak biblioteki `uml` ma 24 × 24.
- **Bez nazwy.** `hideName: true` rysuje elementy bez nazwy, chyba że ją napisano: węzeł początkowy z `uml` to `begin = uml:initial`, a `begin = uml:initial "Start"` pokazuje Start.
- **Rodzaj pod nazwą.** `kindLabel: true` rysuje `label` rodzaju w wierszu klasyfikatorów pod nazwą jego elementów, przed ich klasyfikatorami: `db = gcp:cloudsql "Orders" classifier "PostgreSQL 15"` rysuje Orders nad `[Cloud SQL: PostgreSQL 15]`. Element, którego nazwy nie zapisano (`db = gcp:cloudsql`) albo którego nazwa jest etykietą, rysuje etykietę raz, jako swoją nazwę. Rodzaje biblioteki zbudowane na nim rysują własną etykietę, chyba że ustawiają `kindLabel: false`; rodzaj dokumentu zbudowany na nim rysuje etykietę rodzaju z biblioteki. Notacja może to włączyć lub wyłączyć dla swojego rysunku. Etykieta zastępuje `stereotype` rodzaju obok zapisanej nazwy ramki, a prostokąt z wierszami przegródek, który podaje swoje klasyfikatory jak klasa, nie rysuje etykiety. `lib build` ostrzega o rodzaju, który rysuje etykietę i ma stereotyp (własny lub bezpośredniej bazy) albo przegródki (własne lub odziedziczone), oraz o rodzaju bez własnego `label`, którego identyfikator byłby rysowany wielką literą; tak samo o rodzaju, który rysuje etykietę tylko w notacji, która ją włącza dla niego lub dla rodzaju, na którym jest zbudowany.
- **Przegródki.** `compartments` wymienia przegródki, które rysują jego elementy, w kolejności: każda to nazwa (`"slot"`) albo `{ "name", "title", "keepEmpty", "placement" }`. Wiersz zapisuje się nazwą przegródki (`slot "id = 42"`), a słowo, dla którego rodzaj nie ma przegródki, jest błędem. `title` to nagłówek przegródki kursywą (`"extension points"`), `keepEmpty: true` rysuje ją także bez wierszy (atrybuty klasy), a `placement: "corner"` rysuje ją w przerywanej ramce w prawym górnym rogu (parametry szablonu klasy; najwyżej jedna przegródka). Nazwa nie może być nazwą innej klauzuli (`classifier`, `tag`, `on`, …), faktem końca (`composite`, …) ani kluczem stylu (`fill`, …). Zob. [Przegródki](dsl/compartments-and-ends.md#przegródki).
- **Zamknięty.** `closed: true` czyni elementy podrzędne elementu jego definicją: widok wszystkiego (`*`, a w nim rodzaj lub tag) je pomija i rysuje sam element, a `view … of` tego elementu je rysuje. Widok, który nazywa jeden z nich, go pokazuje. Proces predefiniowany biblioteki `flowchart` jest zamknięty: główny schemat rysuje wywołanie, a widok procesu podprogram.
- **Tabele i wiersze.** Rodzaj na kształcie podstawowym `table` rysuje swoje elementy, gdy wszystkie ich elementy podrzędne są rysowane jako `row`, jako tabelę: nazwę w nagłówku i każdy element podrzędny pod nim jako wiersz, którego układ nie umieszcza jako osobnego prostokąta (tabela z innym elementem podrzędnym jest zwykłym kontenerem; port się nie liczy). Rodzaj na `row` to taki wiersz: nazwa w jednej linii, klasyfikatory po prawej i kolumna na jego `marks`, czyli to, co wiersz pokazuje dla faktu, który podaje (`"marks": { "key": { "text": "PK" } }` pokazuje `PK`; znacznik bez `text`, `"alternate": {}`, pokazuje wartość faktu, `AK1`). Elementy podrzędne wiersza to wcięte wiersze tej samej tabeli. Linia do wiersza wychodzi z tabeli z boku tego wiersza. Żaden z nich nie ma przegródek. Tak rysowane są encja i atrybut biblioteki `er`.
- **Zbiory kategorii i łuki wykluczające.** Rodzaj na kształcie podstawowym `category` jest rysowany z linii, które są `in` jego elementach, jako koło między elementem, który dzielą, a ich drugimi końcami (zob. [opis DSL](dsl/ports-and-groups.md#zbiory-kategorii-i-łuki-wykluczające)). Jego koło bierze znaki z faktów, które deklaruje rodzaj, zapisanych lub domyślnych: `o`, gdy `overlap` to `overlapping` (inaczej `d`), i podwójny trzon, gdy `complete` to `true`; rodzaj, który nie deklaruje żadnego z nich, rysuje `d` i pojedynczy trzon. Rodzaj na `arc` jest rysowany w poprzek swoich linii przy elemencie, który dzielą, i nie zajmuje miejsca w układzie. Tak rysowane są `category` i `arc` z biblioteki `er`.
- **Wygląd faktów.** `factStyles` podaje klucze stylu, które fakt dodaje do wyglądu rodzaju, gdy element go podaje i nie jest on `false`, pod blokami stylu: `"factStyles": { "key": { "fontStyle": "4" } }` podkreśla nazwę atrybutu kluczowego. W `relationships` działa to tak samo dla linii, a `endArrows` podaje grot, który krotność rysuje na swoim końcu zamiast tekstu (`"1..*": { "arrow": "ERoneToMany" }`, kurza stopka).
- **Fakty.** `facts` deklaruje, co element rodzaju może podać (`"key": { "type": "bool", "default": false }`). Dokument zapisuje je jako klauzule (`key true`, `alternate "AK1"`), zob. [Fakty](#fakty) niżej.
- **Co posiada.** `owns`, lista rodzajów biblioteki, to wszystko, co element danego rodzaju może mieć w sobie (rodzaj zbudowany na jednym z nich też się liczy); wszystko inne zadeklarowane w środku jest błędem, który pokazuje `in` do napisania zamiast tego. Tor z biblioteki `bpmn` ma `"owns": ["lane"]`: tor jest właścicielem swoich torów podrzędnych, a jego węzły przepływu zostają w puli i mówią `in` tor. Element `in` takiej grupie dostaje ostrzeżenie, gdy nie jest zadeklarowany bezpośrednio we właścicielu grupy, należy do dwóch grup jednego właściciela albo do grupy i grupy, która ją zawiera. Język sprawdza `owns` tylko dla bibliotek wbudowanych.
- **Stereotyp.** Element danego rodzaju, który ma elementy potomne, jest rysowany jako
  obramowanie z etykietą `Name [stereotype]`.
- **Dostępność w narzędziach.** Serwer językowy podpowiada po `=` rodzaje z przedrostkiem
  `alias:` i wskazuje ostrzeżeniem nazwę rodzaju, którego nie ma w bibliotece. Tak samo
  ostrzegają `diadraw check` i `render`. Paleta w aplikacji internetowej wyświetla rodzaje
  w sekcji _Kinds_; wybranie jednego z nich deklaruje element tego rodzaju.

W modelu rodzaje zachowują pełną nazwę z aliasem (`team:topic`), dzięki czemu pozostaje ona
również w dokumencie po zapisaniu modelu w postaci tekstu.

Kształt, którego wpis w manifeście ma `kind`, jest zarazem rodzajem rysowanym tym kształtem: `db = team:store "Orders"` to baza danych. Rodzaj, który biblioteka wymienia w `renamed`, jest błędem pokazującym nową pisownię. `kind` rodzaju nazywa rodzaj, na którym jest zbudowany, wbudowany albo inny z tej biblioteki (`"merge": { "kind": "process", "base": "merge" }`): blok stylu lub selektor tego rodzaju sięga go jak rodzaju zadeklarowanego, a bez własnego `base` ani `shape` rysuje się jak tamten rodzaj: najbliższym `shape` w górę rodzajów, na których jest zbudowany, i najbliższym obrysem dla układu i eksportów. Jak rodzaj zadeklarowany przejmuje też przegródki rodzajów biblioteki, na których jest zbudowany (przed własnymi; przegródka, którą powtarza, zostaje na miejscu z bazy, a `lib build` ostrzega o tym), oraz ich najbliższe `width` i `height`, `hideName` i `kindLabel`, gdy sam ich nie podaje. Dokument może też deklarować własne rodzaje, oparte na rodzaju z biblioteki albo wbudowanym ([dsl.md](dsl/styles-and-themes.md#własne-rodzaje)).

### Fakty

Rodzaj, kształt rysujący rodzaj, rodzaj relacji i `plainRelationship` mogą deklarować `facts`: klauzule, które piszą ich elementy lub linie (`trigger message`, [dsl.md](dsl/libraries-and-facts.md#fakty-rodzajów)). Każdy fakt to nazwa z przyjmowanymi `values` albo z `type`, do tego opcjonalnie `default` i `description`:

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

Są dwa wyjątki dla dostawców, każdy dozwolony tylko dla jednej biblioteki wbudowanej (jej nazwa, strona dostawcy jako źródło, bez dodatkowych warunków): `LicenseRef-AWS-Architecture-Icons` dla `aws` i `LicenseRef-Google-Cloud-Icons` dla `gcp`. AWS i Google publikują swoje ikony do diagramów bez własnej licencji, a biblioteki dostarczają je tak, jak zostały opublikowane (zob. [biblioteki `aws` i `gcp`](#biblioteki-wbudowane)). W każdej innej bibliotece mają status `unknown`. Do bibliotek wbudowanych trafiają z `assets/builtin/` wyłącznie biblioteki o statusie `allowed`. Zestawy szablonów draw.io mają status `restricted` i w ogóle nie są dostarczane (zob. [Szablony draw.io](#szablony-drawio) oraz [docs/decisions/drawio-stencils-are-not-shipped.md](decisions/drawio-stencils-are-not-shipped.md)).

## Biblioteki wbudowane

Źródła znajdują się w `assets/builtin/`. Polecenie `node tools/gen/builtin_libraries.mjs`
(wykonywane po `npm run build -w @diadraw/wasm`) buduje je za pomocą rdzenia i zapisuje
po jednym pliku `src/library/src/builtin/<name>.inc` na bibliotekę, z jej JSON-em po jednej wartości w wierszu, oraz `src/library/src/builtin_libraries.inc`, który je dołącza i wymienia każdą z nazwą, wersją i opisem; rdzeń je wkompilowuje. Zmiany w różnych bibliotekach albo w różnych rodzajach jednej biblioteki łączą się wtedy bez konfliktów. Rdzeń czyta bibliotekę wbudowaną dopiero wtedy, gdy dokument lub aplikacja po raz pierwszy o nią poprosi, więc dokument, który z żadnej nie korzysta, nic za nie nie płaci, a ich wyliczenie czyta tylko tę listę.

- **`c4`**: rodzaje modelu C4, które nie są wbudowane. Abstrakcje C4 to `person`, `system`, `container` i `component`, a obok nich `database` i `queue`; poziom wynika z zagnieżdżenia, a element zewnętrzny to `tag "external"`. Biblioteka dodaje:
  - `c4:browserapp` i `c4:mobileapp`, kontenery działające na urządzeniu użytkownika (zbudowane na `container`, więc `style container` i `include container` je obejmują), rysowane grafikami przeglądarki i telefonu z biblioteki;
  - `c4:environment`, środowisko wdrożeniowe, rysowane jako ramka wokół swoich węzłów;
  - `c4:node`, węzeł wdrożeniowy, dowolnie zagnieżdżany, z technologią jako klasyfikatorem i faktem `instances` (tekst: `"3"`, `"1..N"`), rysowanym jako `x3` w prawym dolnym rogu;
  - `c4:infrastructure`, usługę DNS, równoważnik obciążenia lub zaporę;
  - `c4:instance`, działającą kopię systemu, kontenera, bazy danych lub kolejki, z faktem `of` (element, którego jest instancją). Jest rysowana jako ten element (jego rodzaj, kształt i kolory, nazwa, klasyfikatory, opis i jego znaczniki przed znacznikami instancji), z wyjątkiem tego, co instancja podaje sama; zapisana bez nazwy, przejmuje nazwę elementu. Selektor wybiera ją tak, jak jest zapisana: przez `c4:instance`, rodzaj na niej zadeklarowany i jej własne znaczniki, więc `include container` dodaje kontenery, a nie ich instancje. Dostaje styl tego elementu, potem wygląd rodzaju zadeklarowanego na niej, a nad nim bloki dla jej własnych rodzajów, znaczników i nazwy, w zwykłej kolejności; rodzaj i znacznik bloku muszą być oba instancji (`style c4:instance tag "hot"`). Eksport do draw.io zachowuje na razie instancję tak, jak jest zapisana, ale z etykietą nazwy, pod którą jest rysowana. Instancja bez `of` lub instancja czegoś innego daje ostrzeżenie; zapisana bez nazwy instancja żadnego elementu (lub innej instancji) jest rysowana bez nazwy (`hideName` jej rodzaju). Widok rysuje między dwiema instancjami w jednym środowisku linię dla każdej linii między tym, czego są instancjami (albo pierwszą między elementami w ich wnętrzu), z jej etykietą, klasyfikatorami, rodzajem, znacznikami i wyglądem: linie między instancjami są rysowane, a nie zapisywane. Linia zapisana między instancjami albo wychodząca z węzła infrastruktury jest rysowana tak, jak ją zapisano.

  ```
  use "c4@^1"

  model {
    bank = system "Internet banking" {
      api = container "API" classifier "Java"
    }
    live = c4:environment "Live" {
      web1 = c4:node "bigbank-web" classifier "Ubuntu 22.04" instances "4" {
        api = c4:instance of bank.api
      }
      lb = c4:infrastructure "Load balancer" classifier "F5"
    }
    live.lb -> live.web1 "forwards to" classifier "HTTPS"
  }
  ```

  Rodzaje C4 piszą swój typ razem z technologią, `[Deployment Node: Ubuntu 22.04]` (zob. klasyfikatory w [dsl.md](dsl/README.md#przykład)). Kształty biblioteki (osoba, system oprogramowania, kontener, komponent, baza danych, kolejka, przeglądarka i aplikacja mobilna, każdy także w wariancie zewnętrznym, jeśli C4 go ma) są wyglądem, `style db { shape c4:database }`, a nie rodzajami: `c4:person_ext` i pozostałe są błędami, które pokazują, co napisać (`person … tag "external"`, `database`, `c4:browserapp`). Kształt złożony „usługa z bazą danych” oraz fragmenty „kontekst systemu” i „aplikacja internetowa, API i baza danych”. Mapowania: makra C4-PlantUML (`Person`, `System_Ext`, `ContainerDb`, `ComponentQueue`, `Deployment_Node`, `Node`, …) i kształty Structurizr (`WebBrowser`, `Cylinder`, `Pipe`, …). Importer Structurizr zapisuje model wdrożenia przestrzeni roboczej jako te rodzaje, a importer C4-PlantUML zapisuje `Deployment_Node` lub `Node` jako `c4:node` z typem jako technologią. Grafiki są oryginalne.

- **`aws`**: usługi i zasoby AWS jako rodzaje, rysowane ikonami architektury AWS (pakiet ikon z 31 lipca 2026): `db = aws:dynamodb "Orders"`. Identyfikator rodzaju to nazwa AWS małymi literami, bez spacji i znaków interpunkcyjnych i bez początkowego „Amazon” lub „AWS” (`aws:lambda`, `aws:apigateway`, `aws:cloudfront`, `aws:stepfunctions`), a tam, gdzie krótka nazwa AWS jest tą, którą wszyscy piszą — ta nazwa: `aws:s3`, `aws:s3glacier`, `aws:sqs`, `aws:sns`, `aws:ses`, `aws:ecs`, `aws:eks`, `aws:ecr`, `aws:iam`, `aws:kms`, `aws:vpc`, `aws:elb`, `aws:ebs`, `aws:efs`, `aws:msk`, `aws:mwaa`, `aws:dms`, `aws:cli`, `aws:cdk`, `aws:evs`, `aws:flink`, `aws:prometheus` i `aws:grafana`. Każdy jest zbudowany na rodzaju wbudowanym, więc `include database` i `style container` go obejmują: magazyny danych na `database` (RDS, Aurora, DynamoDB, S3, EBS, EFS, …), komunikacja na `queue` (SQS, SNS, MQ, EventBridge, Kinesis, MSK, …), to, co uruchamia twój kod, na `container` (EC2, Lambda, ECS, EKS, Fargate, App Runner, Step Functions, …), a reszta na `component`. Klasyfikator pozostaje twój (`classifier "MySQL 8"`).
  - **Usługi.** Jest ich 302, po jednej na każdą ikonę usługi, z 26 kategoriami AWS jako kategoriami. Usługa jest rysowana swoją ikoną, glifem na kafelku w kolorze kategorii, z nazwą pod spodem i usługą pod nią (`kindLabel`): Orders nad `[Amazon RDS: MySQL 8]`. Zasób rysuje swoją etykietę tak samo.
  - **Zasoby.** Jest ich 445, po jednym na każdą ikonę zasobu, który jest osobną rzeczą. Identyfikator zasobu to identyfikator jego usługi i nazwa zasobu pisane łącznie (`aws:ec2instance`, `aws:s3bucket`, `aws:lambdafunction`, `aws:iamrole`, `aws:auroramysqlinstance`, `aws:iotthingfreertosdevice`, `aws:iotgreengrasscomponent`, `aws:route53hostedzone`), a zasób jest zbudowany na rodzaju swojej usługi, więc kubeł jest bazą danych, tak jak S3. Ogólne ikony AWS to zasoby bez usługi (`aws:client`, `aws:internet`, `aws:officebuilding`, `aws:server`, …). Tam, gdzie identyfikator byłby identyfikatorem usługi, kończy się na `resource`: `aws:cloudmapresource` to zasób Cloud Map o nazwie Resource.
  - **Inne obrazy to kształty.** Ikona, która rysuje coś, co już jest rodzajem, jest kształtem wybieranym w bloku stylu, a nie rodzajem: ikony alternatywne AWS (`aws:aurorainstancealternate`, `aws:internetalt1`, …), ikony zasobów, które ponownie rysują usługę (`aws:ec2autoscalingresource`, `aws:s3onoutpostsresource`, `aws:cloud9resource`, `aws:managementconsoleresource`, `aws:iotlambdafunction`), ogólne ikony Database i Shield (`aws:database`, `aws:shieldresource`) oraz ikony osób AWS (`aws:user`, `aws:users`, `aws:authenticateduser`): `style db { shape aws:aurorainstancealternate }`, `style customers { shape aws:users }` dla `person`. Zapisanie jednej z nich jako rodzaju daje uwagę, która to mówi.
  - `aws:service` to usługa, której biblioteka nie wymienia: jej fakt `category` (jeden z 26 identyfikatorów kategorii, np. `compute` lub `databases`) wybiera ikonę, a klasyfikator ją nazywa. Wartość domyślna, `other`, rysuje zwykły kafelek DiaDraw.
  - **Grupy.** Grupy AWS to rodzaje zbudowane na `group`, rysowane tak, jak rysuje je AWS: obrys w kolorze grupy, przerywany tam, gdzie AWS go przerywa, kwadratowe rogi i ikona grupy w lewym górnym rogu, jeśli AWS ją daje: `aws:cloud`, `aws:region`, `aws:availabilityzone`, `aws:account`, `aws:publicsubnet`, `aws:privatesubnet`, `aws:securitygroup`, `aws:autoscalinggroup`, `aws:ec2instancecontents`, `aws:servercontents`, `aws:corporatedatacenter`, `aws:spotfleet` i `aws:iotgreengrassdeployment`. Zawierają to, co w nich zapisano, albo to, co wskazuje je przez `in` (podsieć jest w strefie dostępności i w VPC). VPC, środowisko Elastic Beanstalk, przepływ Step Functions lub rdzeń IoT Greengrass to jego usługa z elementami podrzędnymi, rysowana w kolorze grupy AWS z ikoną usługi w rogu i usługą po nazwie, chyba że ma klasyfikator: `Shop [Amazon Virtual Private Cloud]`. Każde inne grupowanie to zwykła `group`.
  - Motyw `aws:amazon` rysuje linie i ich etykiety w kolorze Squid Ink AWS, każdą inną ramkę (zwykłą `group`, system z elementami podrzędnymi) w szarości ogólnej grupy AWS, a zwykłą `group` linią przerywaną z kwadratowymi rogami, tak jak AWS rysuje swoją ogólną grupę.
  - **draw.io.** Import z draw.io czyta ikony AWS, kształty zasobów i grupy draw.io (jego paletę aws4 i starszą aws3) jako te rodzaje, a jego ramki stref dostępności i grup zabezpieczeń jako te grupy, zawierające narysowane w nich elementy; eksport zapisuje rodzaje z powrotem jako kształty AWS draw.io. Zob. [draw.io’s AWS shapes are read as the aws kinds](decisions/drawios-aws-shapes-are-read-as-the-aws-kinds.md).

  ```
  use "aws@^1"

  model {
    cloud = aws:cloud "AWS Cloud" {
      eu = aws:region "eu-west-1" {
        vpc = aws:vpc "Shop" {
          az = aws:availabilityzone "eu-west-1a" {
            web = aws:ec2instance "Storefront"
            db = aws:rds "Orders" classifier "MySQL 8"
          }
        }
        orders = aws:sqs "orders"
        fn = aws:lambda "Fulfilment"
      }
    }
    users = person "Customers"
    users -> cloud.eu.vpc.az.web
    cloud.eu.vpc.az.web -> cloud.eu.vpc.az.db
    cloud.eu.vpc.az.web -> cloud.eu.orders "order placed"
    cloud.eu.orders -> cloud.eu.fn
  }

  style users { shape aws:users }

  view shop {
    include **
    theme aws:amazon
  }
  ```

  Ikony należą do AWS i są takie, jak AWS publikuje je do diagramów; nie mają własnej licencji, więc licencja biblioteki to `LicenseRef-AWS-Architecture-Icons`, którą sprawdzanie licencji dopuszcza tylko dla tej biblioteki (`assets/builtin/aws/NOTICE`). `node tools/gen/aws_library.mjs` zapisuje bibliotekę z pakietu ikon AWS i `tools/gen/aws_catalog.json`.

  Importy zapisują te rodzaje. Importer PlantUML czyta makra zestawów `awslib10` i `awslib14` biblioteki standardowej (`awslib` to `awslib14`) oraz aws-icons-for-plantuml po adresie URL `AWSPuml` lub z kopii lokalnej: `Lambda(fn, "Handler")` to `fn = aws:lambda "Handler"`, makro grupy zawiera to, co w nim zapisano (`VPCGroup(vpc, "Shop") {` to `aws:vpc` z elementami podrzędnymi, `AWSCloudGroup(cloud)` bez etykiety ma tytuł AWS Cloud), a ogólne grupy AWS to wbudowana `group`. Trzeci argument, który tylko powtarza nazwę usługi, jest pomijany, każdy inny jest klasyfikatorem. Inny obraz rodzaju to ten rodzaj z kształtem: `Users(u, "Customers")` to `person` ze `style u { shape aws:users }`, ikona alternatywna — jej rodzaj z kształtem alternatywnym. Usługa przemianowana przez AWS to dzisiejsza (`KinesisFirehose` to `aws:datafirehose`); usługa wycofana (`OpsWorks`) i ikona kategorii (`Analytics`) są importowane jako `aws:service` z kategorią, a nazwa wycofanej usługi staje się klasyfikatorem; typ instancji EC2 to `aws:ec2instance` z typem jako klasyfikatorem (`EC2C5Instance` to `classifier "C5"`). Importer Structurizr czyta element oznaczony znacznikiem motywów AWS Structurizr (`Amazon Web Services - Lambda`) jako jego rodzaj i pomija znacznik; znacznik ikony osoby daje elementowi kształt AWS i zachowuje jego rodzaj (także osoby), instancja pozostaje instancją tego, czym była, a węzeł wdrożeniowy, który podaje liczbę `instances`, pozostaje `c4:node`. `node tools/gen/aws_import_names.mjs` zapisuje nazwy z `tools/gen/aws_import_names.json`, który przypisuje każde makro i każdy znacznik tych zestawów. Makra starszego zestawu `aws` biblioteki standardowej, pisane wielkimi literami (`LAMBDAFUNCTION`), do nich nie należą: pozostają polami ikon, `shape image`.

  `plantuml-aws`, które rysowało nazwy AWS z PlantUML jako pola ikon, zostało wycofane na rzecz tej biblioteki: `use "plantuml-aws@…"` jest zgłaszane jako brakująca biblioteka, z ostrzeżeniem, które wskazuje `aws`.

- **`drawio-*`**: 204 zestawy szablonów draw.io. Są objęte ograniczeniami i nie są dostarczane, tylko czytane z kopii, którą wskażesz; zob. [Szablony draw.io](#szablony-drawio).
- **`gcp`**: produkty Google Cloud jako rodzaje, po jednym na każdy z 205 produktów z przewodnika Google „Google Cloud product icons” (maj 2026), z 26 kategoriami przewodnika jako kategoriami: `db = gcp:cloudsql "Orders"`. Identyfikator rodzaju to nazwa produktu małymi literami, bez spacji i znaków interpunkcyjnych i bez początkowego „Google” lub „Google Cloud” (`gcp:cloudrun`, `gcp:bigquery`, `gcp:pubsub`, `gcp:spanner`), a siedem długich nazw jest skróconych, sześć tak, jak skraca je Google: `gcp:gke`, `gcp:iam`, `gcp:kms`, `gcp:vpc`, `gcp:secops`, `gcp:managedad` i `gcp:fleetrouting` (Cloud Optimization AI Fleet Routing API). Każdy jest zbudowany na rodzaju wbudowanym, więc `include database` i `style container` go obejmują: magazyny danych na `database` (Cloud SQL, Spanner, BigQuery, Cloud Storage, …), Pub/Sub i Cloud Tasks na `queue`, to, co uruchamia twój kod, na `container` (Compute Engine, Cloud Run, Cloud Functions, App Engine, GKE, Dataflow, …), a reszta na `component`. Klasyfikator pozostaje twój (`classifier "PostgreSQL 15"`).
  - Produkt jest rysowany ikoną Google, z nazwą pod spodem: 19 produktów podstawowych własnymi czterokolorowymi ikonami, każdy inny produkt dwukolorową ikoną swojej kategorii, tak jak przewiduje system ikon Google. Pod nazwą rysuje produkt (`kindLabel`), przed klasyfikatorami: Orders nad `[Cloud SQL: PostgreSQL 15]`. Produkt bez nazwy, `db = gcp:cloudsql`, rysuje Cloud SQL raz.
  - `gcp:product` to produkt, którego biblioteka nie wymienia: jego fakt `category` (jeden z 26 identyfikatorów kategorii, np. `networking` lub `databases`) wybiera ikonę, a klasyfikator go nazywa. Wartość domyślna, `other`, rysuje zwykły kafelek DiaDraw.
  - Granice Google Cloud to rodzaje zbudowane na `group`, wypełnione tak, jak wypełnia je paleta stref Google: `gcp:cloud`, `gcp:project`, `gcp:region`, `gcp:zone`, `gcp:subnet`, `gcp:instancegroup` i `gcp:pod`. Zawierają to, co w nich zapisano, albo to, co wskazuje je przez `in`. Sieć VPC lub klaster GKE to jego produkt z elementami podrzędnymi, rysowany jako ramka jak każdy element z elementami podrzędnymi, z ikoną w rogu i produktem (oraz klasyfikatorami) po nazwie: `Prod [Google Kubernetes Engine]`. Rozmiar ramki zależy od jej zawartości, a nie od tytułu, więc długi tytuł może z niej wystawać. Użytkownik to `person`, system zewnętrzny `system tag "external"`, centrum danych `group tag "on-premises"`.
  - Motyw `gcp:google` rysuje kolory Google: linie niebieskie, szare ze `tag "secondary"`, zielone ze `tag "success"`, czerwone ze `tag "failure"` i kropkowane ze `tag "optional"`, oraz wypełnienie systemu zewnętrznego.

  ```
  use "gcp@^1"

  model {
    shop = gcp:project "shop-prod" {
      eu = gcp:region "europe-west1" {
        web = gcp:cloudrun "Storefront"
        db = gcp:cloudsql "Orders" classifier "PostgreSQL 15"
        orders = gcp:pubsub "orders"
      }
      bq = gcp:bigquery "Analytics"
    }
    shop.eu.web -> shop.eu.db
    shop.eu.web -> shop.eu.orders "order placed"
    shop.eu.orders -> shop.bq tag "secondary"
  }

  view shop {
    include **
    theme gcp:google
  }
  ```

  Ikony należą do Google i są takie, jak Google publikuje je do diagramów; nie mają własnej licencji, więc licencja biblioteki to `LicenseRef-Google-Cloud-Icons`, którą sprawdzanie licencji dopuszcza tylko dla tej biblioteki (`assets/builtin/gcp/NOTICE`). `node tools/gen/gcp_library.mjs` zapisuje bibliotekę z dwóch archiwów ZIP Google i `tools/gen/gcp_catalog.json`.

  Importy zapisują te rodzaje. Importer PlantUML czyta makra zestawów `gcp1` i `gcp2026` biblioteki standardowej i starszego zestawu gcp-icons (`CloudRun(api, "API")`, `Cloud_SQL(db, "Orders", "PostgreSQL")`) jako ich produkty, `gcp:cloudrun` i `gcp:cloudsql`; trzeci argument, który tylko powtarza nazwę produktu, jest pomijany, każdy inny jest klasyfikatorem. Produkt wycofany przez Google (`CloudTestLab`) i ikona kategorii (`Networking`) są importowane jako `gcp:product` z kategorią, a nazwa wycofanego produktu staje się klasyfikatorem. Importer Structurizr czyta element oznaczony znacznikiem motywów Google Cloud Structurizr (`Google Cloud Platform - Cloud Run`, `Google Cloud - Cloud Run`) jako jego rodzaj i pomija znacznik; instancja pozostaje instancją tego, czym była, a węzeł wdrożeniowy, który podaje liczbę `instances`, pozostaje `c4:node`. `node tools/gen/gcp_import_names.mjs` zapisuje nazwy z `tools/gen/gcp_import_names.json`, który przypisuje każdy plik ikony tych zestawów.

  `plantuml-gcp`, które rysowało nazwy Google Cloud z PlantUML jako pola ikon, zostało wycofane na rzecz tej biblioteki: `use "plantuml-gcp@…"` jest zgłaszane jako brakująca biblioteka, z ostrzeżeniem, które wskazuje `gcp`.

- **`plantuml-azure`, `plantuml-kubernetes`, `plantuml-tupadr3`, `plantuml-office`, `plantuml-cloudinsight`, `plantuml-logos`, `plantuml-material`, `plantuml-elastic`, `plantuml-osa`, `plantuml-cloudogu`, `plantuml-ibm`, `plantuml-archimate`**: zestawy ikon biblioteki standardowej PlantUML w postaci bibliotek otwartych na dowolne nazwy kształtów. Dzięki mapowaniom `plantuml-include` i `plantuml-local` importer PlantUML rozpoznaje `!include <azure/…>`, typowe adresy URL i kopie dołączone do projektu. Makro ikony, np. `AzureFunction(fn, "Handler")`, jest importowane jako `style fn { shape azure:AzureFunction }` z deklaracją `use "plantuml-azure@^1" as azure`.
- **`er`**: rodzaje encja-związek, `entity`, `attribute`, `relationship`, `associative`, `category` i `arc`, oraz rodzaje relacji `relates`, `participates` i `subtype`, z ich faktami. Rysowane w notacji kurzej stopki: encja to tabela jej atrybutów ze znacznikami `PK`, `FK` i `AK` i podkreślonymi kluczami, linia `relates` jest przerywana (ciągła, gdy `identifying`), a krotność każdego końca to kurza stopka (`"1"`, `"0..1"`, `"1..*"`, `"0..*"` oraz `"*"`, `"N"` i `"M"`; inne zostają tekstem). Linia do atrybutu wychodzi z tabeli z tego wiersza. Rodzaje nie mają przegródek: atrybuty encji to elementy w jej wnętrzu. Kategoria jest rysowana jako zbiór kategorii, a łuk jako łuk wykluczający, z linii, które są `in` nich.
- **`bpmn`**: BPMN 2.0, po jednym rodzaju na element: `task`, `usertask`, `servicetask`, `sendtask`, `receivetask`, `manualtask`, `businessruletask`, `scripttask`, `subprocess`, `transaction`, `adhocsubprocess`, `eventsubprocess`, `callactivity`, `start`, `catch`, `throw`, `boundary`, `end`, `exclusive`, `inclusive`, `parallel`, `complex`, `eventbased`, `dataobject`, `datainput`, `dataoutput`, `datastore`, `message`, `annotation`, `group`, `pool`, `lane`, `choreographytask`, `subchoreography`, `callchoreography`, `conversation`, `subconversation`, `callconversation`. Zdarzenia, bramki i dane opierają się na abstrakcyjnych `event`, `gateway` i `data`, a zadania z typem na `task`. To, co BPMN rysuje jako znacznik, jest faktem: `trigger`, `interrupting`, `loop`, `compensation`, `calls`, `instantiate`, `parallel`, `collection`, `state`, `multiple`, `party` i `initiator`; notacja jest z nich składana z oryginalnych grafik. Rodzaje relacji `messageflow`, `association` (z `towards`), `dataassociation` i `conversationlink` oraz fakty `condition "…"` i `default true` zwykłego `->`. Fragmenty „pętla zatwierdzania” i „zadanie z limitem czasu”. Mapowanie `bpmn` przypisuje rodzaj każdemu typowi elementu BPMN; import z draw.io czyta paletę BPMN draw.io jako te rodzaje (jej znaczniki jako fakty, jej tory jako grupy `in`). Nazwy sprzed wersji 1.1 są wymienione w `renamed`. Bibliotekę generuje `tools/gen/bpmn_library.mjs`.
- **`flowchart`**: symbole schematów blokowych z Ecma-4, ISO 5807 i palety draw.io jako 27
  rodzajów elementów (`use "flowchart@^1" as fc`, `read = fc:data "Read record"`). Operacje
  `predefined`, `preparation`, `manual`, `auxiliary`, `merge`, `extract`, `collate`, `sort` i
  `delay` są zbudowane na wbudowanym `process`, nośniki `document`, `documents`, `manualinput`,
  `card`, `carddeck`, `cardfile`, `papertape`, `tape`, `drum`, `disk`, `internal`, `stored`,
  `offline` i `display` na `data` biblioteki; do tego `parallel`, `loop` i `comment`. `process`,
  `decision`, `start` i `end` pozostają wbudowane. Rodzaje linii to `transport` (podwójny grot),
  `link` (zygzak), `deferred` (kropkowana), `jump` (strzałka z kreską) i `annotates` (przerywana
  linia komentarza). `loop` jest rysowana wokół powtarzanych kroków, swoich elementów podrzędnych, z ograniczeniami początku i końca; proces `predefined` jest `closed`, jego elementy podrzędne są jego definicją: główny schemat rysuje go zamkniętego, a widok tego elementu – podprogram.

## Szablony draw.io

Zestawy szablonów draw.io są konwertowane na biblioteki o nazwach `drawio-<set>` (`drawio-aws4`, `drawio-azure`, `drawio-cisco19`, `drawio-flowchart`, …). Łącznie to 204 zestawy i 9088 kształtów z draw.io 32.6.9. Gdy wskażesz ich kopię (niżej), używa się ich jak każdej innej biblioteki:

```
use "drawio-aws4@^32" as aws4

style fn { shape aws4:lambda_function }

model {
  fn = component "Handler"
}
```

**Obowiązują ograniczenia licencyjne i DiaDraw ich nie dostarcza.** Samo draw.io jest objęte licencją Apache-2.0, jednak bez pisemnej zgody jego szablonów nie wolno używać w produktach ani na platformie handlowej Atlassian, rozpowszechniać w celu użycia z nimi ani w nie włączać. Zestawy dostawców (AWS, Azure, GCP, Cisco, IBM, …) podlegają ponadto ich warunkom dotyczącym znaków towarowych. Zob. `assets/NOTICE`. Dlatego żadna aplikacja, pakiet ani wiązanie ich nie zawiera. Są przechowywane w postaci skompresowanej gzipem w `assets/drawio/` repozytorium, tylko do budowania i testów.

Aby ich użyć, wskaż DiaDraw folder z przekonwertowanymi zestawami (`index.json.gz` i `sets/`): własną konwersję albo `assets/drawio/` w kopii repozytorium. Aplikacje natywne, rozszerzenie VS Code i pakiet Pythona czytają `$DIADRAW_DRAWIO`, a środowiska WebAssembly przyjmują `setFileSystem(fs, { drawio })`. Zestaw jest wtedy czytany dopiero, gdy dokument z niego korzysta, a `diadraw lib list` oznacza każdy zestaw jako objęty ograniczeniami. Bez nich import z draw.io rysuje kształty z szablonów jako pola ikon.

Gdy zestawy są wskazane, importer draw.io rysuje kształty z szablonów za pomocą tych bibliotek, w kolorach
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
  przedrostkach `alias:`, a po `=` — rodzaje elementów z bibliotek. Wewnątrz `model { … }`
  proponuje wstawianie fragmentów kodu z polami do wypełnienia w miejscu parametrów.
  Brak biblioteki, nieznany kształt lub nieznany rodzaj elementu powodują ostrzeżenie.
- **Edytor internetowy**: przycisk **Add** otwiera panel rodzajów wbudowanych oraz zwykłych i złożonych kształtów, rodzajów elementów i fragmentów z bibliotek wbudowanych, z wyszukiwaniem według nazwy i słów kluczowych. Kliknięcie kształtu dodaje element o tym kształcie (oraz deklarację `use` biblioteki, jeśli dokument jeszcze jej nie ma) jako jedną operację, którą można cofnąć. Kliknięcie fragmentu wstawia jego tekst na końcu modelu.
- **Kolejność w Add**: Add w aplikacjach natywnych wymienia rodzaje biblioteki według kategorii, kategorie w kolejności, w jakiej pojawiają się po raz pierwszy w `kinds` manifestu, a rodzaje w każdej z nich w kolejności manifestu. Galeria w aplikacji internetowej robi tak samo, gdy każdy kształt biblioteki jest w kategorii zawierającej rodzaje; w przeciwnym razie zachowuje kolejność rdzenia, najpierw kształty.
- **Motywy**: `theme alias:name` wybiera motyw biblioteczny; za jego odszukanie odpowiada
  `RenderOptions.themes` (`LibrarySet::theme_resolver()`). Wiersz poleceń i serwer językowy
  ostrzegają, jeśli biblioteka nie ma wskazanego motywu.
- **Mechanizm renderujący**: `RenderOptions.shapes` odnajduje rysunki wskazane przez
  odwołania; etykiety są umieszczane pod rysunkami. `RenderOptions.kinds` przypisuje
  rodzajom elementów z bibliotek kształt i kolory. `create_measure(theme, shapes, kinds)`
  odpowiednio dobiera ich rozmiary. `LibrarySet::renderer()` udostępnia oba mechanizmy.
