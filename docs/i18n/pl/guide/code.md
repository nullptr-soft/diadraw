# Kod DiaDraw

Dla osób, które zmieniają DiaDraw albo wywołują go z własnego programu. Do rysowania diagramów nic z tej strony nie jest potrzebne.

Kod jest w [repozytorium DiaDraw](https://github.com/nullptr-soft/diadraw), na [licencji MIT](../../README.md#licensing).

## Od czego zacząć

| Co chcesz zrobić                                         | Przeczytaj                                                                                                                |
| -------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------- |
| Sprawdzać lub rysować diagramy z programu                | Pakiety dla języków [Python](python.md), [Node.js](../../bindings/node/README.md) i [Rust](../../bindings/rust/README.md) |
| Rysować diagramy na stronie internetowej                 | [Diagramy w Markdownie](markdown.md)                                                                                      |
| Zrozumieć, jak części do siebie pasują                   | [Architektura](../architecture.md)                                                                                        |
| Dowiedzieć się, dlaczego coś jest takie, a nie inne      | [Decyzje](../decisions/README.md), każda na jednej krótkiej stronie                                                       |
| Zmienić język                                            | [Zasady DSL](../dsl-principles.md)                                                                                        |
| Poprawić stronę tej witryny                              | Link **Edytuj stronę** na dole strony                                                                                     |
| Udostępnić Google Drive i OneDrive we własnej kompilacji | [Konfiguracja Google Drive i OneDrive](../cloud-storage-setup.md)                                                         |
| Wydać wersję                                             | [Wydawanie wersji](../releasing.md)                                                                                       |
| Zgłosić błąd lub coś zaproponować                        | [Zgłaszanie błędów i przekazywanie opinii](feedback.md)                                                                   |

## Jak to jest zbudowane

Każda aplikacja i każdy pakiet uruchamia jeden silnik, napisany w C++. Aplikacja internetowa, aplikacja na komputer i VS Code wczytują go jako WebAssembly.

```diadraw example title="Od tekstu do obrazu i z powrotem"
model {
  text = process "The text"
  document = process "The model"
  geometry = process "A view, laid out"
  picture = process "The picture"

  text -> document "parse"
  document -> geometry "lay out"
  geometry -> picture "render"
  picture -> text "an edit on the canvas"
}

view main {
  include *
  layout direction right
}
```

| Folder            | Zawartość                                                                                 |
| ----------------- | ----------------------------------------------------------------------------------------- |
| `src/`            | Silnik: [jak go budować i testować](../../src/README.md)                                  |
| `src/apps/`       | Aplikacja internetowa, aplikacja na komputer, rozszerzenie VS Code i aplikacja Confluence |
| `bindings/`       | Pakiety dla Pythona, Node.js i Rusta                                                      |
| `assets/builtin/` | Źródła bibliotek wbudowanych                                                              |
| `corpus/`         | Diagramy, które czytają testy                                                             |
| `docs/`           | Tekst tych stron                                                                          |
| `site/`           | [Witryna](../../site/README.md)                                                           |

Całą mapę ma [README repozytorium](../../README.md#repository-map).

## Budowanie i testy

Potrzebujesz CMake 3.25 lub nowszego, Ninja, kompilatora C++20 i Node 20 lub nowszego; do witryny potrzebny jest Node 22.23.4 lub nowszy. Polecenia oznaczone gwiazdką wymagają też [Emscripten](../../src/README.md#build), który buduje silnik jako WebAssembly.

| Aby                                                       | Uruchom                                                 |
| --------------------------------------------------------- | ------------------------------------------------------- |
| Zbudować silnik i wiersz poleceń oraz uruchomić ich testy | `cmake --workflow --preset core`                        |
| Zainstalować to, czego potrzebuje kod JavaScript          | `npm ci`                                                |
| Zbudować to, co rysuje diagramy witryny                   | `npx turbo run build --filter=@diadraw/markdown` ★      |
| Uruchomić aplikację internetową podczas jej zmieniania    | `npm run dev:web` ★                                     |
| Uruchomić witrynę podczas jej zmieniania                  | `npm ci --prefix site`, raz, a potem `npm run dev:site` |
| Sprawdzić formatowanie i zasady                           | `npm run check`                                         |
| Przetestować kod JavaScript                               | `npm test` ★                                            |

## Jak czytany jest tekst

| Część                                    | Do czego służy                                                                                                  |
| ---------------------------------------- | --------------------------------------------------------------------------------------------------------------- |
| [`diadraw.grammar`](../diadraw.grammar)  | Opisuje gramatykę w notacji Lezer, jako punkt odniesienia. Nic jej nie kompiluje                                |
| Parser, `src/dsl/src/syntax.cpp`         | Jest napisany ręcznie i po błędzie czyta dalej. Buduje drzewo opisane w gramatyce, z tymi samymi nazwami węzłów |
| `parse(source)`, `src/dsl/src/lower.cpp` | Zamienia drzewo na model. Zwraca też błędy i ostrzeżenia oraz miejsce każdej rzeczy w tekście                   |
| `print(model)`                           | Zapisuje model jako tekst. Każdy plik korpusu odczytany ponownie daje to samo                                   |

Otwarte prace nad językiem są na [liście zadań](../backlog.md#dsl).

## Nazwy w modelu

`parse` daje programowi dokument jako model, czyli obiekt, który można też zapisać jako JSON. Każdą jego część opisuje [`src/wasm/src/types.ts`](../../src/wasm/src/types.ts). Większość nazw to słowa języka. Najważniejsze, które nimi nie są:

| W tekście                                              | W modelu                                                                     |
| ------------------------------------------------------ | ---------------------------------------------------------------------------- |
| Etykieta elementu, grupy lub scenariusza               | `name`                                                                       |
| `classifier`, `tag`                                    | `classifiers` i `tags`, dwie listy                                           |
| `model "Shop"`                                         | `title`                                                                      |
| `attribute "x"` pod elementem                          | `compartments`, każda z `name` i swoimi `lines`                              |
| `scenario`, `theme … extends`, `kind`, `style`         | `scenarios`, `themes`, `kinds` i `styles`, listy modelu                      |
| `extends` motywu, rodzaj, na którym oparty jest `kind` | `extends` i `base`                                                           |
| `view v of shop`, widok elementu                       | `scope` widoku                                                               |
| `view v of login`, widok scenariusza                   | `scenario` widoku                                                            |
| `include container tag "x"`, `align tag "db"`          | `kind:container tag:x` w `include` widoku i `tag:db` w `elements` wskazówki  |
| `prop "k" "v"`                                         | `properties`                                                                 |
| `group "Build" { … }`                                  | `groups` modelu i `group` każdego elementu, który jest bezpośrednio w środku |
| `a <-> b`                                              | `bidirectional` relacji                                                      |
| `on` linii, która ma nazwę                             | `onRelationship` elementu                                                    |
| `style container tag "x" { … }`                        | `target` (`elements` lub `relationships`), `kind`, `tag` i `style`           |
| `import "uml"`, biblioteka                             | `libraries` modelu                                                           |

Wskazówki układu widoku to lista `hints`. Każda ma `kind`:

| W tekście                       | `kind`      | Co jeszcze zawiera                                                |
| ------------------------------- | ----------- | ----------------------------------------------------------------- |
| `pin a below b`                 | `pin`       | `element`, `placement`, `reference`                               |
| `pin a b first`                 | `pinEnd`    | `elements` oraz `end`: `first` lub `last`                         |
| `pin a at 10, 20 size 120, 60`  | `pinAt`     | `element`, `x`, `y`, a także `width` i `height`, jeśli ma rozmiar |
| `route a -> b via 1, 2`         | `route`     | `relationship`, `points`, `exit`, `entry`                         |
| `size a 200, 80`                | `size`      | `element`, `width`, `height`                                      |
| `rotate a 30`                   | `rotate`    | `element`, `degrees`                                              |
| `connector "A" a -> b`          | `connector` | `relationship`, `label`                                           |
| `align a b`                     | `align`     | `elements` oraz `axis`: `across`, `horizontal` lub `vertical`     |
| `order a b`                     | `order`     | `elements`                                                        |
| `layout of api direction right` | `direction` | `element`, `direction`                                            |

Notatki, teksty, ramki, legendy i strzałki widoku to lista `decorations`. Każda pozycja ma `kind`, na przykład `note`, i to, czego z tej listy potrzebuje:

| W tekście             | W dekoracji                                                                       |
| --------------------- | --------------------------------------------------------------------------------- |
| Jej nazwa i jej tekst | `name`, `text`                                                                    |
| `right of a`          | `placement`, tutaj `right-of`, oraz `reference`                                   |
| `around a b`          | `around`                                                                          |
| `at 10, 20`           | `at`, punkt                                                                       |
| `size 200, 80`        | `width`, `height`                                                                 |
| `memo -> a`           | `from` i `to`, każde z `id`, oraz `decoration: true`, gdy na końcu jest dekoracja |

## Biblioteki w C++

`LibrarySet` przechowuje biblioteki, które dokument importuje. Ma takie wywołania:

| Wywołanie            | Co zwraca                                                                                                                |
| -------------------- | ------------------------------------------------------------------------------------------------------------------------ |
| `renderer()`         | To, czego rysunek potrzebuje od bibliotek: kształty, rodzaje, rodzaje relacji, motywy i notacje, jako jeden `LibraryArt` |
| `theme_resolver()`   | Same motywy                                                                                                              |
| `notations()`        | Notacje wszystkich bibliotek, do listy wyboru                                                                            |
| `notation_problem()` | Dlaczego nie można narysować `notation` widoku                                                                           |

Dalej prowadzą dwie funkcje rysujące. `notation_art()` daje `LibraryArt` dla jednego widoku, rysowanego w jego notacji. `create_measure(theme, shapes, kinds)` daje rozmiary elementów zgodne z rysunkiem.

`RenderOptions` przyjmuje części `LibraryArt` pod tymi samymi nazwami, takimi jak `shapes` i `kinds`. Nie ma w nim `notations`: notacja trafia do rysunku przez `notation_art()`.

## Jak budowane są biblioteki wbudowane

Folder źródłowy każdej biblioteki to `assets/builtin/<name>/`. Po zmianie wbuduj biblioteki w silnik, do czego potrzebny jest Emscripten:

```bash
npm run build -w @diadraw/wasm
node tools/gen/builtin_libraries.mjs
```

Powstają dwa rodzaje plików, które silnik kompiluje razem z sobą:

| Plik, w `src/library/src/` | Zawartość                                                                          |
| -------------------------- | ---------------------------------------------------------------------------------- |
| `builtin/<name>.inc`       | Jedna zbudowana biblioteka, jej JSON z jedną wartością w wierszu                   |
| `builtin_libraries.inc`    | Lista: wersja i opis każdej biblioteki oraz jej rodzaje z etykietami i kategoriami |

- Zmiany w różnych bibliotekach albo w różnych rodzajach jednej biblioteki łączą się bez konfliktów.
- Silnik czyta bibliotekę wbudowaną dopiero wtedy, gdy dokument lub program po raz pierwszy o nią poprosi.
- Do wymienienia bibliotek albo rodzajów, które proponuje **Add shape**, wystarcza mu sama lista.

### Biblioteki, które zapisuje skrypt

Pięć folderów źródłowych jest generowanych. Zmieniaj skrypt w `tools/gen/`, a nie folder, i uruchom po nim `builtin_libraries.mjs`:

| Skrypt                                                    | Z czego zapisuje folder                                                           |
| --------------------------------------------------------- | --------------------------------------------------------------------------------- |
| `bpmn_library.mjs`, `cmmn_library.mjs`, `dmn_library.mjs` | Z samego skryptu                                                                  |
| `aws_library.mjs`                                         | Z pakietu ikon AWS (`--package`) i `aws_catalog.json`                             |
| `gcp_library.mjs`                                         | Z dwóch plików ZIP z ikonami Google (`--core`, `--category`) i `gcp_catalog.json` |

Dwa kolejne zapisują nazwy, które czyta import, z plików, które trzeba najpierw pobrać:

- `aws_import_names.mjs` czyta bibliotekę standardową PlantUML (`--plantuml`), aws-icons-for-plantuml (`--aws-icons`), motywy Structurizr (`--structurizr`) i `aws_import_names.json`.
- `gcp_import_names.mjs` czyta bibliotekę standardową PlantUML (`--plantuml`), motywy Structurizr (`--structurizr`) i `gcp_import_names.json`.

Trzeci, `drawio_aws_names.mjs`, zapisuje nazwy kształtów AWS z draw.io. Niczego nie pobiera. Uruchamiaj go i `aws_import_names.mjs` po `aws_library.mjs`, bo czytają tę bibliotekę.

### Szablony draw.io

`assets/drawio/` zawiera zestawy kształtów draw.io, tylko do budowania i testów ([Szablony draw.io](../libraries/drawio-stencils.md)). Folder tworzy skrypt z tej wersji draw.io, którą podaje. Pierwsze polecenie też potrzebuje Emscripten:

```bash
npm run build -w @diadraw/wasm
node tools/gen/drawio_stencils.mjs                   # downloads draw.io's files
node tools/gen/drawio_stencils.mjs --from ../drawio  # or reads a copy at that version
```

`diadraw lib build --drawio` tworzy osobne biblioteki, a nie taki folder.
