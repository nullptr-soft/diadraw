# Schlüsselwörter

Jedes Wort, dem die DSL eine Bedeutung gibt, was es bewirkt und das Kapitel, das es erklärt. Der Rest eines Dokuments sind Namen: die IDs, die du wählst, und die Namen, die die DSL und ihre Bibliotheken festlegen, etwa Arten (`container`, `port`, `uml:class`), Layoutalgorithmen, Stilschlüssel und ihre Werte sowie Designs. Dazu kommen Zeichenketten in Anführungszeichen und Zahlen.

Schlüsselwörter hängen vom Kontext ab: Ein Wort ist dort ein Schlüsselwort, wo die Grammatik eines erwartet, und sonst ein gewöhnlicher Name. `layout = container "Layout"` ist also in Ordnung (siehe [Kontextabhängige Schlüsselwörter](syntax.md#kontextabhängige-schlüsselwörter)).

In einer Liste von Namen ist jedes Wort ein Name, außer dem Wort, das die Liste beendet, und außer `tag` dort, wo die Liste Elemente auswählt (`include`, `exclude`, `align` und `pin … first` oder `last`): siehe [Was mit seiner Zeile endet](line-ends.md).

## Anweisungen auf oberster Ebene

Jedes dieser Wörter beginnt eine Anweisung auf oberster Ebene, sofern seine Tabellenzeile nicht sagt, wo es steht.

| Schlüsselwort | Wirkung                                                                                                                                                                                                            |
| ------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `import`      | bringt [eine Bibliothek](library-element-kinds.md) (`import "uml"`) oder [eine andere `.draw`-Datei](models-in-several-files.md) (`import "people.draw"`) herein                                                   |
| `as`          | in `import`: der [Alias, mit dem die Arten einer Bibliothek geschrieben werden](library-element-kinds.md) (`import "flowchart" as fc`, dann `fc:decision`)                                                         |
| `model`       | der Block, der Elemente, Linien, Gruppen und Szenarien deklariert; kann einen Titel und eine `description` haben ([Semantik](semantics.md))                                                                        |
| `view`        | [ein Bild des Modells](views-and-scenarios.md#ansichten-und-selektoren): was es enthält, sein Layout und seine Hinweise                                                                                            |
| `style`       | [ein Block von Schlüsseln für das Aussehen](styles-and-themes.md) der Elemente oder Linien, die sein Selektor auswählt; auch im Block eines Designs                                                                |
| `theme`       | wählt ein Design (`theme dark`), auf oberster Ebene oder in einer Ansicht, oder deklariert mit einem Block [ein eigenes Design](your-own-themes.md)                                                                |
| `extends`     | in einer `theme`-Deklaration: [das Design, von dem ein deklariertes Design ausgeht](your-own-themes.md#was-es-erweitert) (`theme brand extends dark { … }`)                                                        |
| `kind`        | deklariert [eine eigene Elementart](your-own-kinds.md), mit oder ohne Grundlage (`kind phase = process { … }`)                                                                                                     |
| `compartment` | in einem `kind`-Block: deklariert [einen Abschnitt](compartments-and-ends.md#abschnitte-deiner-eigenen-arten), den die Elemente der Art zeichnen, mit Titel und Optionen; sein Name wird zum Wort für seine Zeilen |

## Im Modell

Jedes dieser Wörter ist eine Angabe nach einer Deklaration, sofern seine Tabellenzeile nicht sagt, wo es steht.

| Schlüsselwort | Wirkung                                                                                                                                                                                    |
| ------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `classifier`  | [eine kurze Zeile neben der Beschriftung](README.md#klassifikatoren): was das Element ist oder womit es gebaut ist; wiederholbar                                                           |
| `tag`         | ein freies Etikett, das [Stilregeln](styles-and-themes.md) und [Selektoren](views-and-scenarios.md#ansichten-und-selektoren) auswählen; wiederholbar; auch in einem Selektor               |
| `description` | längerer Text über das Element oder das Modell; auch nach `model`. Die `description` einer Linie wird ignoriert, mit einer Warnung ([Semantik](semantics.md))                              |
| `prop`        | [eine Eigenschaft](libraries-and-facts.md), Name und Wert in Anführungszeichen (`prop "owner" "team-a"`); wiederholbar                                                                     |
| `group`       | im Modell: [eine benannte Gruppe von Elementen](containers.md#elternelement-kind-und-zugehörigkeit) (`group "Build" { … }`); in einem Szenario [ein einfacher Rahmen](scenarios.md#rahmen) |
| `in`          | [die Gruppen, zu denen ein Element oder eine Linie gehört](belonging-to-groups.md), neben seinem übergeordneten Element (`in build test`)                                                  |
| `on`          | [das Element oder die Linie, an die dieses Element angehängt ist](attached-elements.md#on) (ein angeheftetes Ereignis an seiner Aufgabe)                                                   |
| `scenario`    | nach `name =`: deklariert [ein Szenario](scenarios.md), die Schritte, die eine Sequenzansicht zeichnet (`login = scenario "Log in" { … }`)                                                 |

Die [Abschnittszeilen](compartments-and-ends.md) eines Elements werden mit dem Namen des Abschnitts geschrieben (`attribute`, `method`, `slot`, …), die [Fakten](kind-facts.md) einer Bibliotheksart mit dem Namen des Fakts. Das sind Wörter der Art, nicht der DSL.

[`port`](ports-and-groups.md) ist eine Art (`http = port` in seinem Besitzer), kein Schlüsselwort, und `north`, `south`, `east` und `west` sind Werte des Stilschlüssels `side`.

### Schlüsselwörter für Linienenden

Sie folgen auf `source` oder `target`, in der Zeile dieses Wortes, also in der Zeile mit der Deklaration der Linie oder in einer Zeile darunter. [Die Enden einer Beziehung](relationship-ends.md) erklärt sie alle.

| Schlüsselwort  | Was es über dieses Ende sagt                                                               |
| -------------- | ------------------------------------------------------------------------------------------ |
| `source`       | beginnt die Fakten über das erste Ende der Linie und dessen Rollennamen                    |
| `target`       | dasselbe für das zweite Ende                                                               |
| `multiplicity` | wie viele, in Anführungszeichen (`multiplicity "0..*"`)                                    |
| `navigable`    | das andere Ende erreicht dieses (eine offene Pfeilspitze)                                  |
| `not`          | vor `navigable`: Es erreicht dieses nicht (ein Kreuz)                                      |
| `composite`    | dieses Ende ist das Ganze und besitzt die Teile (eine gefüllte Raute)                      |
| `shared`       | dieses Ende enthält das andere, das für sich allein besteht (eine leere Raute)             |
| `owned`        | das Ende gehört dem Element am anderen Ende (ein Punkt)                                    |
| `qualifier`    | ein Schlüssel in Anführungszeichen, der das Element am anderen Ende auswählt; wiederholbar |

`relationship` steht in einem Stilselektor für jede Linie (`style relationship { … }`), und die [Linienarten](relationship-kinds.md) einer Bibliothek werden zwischen `-[` und `]->` geschrieben (`a -[uml:realizes]-> b`).

## Anweisungen einer Ansicht

Jedes dieser Wörter beginnt eine Anweisung im Block einer Ansicht, sofern seine Tabellenzeile nicht sagt, worauf es folgt. Die [Semantik](semantics.md) erklärt das Layout und die Hinweise, also die Tabellenzeilen von `layout` bis `order`.

| Schlüsselwort | Wirkung                                                                                                                                                                                                         |
| ------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `of`          | nach `view`: [das Element oder Szenario, auf das die Ansicht begrenzt ist](views-and-scenarios.md#ansichten-und-selektoren); in `layout of`, `left of`, `right of`                                              |
| `include`     | [die Elemente, die gezeichnet werden](views-and-scenarios.md#ansichten-und-selektoren): Namen, `*`, `**` oder eine Art und `tag`                                                                                |
| `exclude`     | [die Elemente, die weggelassen werden](views-and-scenarios.md#was-exclude-entfernt), auf dieselbe Weise ausgewählt                                                                                              |
| `layout`      | der Algorithmus: `layered` (Standard), `tree`, `grid`, `radial`, `force`, `fixed` oder `sequence`                                                                                                               |
| `direction`   | nach `layout` oder `layout of`: in welche Richtung es läuft, `right`, `left`, `down` oder `up`                                                                                                                  |
| `spacing`     | nach `layout`: der Abstand zwischen den Kästen                                                                                                                                                                  |
| `pin`         | setzt ein Element neben ein anderes (`pin a below b`), an einen Punkt (`pin a at 10, 20`) oder in die erste oder letzte Ebene (`pin a b first`, `pin tag "db" last`); siehe auch [Freie Diagramme](freeform.md) |
| `at`          | nach `pin`, `box` oder einer Dekoration: eine Position, `x, y`; auch `time … at` in einem Szenario                                                                                                              |
| `size`        | Breite und Höhe eines Elements in dieser Ansicht (`size a 200, 80`); in der Zeile eines Pins oder einer Dekoration deren eigene                                                                                 |
| `rotate`      | dreht ein Element, in Grad im Uhrzeigersinn                                                                                                                                                                     |
| `route`       | die Knicke einer Linie (`via`) und wo sie ihre Kästen verlässt und erreicht (`from`, `to`); siehe auch [Routen](routes.md)                                                                                      |
| `via`         | nach `route`: die Knicke                                                                                                                                                                                        |
| `from`, `to`  | nach `route`: wo die Linie ihre Kästen verlässt und erreicht; auch `duration … from … to` in einem Szenario                                                                                                     |
| `align`       | setzt Elemente, oder was `tag "db"` auswählt, in eine Ebene quer zum Fluss (ohne Achse) oder auf eine Linie, `horizontally` oder `vertically`                                                                   |
| `order`       | die Reihenfolge der Elemente in einer Reihe oder Ebene; in einer Sequenzansicht die der Lebenslinien                                                                                                            |
| `connector`   | zeichnet eine Linie als [ein Paar beschrifteter Konnektoren](connectors.md) oder an einem Ende mit einem Konnektor zu einer anderen Seite                                                                       |
| `notation`    | zeichnet die Ansicht in [der Notation einer Bibliothek](notations.md) (`notation er:chen`)                                                                                                                      |
| `autonumber`  | in der Ansicht eines Szenarios: [nummeriert die Nachrichten](scenarios.md#die-nachrichten-nummerieren)                                                                                                          |
| `note`        | [eine Notiz in der Ansicht](decorations-and-connectors.md), neben einem Element oder an einem Punkt; in einem Szenario eine Notiz über Lebenslinien                                                             |
| `text`        | [freier Text](decorations-and-connectors.md) in der Ansicht                                                                                                                                                     |
| `box`         | [ein mit `around` um Elemente gezeichneter Rahmen](decorations-and-connectors.md) oder einer an einem Punkt                                                                                                     |
| `around`      | nach `box`: [die Elemente, die er umrahmt](decorations-and-connectors.md)                                                                                                                                       |
| `legend`      | [eine Legende zu dem, was die Ansicht zeichnet](decorations-and-connectors.md#legende)                                                                                                                          |

Wörter für Platz und Richtung, nach `pin`, einer Dekoration oder `direction`:

| Schlüsselwort                | Bedeutung                                                                                  |
| ---------------------------- | ------------------------------------------------------------------------------------------ |
| `below`, `above`             | unter oder über dem Element, das danach genannt wird                                       |
| `left`, `right`              | mit `of` daneben (`left of b`); nach `direction` die Richtung, in die das Layout läuft     |
| `up`, `down`                 | nach `direction`: die Richtung, in die das Layout läuft                                    |
| `horizontally`, `vertically` | nach `align`: die Achse                                                                    |
| `first`, `last`              | am Ende der Zeile eines `pin`: die erste oder die letzte Ebene, in einer `layered`-Ansicht |

In einem Selektor steht `*` für jedes Element im Umfang, und `**` ergänzt den Umriss des Elements, auf das die Ansicht begrenzt ist, und [seine Nachbarn](views-and-scenarios.md#der-umfang-und-seine-nachbarn).

## In einem Szenario

Jeder Schritt steht in einer eigenen Zeile im Block des Szenarios. [Szenarien](scenarios.md) beschreibt sie alle.

| Schlüsselwort                                                                                                     | Wirkung                                                                                                   |
| ----------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------- |
| `activate`, `deactivate`                                                                                          | beginnt oder beendet den Aktivierungsbalken eines Teilnehmers                                             |
| `new`                                                                                                             | nach dem Pfeil einer Nachricht: Die Nachricht erzeugt ihr Ziel                                            |
| `destroy`                                                                                                         | beendet die Lebenslinie eines Teilnehmers mit einem Kreuz                                                 |
| `lost`, `found`                                                                                                   | das Ende einer Nachricht, das außerhalb des Diagramms liegt (eine verlorene oder gefundene Nachricht)     |
| `note … over`, `note … left of`, `right of`                                                                       | eine Notiz über Lebenslinien oder neben einer                                                             |
| `over`                                                                                                            | nach einer Notiz, `ref`, `continuation`, `invariant` oder `coregion`: die Lebenslinien, die sie überdeckt |
| `divider`                                                                                                         | eine waagerechte Linie quer durch das Diagramm, mit optionaler Beschriftung                               |
| `delay`                                                                                                           | eine Lücke, die zeigt, dass Zeit vergeht                                                                  |
| `ref`                                                                                                             | ein Rahmen, der auf eine andere Interaktion verweist                                                      |
| `continuation`                                                                                                    | eine Fortsetzung über Lebenslinien                                                                        |
| `invariant`                                                                                                       | eine Zustandsinvariante auf einer Lebenslinie                                                             |
| `coregion`                                                                                                        | Nachrichten auf einer Lebenslinie, die in beliebiger Reihenfolge kommen können                            |
| `time … at`                                                                                                       | eine Zeitbedingung an einer Nachricht                                                                     |
| `duration … from … to`                                                                                            | eine Dauerbedingung zwischen zwei Nachrichten                                                             |
| `before`                                                                                                          | eine Nachricht kommt vor einer anderen (`m1 before m2`)                                                   |
| `alt`, `opt`, `loop`, `par`, `critical`, `break`, `group`, `seq`, `strict`, `neg`, `assert`, `ignore`, `consider` | kombinierte Fragmente (Rahmen) um Schritte                                                                |
| `else`                                                                                                            | der nächste Teil eines Rahmens (`alt`, `par`, …)                                                          |

Eine Nachricht darf nicht wie ein Wort heißen, das einen Schritt beginnt.

## Entfernte Schreibweisen

Diese entfernten Schlüsselwörter und Angaben werden nur für die Fehlermeldung gelesen, die zeigt, was du stattdessen schreibst. Andere alte Schreibweisen wie `note over a b "text"` haben eigene Fehlermeldungen, die in den Kapiteln stehen. Alte Eigenschaftsschlüssel stehen unter [Entfernte Eigenschaftsschlüssel](removed-property-keys.md).

| Entfernt                                                                                                     | Schreibe stattdessen                                                                                                                                                             |
| ------------------------------------------------------------------------------------------------------------ | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `use "uml" as u`                                                                                             | [`import "uml" as u`](library-element-kinds.md)                                                                                                                                  |
| `shape …` oder `style "…"` in einer Deklaration, `style "…"` in einer Dekoration oder im Pfeil einer Ansicht | einen [`style`-Block](styles-and-themes.md), der das Element, die Linie oder die Dekoration oder deren Tag nennt; `shape` bleibt ein Schlüssel eines `kind` und eines Stilblocks |
| `node phase { … }` in einem Design                                                                           | `style phase { … }` im [Block des Designs](your-own-themes.md#entfernte-schreibweisen) (`node default` wird zu `style *`)                                                        |
| `edge`, `edgeText` in einem Design                                                                           | [`style relationship { stroke … }`](your-own-themes.md#entfernte-schreibweisen) und dessen `fontColor`                                                                           |
| `port http north` in einem Element                                                                           | [`http = port`](ports-and-groups.md#die-entfernte-angabe) darin und `style a.http { side north }`                                                                                |

## Werte

`true` und `false` sind die Werte eines Stilschlüssels oder Fakts, der an oder aus ist (`style * { kindText false }`). Die anderen Werte (Farben, Zahlen, Namen von Formen und Layouts) stehen bei den Schlüsseln, zu denen sie gehören, in [Stile und Designs](styles-and-themes.md).
