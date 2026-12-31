# Der Code von DiaDraw

Für alle, die DiaDraw ändern oder aus einem eigenen Programm aufrufen. Um Diagramme zu zeichnen, brauchst du nichts von dieser Seite.

Der Code liegt im [Repository von DiaDraw](https://github.com/nullptr-soft/diadraw) unter der [MIT-Lizenz](../../README.md#licensing).

## Wo du anfängst

| Du möchtest                                         | Lies                                                                                                                   |
| --------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------- |
| Diagramme aus einem Programm prüfen oder zeichnen   | Die Pakete für [Python](python.md), [Node.js](../../bindings/node/README.md) und [Rust](../../bindings/rust/README.md) |
| Diagramme in einer Webseite zeichnen                | [Diagramme in Markdown](markdown.md)                                                                                   |
| Verstehen, wie die Teile zusammenpassen             | [Architektur](../architecture.md)                                                                                      |
| Wissen, warum etwas so ist, wie es ist              | [Die Entscheidungen](../decisions/README.md), jede auf einer kurzen Seite                                              |
| Die Sprache ändern                                  | [Die Prinzipien der DSL](../dsl-principles.md)                                                                         |
| Eine Seite dieser Website korrigieren               | Der Link **Seite bearbeiten** am Fuß der Seite                                                                         |
| Google Drive und OneDrive im eigenen Build anbieten | [Google Drive und OneDrive einrichten](../cloud-storage-setup.md)                                                      |
| Eine Version veröffentlichen                        | [Veröffentlichen](../releasing.md)                                                                                     |
| Einen Fehler melden oder etwas vorschlagen          | [Fehler melden und Feedback geben](feedback.md)                                                                        |

## Wie es gebaut ist

Jede App und jedes Paket verwendet einen einzigen Kern, geschrieben in C++. Die Web-App, die Desktop-App und VS Code laden ihn als WebAssembly.

```diadraw example title="Vom Text zum Bild und zurück"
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

| Ordner            | Inhalt                                                                       |
| ----------------- | ---------------------------------------------------------------------------- |
| `src/`            | Der Kern: [wie man ihn baut und testet](../../src/README.md)                 |
| `src/apps/`       | Die Web-App, die Desktop-App, die VS-Code-Erweiterung und die Confluence-App |
| `bindings/`       | Die Pakete für Python, Node.js und Rust                                      |
| `assets/builtin/` | Die Quellen der eingebauten Bibliotheken                                     |
| `corpus/`         | Diagramme, die die Tests lesen                                               |
| `docs/`           | Der Text dieser Seiten                                                       |
| `site/`           | [Die Website](../../site/README.md)                                          |

Den ganzen Überblick gibt [die README des Repositorys](../../README.md#repository-map).

## Bauen und testen

Du brauchst CMake ab 3.25, Ninja, einen C++20-Compiler und Node ab 20; die Website braucht Node ab 22.23.4. Die Befehle mit einem Stern brauchen außerdem [Emscripten](../../src/README.md#build), um den Kern als WebAssembly zu bauen.

| Ziel                                                         | Führe aus                                                   |
| ------------------------------------------------------------ | ----------------------------------------------------------- |
| Den Kern und die Befehlszeile bauen und ihre Tests ausführen | `cmake --workflow --preset core`                            |
| Installieren, was der JavaScript-Code braucht                | `npm ci`                                                    |
| Bauen, was die Diagramme der Website zeichnet                | `npx turbo run build --filter=@diadraw/markdown` ★          |
| Die Web-App laufen lassen, während du sie änderst            | `npm run dev:web` ★                                         |
| Die Website laufen lassen, während du sie änderst            | `npm ci --prefix site`, einmal, und dann `npm run dev:site` |
| Format und Regeln prüfen                                     | `npm run check`                                             |
| Den JavaScript-Code testen                                   | `npm test` ★                                                |

## Wie der Text gelesen wird

| Teil                                     | Wirkung                                                                                                                                |
| ---------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------- |
| [`diadraw.grammar`](../diadraw.grammar)  | Beschreibt die Grammatik in Lezer-Notation, als Referenz. Nichts kompiliert sie                                                        |
| Der Parser, `src/dsl/src/syntax.cpp`     | Ist von Hand geschrieben und liest nach einem Fehler weiter. Er baut den Baum, den die Grammatik beschreibt, mit denselben Knotennamen |
| `parse(source)`, `src/dsl/src/lower.cpp` | Macht aus dem Baum das Modell. Gibt auch die Fehler und Warnungen zurück und wo jedes Ding im Text steht                               |
| `print(model)`                           | Schreibt das Modell als Text. Jede Datei des Korpus ergibt beim erneuten Lesen dasselbe                                                |

Offene Arbeit an der Sprache steht in der [Aufgabenliste](../backlog.md#dsl).

## Namen im Modell

`parse` gibt einem Programm das Dokument als Modell, ein Objekt, das sich auch als JSON schreiben lässt. [`src/wasm/src/types.ts`](../../src/wasm/src/types.ts) beschreibt jeden Teil davon. Die meisten Namen sind die Wörter der Sprache. Die wichtigsten, die es nicht sind:

| Im Text                                                            | Im Modell                                                                                    |
| ------------------------------------------------------------------ | -------------------------------------------------------------------------------------------- |
| Die Beschriftung eines Elements, einer Gruppe oder eines Szenarios | `name`                                                                                       |
| `classifier`, `tag`                                                | `classifiers` und `tags`, zwei Listen                                                        |
| `model "Shop"`                                                     | `title`                                                                                      |
| `attribute "x"` unter einem Element                                | `compartments`, jedes mit einem `name` und seinen `lines`                                    |
| `scenario`, `theme … extends`, `kind`, `style`                     | `scenarios`, `themes`, `kinds` und `styles`, Listen des Modells                              |
| `extends` eines Designs, die Art, auf der ein `kind` aufbaut       | `extends` und `base`                                                                         |
| `view v of shop`, von einem Element                                | `scope` der Ansicht                                                                          |
| `view v of login`, von einem Szenario                              | `scenario` der Ansicht                                                                       |
| `include container tag "x"`, `align tag "db"`                      | `kind:container tag:x` im `include` der Ansicht und `tag:db` in den `elements` des Hinweises |
| `prop "k" "v"`                                                     | `properties`                                                                                 |
| `group "Build" { … }`                                              | `groups` des Modells und `group` jedes Elements direkt darin                                 |
| `a <-> b`                                                          | `bidirectional` der Beziehung                                                                |
| `on` einer Linie mit Namen                                         | `onRelationship` des Elements                                                                |
| `style container tag "x" { … }`                                    | `target` (`elements` oder `relationships`), `kind`, `tag` und `style`                        |
| `import "uml"`, eine Bibliothek                                    | `libraries` des Modells                                                                      |

Die Layouthinweise einer Ansicht sind die Liste `hints`. Jeder hat ein `kind`:

| Im Text                         | `kind`      | Was er sonst enthält                                                  |
| ------------------------------- | ----------- | --------------------------------------------------------------------- |
| `pin a below b`                 | `pin`       | `element`, `placement`, `reference`                                   |
| `pin a b first`                 | `pinEnd`    | `elements` und `end`: `first` oder `last`                             |
| `pin a at 10, 20 size 120, 60`  | `pinAt`     | `element`, `x`, `y` und, wenn er eine Größe hat, `width` und `height` |
| `route a -> b via 1, 2`         | `route`     | `relationship`, `points`, `exit`, `entry`                             |
| `size a 200, 80`                | `size`      | `element`, `width`, `height`                                          |
| `rotate a 30`                   | `rotate`    | `element`, `degrees`                                                  |
| `connector "A" a -> b`          | `connector` | `relationship`, `label`                                               |
| `align a b`                     | `align`     | `elements` und `axis`: `across`, `horizontal` oder `vertical`         |
| `order a b`                     | `order`     | `elements`                                                            |
| `layout of api direction right` | `direction` | `element`, `direction`                                                |

Die Notizen, Texte, Rahmen, Legenden und Pfeile einer Ansicht sind die Liste `decorations`. Jeder Eintrag hat ein `kind`, etwa `note`, und davon das, was er braucht:

| Im Text               | In der Dekoration                                                                                |
| --------------------- | ------------------------------------------------------------------------------------------------ |
| Ihr Name und ihr Text | `name`, `text`                                                                                   |
| `right of a`          | `placement`, hier `right-of`, und `reference`                                                    |
| `around a b`          | `around`                                                                                         |
| `at 10, 20`           | `at`, ein Punkt                                                                                  |
| `size 200, 80`        | `width`, `height`                                                                                |
| `memo -> a`           | `from` und `to`, jedes mit einer `id`, und `decoration: true`, wenn das Ende eine Dekoration ist |

## Bibliotheken in C++

`LibrarySet` enthält die Bibliotheken, die ein Dokument importiert. Das sind seine Aufrufe:

| Aufruf               | Was er liefert                                                                                                                     |
| -------------------- | ---------------------------------------------------------------------------------------------------------------------------------- |
| `renderer()`         | Was eine Zeichnung von den Bibliotheken braucht: ihre Formen, Arten, Beziehungsarten, Designs und Notationen, als ein `LibraryArt` |
| `theme_resolver()`   | Nur die Designs                                                                                                                    |
| `notations()`        | Die Notationen aller Bibliotheken, für eine Auswahlliste                                                                           |
| `notation_problem()` | Warum die `notation` einer Ansicht nicht gezeichnet werden kann                                                                    |

Zwei Funktionen des Renderers führen das weiter. `notation_art()` gibt das `LibraryArt` für eine Ansicht, gezeichnet in ihrer Notation. `create_measure(theme, shapes, kinds)` gibt Größen von Elementen, die zur Zeichnung passen.

`RenderOptions` nimmt die Teile eines `LibraryArt` unter denselben Namen, etwa `shapes` und `kinds`. Es hat kein `notations`: Eine Notation kommt über `notation_art()` in die Zeichnung.

## Wie die eingebauten Bibliotheken gebaut werden

Der Quellordner jeder Bibliothek ist `assets/builtin/<name>/`. Baue die Bibliotheken nach einer Änderung in den Kern ein; dafür ist Emscripten nötig:

```bash
npm run build -w @diadraw/wasm
node tools/gen/builtin_libraries.mjs
```

Dabei entstehen zwei Sorten von Dateien, die der Kern mitkompiliert:

| Datei, in `src/library/src/` | Inhalt                                                                                                |
| ---------------------------- | ----------------------------------------------------------------------------------------------------- |
| `builtin/<name>.inc`         | Eine gebaute Bibliothek, ihr JSON mit einem Wert pro Zeile                                            |
| `builtin_libraries.inc`      | Die Liste: Version und Beschreibung jeder Bibliothek und ihre Arten mit Beschriftungen und Kategorien |

- Änderungen an verschiedenen Bibliotheken oder an verschiedenen Arten einer Bibliothek lassen sich ohne Konflikte zusammenführen.
- Der Kern liest eine eingebaute Bibliothek erst, wenn ein Dokument oder ein Programm zum ersten Mal danach fragt.
- Um die Bibliotheken oder die Arten aufzulisten, die **Add shape** anbietet, liest er nur die Liste.

### Bibliotheken, die ein Skript schreibt

Fünf Quellordner werden erzeugt. Ändere das Skript in `tools/gen/`, nicht den Ordner, und führe danach `builtin_libraries.mjs` aus:

| Skript                                                    | Woraus es den Ordner schreibt                                                             |
| --------------------------------------------------------- | ----------------------------------------------------------------------------------------- |
| `bpmn_library.mjs`, `cmmn_library.mjs`, `dmn_library.mjs` | Dem Skript selbst                                                                         |
| `aws_library.mjs`                                         | Dem Symbolpaket von AWS (`--package`) und `aws_catalog.json`                              |
| `gcp_library.mjs`                                         | Den zwei ZIP-Dateien mit Googles Symbolen (`--core`, `--category`) und `gcp_catalog.json` |

Zwei weitere schreiben die Namen, die die Importe lesen, aus Dateien, die du vorher herunterlädst:

- `aws_import_names.mjs` liest die Standardbibliothek von PlantUML (`--plantuml`), aws-icons-for-plantuml (`--aws-icons`), die Designs von Structurizr (`--structurizr`) und `aws_import_names.json`.
- `gcp_import_names.mjs` liest die Standardbibliothek von PlantUML (`--plantuml`), die Designs von Structurizr (`--structurizr`) und `gcp_import_names.json`.

Ein drittes, `drawio_aws_names.mjs`, schreibt die Namen der AWS-Formen von draw.io. Es lädt nichts herunter. Führe es und `aws_import_names.mjs` nach `aws_library.mjs` aus, denn sie lesen diese Bibliothek.

### Die Schablonen von draw.io

`assets/drawio/` enthält die Formensätze von draw.io, nur zum Bauen und Testen ([draw.io-Schablonen](../libraries/drawio-stencils.md)). Ein Skript erstellt den Ordner aus der draw.io-Version, die es nennt. Auch der erste Befehl braucht Emscripten:

```bash
npm run build -w @diadraw/wasm
node tools/gen/drawio_stencils.mjs                   # downloads draw.io's files
node tools/gen/drawio_stencils.mjs --from ../drawio  # or reads a copy at that version
```

`diadraw lib build --drawio` erstellt einzelne Bibliotheken, keinen solchen Ordner.
