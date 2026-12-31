# Manifest

Folder źródłowy biblioteki zawiera `diadraw-library.json`, czyli manifest. Podaje on nazwę biblioteki i wymienia, co biblioteka zawiera. `diadraw lib init` zapisuje pierwszy manifest, a `diadraw lib build` sprawdza go i buduje z niego bibliotekę ([Polecenia diadraw lib](commands.md)).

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
    "queue": { "label": "Queue", "svg": "shapes/queue.svg", "kind": "queue" },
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
    "gateway_with_queue": {
      "width": 120,
      "height": 48,
      "parts": [
        { "shape": "gateway", "x": 0, "y": 0, "width": 48, "height": 48 },
        { "shape": "queue", "x": 72, "y": 0, "width": 48, "height": 48 }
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

## Pola

| Pole                                 | Zawartość                                                                                                                          |
| ------------------------------------ | ---------------------------------------------------------------------------------------------------------------------------------- |
| `name`, `version`, `description`     | Nazwa biblioteki, jej wersja i jedno zdanie o niej: [Nazwa i wersja](#nazwa-i-wersja)                                              |
| `license`, `licenseNotes`, `source`  | Licencja rysunków i to, skąd pochodzą: [Licencja i źródło](#licencja-i-źródło)                                                     |
| `shapes`                             | Rysunki, na które wskazuje `shape` w bloku stylu: [Kształty i kształty złożone](shapes.md)                                         |
| `open`                               | To, że każda nazwa kształtu jest przyjmowana: [Biblioteka otwarta](shapes.md#biblioteka-otwarta)                                   |
| `colors`                             | Kolory w rysunkach, które oznaczają własne kolory elementu: [Paczki i oczyszczanie](bundles.md#oczyszczanie-przy-każdym-rysowaniu) |
| `composites`                         | Kształty rysowane z innych kształtów: [Kształty złożone](shapes.md#kształty-złożone)                                               |
| `kinds`                              | Rodzaje elementów: [Rodzaje w manifeście](kinds.md)                                                                                |
| `parts`                              | Rysunki, z których składa się `drawing` rodzaju: [Rysunek z części](kind-looks.md#rysunek-z-części)                                |
| `relationships`, `plainRelationship` | Rodzaje linii i fakty zwykłej linii: [Rodzaje relacji w manifeście](relationships.md)                                              |
| `notations`                          | Inne sposoby rysowania rodzajów biblioteki: [Notacje w manifeście](notations.md)                                                   |
| `themes`                             | Motywy, które dokument może wybrać: [Motywy](#motywy)                                                                              |
| `fragments`                          | Kawałki tekstu DiaDraw do wstawienia: [Fragmenty](#fragmenty)                                                                      |
| `mappings`                           | Nazwy, których inne formaty używają dla zawartości biblioteki: [Odwzorowania](#odwzorowania)                                       |
| `renamed`                            | Rodzaje, których nazwę zmieniła któraś wersja, i to, co teraz pisać: [Rodzaje o zmienionej nazwie](#rodzaje-o-zmienionej-nazwie)   |
| `dependencies`                       | Biblioteki, których nazw używa ta biblioteka: [Zależności](#zależności)                                                            |

Identyfikator kształtu, kształtu złożonego, rodzaju, rodzaju relacji, części, motywu, notacji i fragmentu to litera lub `_`, a potem litery, cyfry i `_`.

Każdy inny klucz `lib build` kopiuje do paczki bez zmian. Biblioteki dostarczane z DiaDraw podają w ten sposób swojego autora (`author`).

## Nazwa i wersja

| Pole          | Co przyjmuje                                                                                              |
| ------------- | --------------------------------------------------------------------------------------------------------- |
| `name`        | Małe litery, cyfry, `-`, `.` i `_`, jak w nazwie pakietu npm. Przed nią może stać zakres npm: `@acme/kit` |
| `version`     | Wersja semver, na przykład `1.0.0`                                                                        |
| `description` | Zdanie, które mówi, czym jest biblioteka                                                                  |

Nazwa zaczyna się od litery lub cyfry, a zakres npm tak samo. Ma najwyżej 214 znaków.

## Licencja i źródło

`license` to wyrażenie SPDX dla rysunków, a `licenseNotes` zawiera warunki, które wykraczają poza nie. Manifest bez `license` to błąd. Które licencje przyjmuje `lib build`, mówi strona [Licencje](licences.md).

`source` zapisuje, skąd pochodzą rysunki:

| Klucz  | Co mówi                                                                                              |
| ------ | ---------------------------------------------------------------------------------------------------- |
| `kind` | `original` dla własnej pracy biblioteki. Biblioteki wbudowane zapisują też `other`                   |
| `url`  | Strona lub repozytorium, z którego wzięto rysunki                                                    |
| `sets` | Pliki szablonów, w bibliotece utworzonej przez `lib build --drawio`. Jej `kind` to `drawio-stencils` |

`kind` i `url` czyta sprawdzanie licencji. Nic innego nie czyta `source`.

## Motywy

Dokument wybiera motyw biblioteki przez `theme team:corporate`, a buduje na nim przez `theme mine extends team:corporate { … }` ([Własne motywy](../dsl/your-own-themes.md)). Manifest zapisuje motyw jako JSON:

| Klucz                  | Co mówi                                                                                        |
| ---------------------- | ---------------------------------------------------------------------------------------------- |
| `extends`              | Motyw, od którego zaczyna: motyw wbudowany, inny motyw tej biblioteki albo `dep:theme`         |
| `label`, `description` | Nazwa motywu i jedno zdanie o nim                                                              |
| `background` i podobne | [Klucze motywu](../dsl/your-own-themes.md#klucze-motywu), takie, jakie ustawia motyw dokumentu |
| `rules`                | Lista reguł, z których każda podaje wygląd elementów lub linii, do których sięga               |

Nazwa w `extends`, którą ma i biblioteka, i DiaDraw, oznacza motyw biblioteki. Motyw, który rozszerza motyw o własnej nazwie, rozszerza motyw wbudowany.

### Reguły motywu

| Klucz    | Co mówi                                                                           |
| -------- | --------------------------------------------------------------------------------- |
| `target` | `elements` albo `relationships`. Bez niego reguła dotyczy elementów               |
| `kind`   | Rodzaj, do którego sięga: rodzaj wbudowany, rodzaj tej biblioteki albo `dep:kind` |
| `tag`    | Znacznik, do którego sięga                                                        |
| `style`  | Klucze stylu, które ustawia, elementu lub linii. Wartość stylu to ciąg            |

Reguła bez `kind` i bez `tag` sięga do każdego elementu albo do każdej linii. Reguła dla linii podaje rodzaj relacji z biblioteki albo `async`.

| W motywie                                          | Co mówi `lib build`                         |
| -------------------------------------------------- | ------------------------------------------- |
| `shape` w `style` reguły                           | Błąd: motyw koloruje to, co rysuje dokument |
| `target`, który nie jest żadnym z tych dwóch       | Błąd                                        |
| Rodzaj, którego nie ma ani biblioteka, ani DiaDraw | Ostrzeżenie, które podaje najbliższy rodzaj |
| Klucz, którego motyw lub reguła nie ma             | Ostrzeżenie                                 |
| Stare klucze `nodes`, `edge` i `edgeText`          | Błąd, który pokazuje regułę do zapisania    |

## Fragmenty

Fragment to kawałek tekstu DiaDraw, który edytor wstawia do modelu.

| Klucz                              | Co mówi                                                                                        |
| ---------------------------------- | ---------------------------------------------------------------------------------------------- |
| `text`                             | Sam tekst albo ścieżka pliku `.draw` w folderze biblioteki                                     |
| `params`                           | Lista parametrów, każdy z `name` i `default`                                                   |
| `label`, `description`, `category` | Jego nazwa, jedno zdanie o nim i jego grupa na liście. Bez `category` grupą jest **Fragments** |

Tekst trafia do wnętrza `model { … }`. Może zawierać dwa rodzaje pól do wypełnienia:

| Pole do wypełnienia | Co jest wpisywane w jego miejsce                                                          |
| ------------------- | ----------------------------------------------------------------------------------------- |
| `${alias}`          | Alias, pod którym dokument importuje bibliotekę                                           |
| `${name}`           | Wartość parametru, a gdy jej nie ma, jego `default`, a gdy i tego nie ma, nazwa parametru |

`fragments/edge.draw` z przykładu może zawierać:

```
gw = ${alias}:edge "Gateway"
${service} = system "Service"
gw -> ${service}
```

`lib build` wstawia wartości domyślne i odczytuje wynik. Fragment, którego nie da się odczytać, to błąd:

```text
team-shapes: error: fragments.edge: Fragment does not parse: Expected an element kind after =, such as container, found "=" (line 1)
```

Gdzie edytor proponuje fragment, mówi strona [Gdzie widać biblioteki](where-libraries-show-up.md).

## Odwzorowania

`mappings` zapisuje nazwy, których inne formaty używają dla zawartości biblioteki. Pod każdym formatem nazwa z tego formatu prowadzi do identyfikatora kształtu lub rodzaju:

| Format                               | Jego nazwy                                                       |
| ------------------------------------ | ---------------------------------------------------------------- |
| `drawio`                             | Nazwa stylu kształtu draw.io, na przykład `mxgraph.team.gateway` |
| `plantuml`                           | Makro PlantUML, na przykład `Person_Ext`                         |
| `plantuml-include`, `plantuml-local` | Wzorzec ścieżki w `!include`, każdy zapisany z `"*"`             |
| `structurizr`                        | Kształt Structurizr, na przykład `WebBrowser`                    |
| `bpmn`                               | Typ elementu BPMN, na przykład `startEvent`                      |

Importery znają biblioteki dostarczane z DiaDraw i zestawy szablonów draw.io ([Szablony draw.io](drawio-stencils.md)). Nie czytają `mappings` biblioteki, którą sam dodajesz. Dlatego komórka draw.io z `mxgraph.team.gateway` z przykładu nadal importuje się jako zwykły prostokąt z ikoną.

## Rodzaje o zmienionej nazwie

`renamed` przechowuje stare identyfikatory rodzajów i rodzajów relacji, których nazwę zmieniła któraś wersja:

```json
"renamed": {
  "kinds": { "lb": "${alias}:edge" },
  "relationships": { "called": "${alias}:calls" }
}
```

Dokument, który nadal zapisuje stary identyfikator, dostaje błąd z tym, co teraz pisać:

```text
"team:lb" was renamed: write team:edge
```

Przy bibliotece, którą sam dodajesz, trzy miejsca nie dostają tego błędu:

| Gdzie zapisano stary identyfikator                           | Co dostaje                                                |
| ------------------------------------------------------------ | --------------------------------------------------------- |
| Blok `style relationship`                                    | Ostrzeżenie, że biblioteka nie ma takiego rodzaju relacji |
| Rodzaj zbudowany na rodzaju relacji: `kind r = team:invokes` | Ostrzeżenie, że biblioteka nie ma takiego rodzaju         |
| `include` lub `exclude` widoku                               | Nic                                                       |

Przy bibliotece wbudowanej to także błędy, w drugim miejscu dopiero wtedy, gdy rodzaju użyje linia.

`${alias}` oznacza alias z dokumentu, tak jak we fragmencie. Tekst może mówić więcej niż sam rodzaj, jak `"${alias}:start trigger timer"` w bpmn. Tam, gdzie mieści się tylko rodzaj, na przykład w regule stylu, komunikat podaje rodzaj: tekst do pierwszej spacji.

## Zależności

`dependencies` wymienia biblioteki, których nazw używa ta biblioteka, każdą z zakresem wersji:

```json
"dependencies": { "c4": "^1" }
```

Nazwę z zależności zapisuje się `dep:id`: `c4:person` to kształt `person` z `c4`. `dep` to alias, który zależność ma, gdy importuje się ją bez `as` ([Importowanie biblioteki](importing.md)), więc `team-shapes` to `team_shapes`.

| Gdzie                    | Co oznacza tam `dep:id`     |
| ------------------------ | --------------------------- |
| Część kształtu złożonego | Kształt                     |
| `shape` rodzaju          | Kształt lub kształt złożony |
| `extends` motywu         | Motyw                       |
| `kind` w regule motywu   | Rodzaj                      |

Dokument, który importuje bibliotekę, musi zaimportować także zależność. DiaDraw czyta wtedy `c4:person` pod aliasem, który dokument nadaje `c4`. Bez tego importu część, kształt lub motyw są pomijane i nic o tym nie informuje.

`lib build` ostrzega przy części i przy `shape` rodzaju, których biblioteki nie ma wśród zależności. Sprawdza, czy zakres jest zapisany jak zakres. Nic nie porównuje z nim wersji, którą importuje dokument.

## Co zgłasza lib build

`lib build` sprawdza cały manifest, zanim zacznie budować. Błąd zatrzymuje budowanie, a ostrzeżenie nie. Każdy komunikat zaczyna się od folderu biblioteki, tak jak go wpisano, i od miejsca w manifeście:

```text
team-shapes: error: version: version must be a semver version such as 1.0.0
team-shapes: warning: shapes.empty: Shape has neither svg nor base; it draws as a box
```

Co zgłasza `lib add` przy bibliotece już zbudowanej, mówi strona [Fakty w manifeście](facts.md#co-zgłaszają-lib-build-i-lib-add).
