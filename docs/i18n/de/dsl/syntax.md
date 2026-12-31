# Lexikalische Regeln und Grammatik

## Zeilen und Anweisungen

DiaDraw liest den Text zeilenweise: Wo eine Anweisung endet, sagen die Zeilen, nie die Wörter, die folgen. Eine Zeile liest sich immer gleich, was auch immer um sie herum steht, von Hand geschrieben oder von der Zeichenfläche.

Hier geht es um Zeilen im Text; Linien heißen die Beziehungen, wie sie die Zeichenfläche zeichnet. [Zeilen und Anweisungen](lines.md) erklärt jede Regel mit Beispielen und den Fehlern, die sie meldet.

| Regel | Kurz gesagt                                                                                                                              |
| ----- | ---------------------------------------------------------------------------------------------------------------------------------------- |
| 1     | Eine Anweisung endet mit ihrer Zeile                                                                                                     |
| 2     | Eine Zeile, die tiefer eingerückt ist als die Zeile, in der ihre Anweisung beginnt, setzt diese Anweisung fort                           |
| 3     | Eine `{` öffnet einen Block, dessen Zeilen eigene Anweisungen sind                                                                       |
| 4     | Eine Zeile enthält eine Anweisung                                                                                                        |
| 5     | Ein Blockstring ist eine einzige Zeichenkette                                                                                            |
| 6     | Eine Liste von Namen, die Fakten eines Linienendes, ein Schritt, der mit einem Namen endet, und der Name nach `on` enden mit ihrer Zeile |

### 1. Eine Anweisung endet mit ihrer Zeile

Eine leere Zeile oder eine Zeile nur mit Kommentaren ist keine Anweisung und beendet auch keine.

### 2. Eine tiefer eingerückte Zeile setzt die Anweisung fort

Eine Zeile, die tiefer eingerückt ist als die Zeile, in der ihre Anweisung beginnt, setzt diese Anweisung fort. Jede andere Zeile beginnt eine eigene Anweisung.

```
loan -[uml:associates]-> item "of"
  source multiplicity "0..*" qualifier "copy: Int"
  target navigable
order = uml:class "Order"
  attribute "id: UUID"
```

Tabulatoren und Leerzeichen zählen je eine Spalte. Ein Tabulator, den ein Editor breiter als zwei Leerzeichen zeichnet, ist also trotzdem nur eine Spalte. Rücke mit dem einen oder dem anderen ein: Ein Fehler zur Einrückung sagt es, wenn die verglichenen Zeilen beides mischen.

Diese Zeilen an der falschen Stelle ergeben einen Fehler, der sagt, wie du sie berichtigst:

| Geschrieben                                                                                                                  | Der Fehler verlangt                               |
| ---------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------- |
| Eine Angabe einer Deklaration oder Beziehung, die ohne Einrückung darunter steht und dadurch zu einer eigenen Anweisung wird | Sie einzurücken                                   |
| Eine Zeile, die unter einer Anweisung eingerückt ist, sie aber nicht fortsetzt                                               | Sie mit der Einrückung der Anweisung zu schreiben |

### 3. Blöcke

Eine `{` öffnet einen Block. Bis zur passenden `}` sind die Zeilen des Blocks eigene Anweisungen, egal wie sie eingerückt sind.

| Die `{` steht                 | Was sie tut                                                                                                                                   |
| ----------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------- |
| In der Zeile ihrer Anweisung  | Öffnet den Block der Anweisung                                                                                                                |
| Am Anfang einer eigenen Zeile | Setzt die Anweisung darüber fort, bei jeder Einrückung. Die Zeichenfläche schreibt sie so, wenn ein Kommentar die Zeile der Anweisung beendet |

Eine Anweisung nach einer `{` in derselben Zeile endet mit dieser Zeile (`model { a = person }`), außer die nächste Zeile beginnt mit `{`. Eine darunter eingerückte Zeile ist eine eigene Anweisung.

Blöcke lassen sich höchstens 500 Ebenen tief verschachteln, der `model`-Block mitgezählt. Ein tieferer ist ein Fehler, und sein Inhalt wird weggelassen. Eine Änderung auf der Zeichenfläche, die einen Block tiefer verschachteln würde, wird abgelehnt.

### 4. Eine Anweisung pro Zeile

Eine Zeile enthält eine Anweisung. Eine zweite Anweisung in derselben Zeile ist ein Fehler. Die einzige Ausnahme ist ein Aussehen: Seine Einträge sind Paare `key value`, mehrere dürfen sich also eine Zeile teilen (`style tag "x" { fill "#ffffff" dashed true }`).

Ein Aussehen ist ein Block `style` oder `kind`, das `{ … }` einer Dekoration oder die Einträge eines `theme`-Blocks. Die `style`-Regeln eines Designs sind Anweisungen, eine pro Zeile.

### 5. Ein Blockstring ist eine einzige Zeichenkette

Ein Blockstring wird als `"""` … `"""` geschrieben. Die Zeilen darin sind keine Zeilen der Anweisung.

### 6. Was mit seiner Zeile endet

Innerhalb einer Anweisung enden diese Teile mit ihrer Zeile. Eine Zeile, die die Anweisung fortsetzt, beginnt ihre nächste Angabe. [Was mit seiner Zeile endet](line-ends.md) zeigt Beispiele, die Fehler und was `over` ohne Namen in seiner Zeile tut.

| Was mit seiner Zeile endet             | Welche                                                                                 |
| -------------------------------------- | -------------------------------------------------------------------------------------- |
| Eine Liste von Namen                   | Die nach `include`, `exclude`, `align`, `order`, `around`, `over` oder `in`            |
| Die Fakten eines Linienendes           | Die nach `source` oder `target`                                                        |
| Ein Schritt, der mit einem Namen endet | `activate`, `deactivate`, `destroy`, `time … at`, `duration … from … to`, `… before …` |
| Ein Name                               | Der nach `on`                                                                          |

Jedes Wort nach `include` oder `exclude` in derselben Zeile ist ein Name oder ein Selektor `tag "…"`, der [sich mit dem Namen davor verbindet](views-and-scenarios.md#ansichten-und-selektoren).

`include api layout web` nennt also drei Elemente, wenn das Modell ein Element `layout` hat. Hat es keines, sagt der Fehler zum unbekannten Namen, dass `layout` in einer eigenen Zeile beginnen soll.

Die anderen Listen enden auch an ihren eigenen Wörtern in derselben Zeile:

| Die Liste nach | Endet bei                                                                                                               |
| -------------- | ----------------------------------------------------------------------------------------------------------------------- |
| `align`        | `horizontally` oder `vertically`                                                                                        |
| `around`       | `style`, einer [entfernten Schreibweise](keywords.md#entfernte-schreibweisen), die nur wegen ihres Fehlers gelesen wird |
| `in`           | Dem Wort der nächsten Angabe                                                                                            |

### Formatieren

[Format source](../guide/formatting.md), in VS Code Format Document, verschiebt nie eine Zeile von einer Anweisung in eine andere.

| Die Zeile                                     | Ihre Einrückung                                                                        |
| --------------------------------------------- | -------------------------------------------------------------------------------------- |
| Setzt eine Anweisung fort                     | Einen Schritt tiefer als die Anweisung                                                 |
| Setzt eine Anweisung fort und beginnt mit `{` | Wie die Anweisung                                                                      |
| Ist ein Kommentar in einer eigenen Zeile      | Wie die Anweisung der Zeile darunter oder vor einer `}` wie die Anweisungen des Blocks |

## Lexikalische Regeln

| Im Text                     | Regel                                                                                                                                                              |
| --------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Leerzeichen und Tabulatoren | Innerhalb einer Zeile trennen sie Wörter und bedeuten sonst nichts, außer vor einem `.`, mit dem ein Name beginnt                                                  |
| Zeilenumbrüche              | Sie und die Einrückung am Zeilenanfang folgen den [Zeilenregeln](#zeilen-und-anweisungen)                                                                          |
| Kommentare                  | `// to end of line` und `/* block */`. Beide bleiben im Syntaxbaum erhalten                                                                                        |
| Bezeichner                  | `[A-Za-z_][A-Za-z0-9_]*`. Verschachtelte Elemente werden mit Punkten angesprochen: `shop.web`                                                                      |
| Zeichenketten               | In doppelten Anführungszeichen, mit `\` als Escape-Zeichen (`\n` ist ein Zeilenumbruch), in einer Zeile. Ein [Blockstring](#blockstrings) geht über mehrere Zeilen |
| Zahlen                      | `-?digits(.digits)?`                                                                                                                                               |
| Schlüsselwörter             | [Kontextabhängig](#kontextabhängige-schlüsselwörter): Schlüsselwörter, wo die Grammatik eines erwartet, und sonst gewöhnliche Namen                                |

Mit einem `.` davor wird ein Name von der obersten Ebene aus gelesen, egal wo er steht: `.db` (siehe [Verweise](references-and-diagnostics.md#von-der-obersten-ebene-aus)). Deshalb zählt dort ein Leerzeichen: `g.db` ist ein Name, und `g .db` sind zwei, von denen der zweite von der obersten Ebene aus gelesen wird.

### Blockstrings

Ein **Blockstring** geht über mehrere Zeilen: Er beginnt mit `"""` und endet beim nächsten `"""`, mit denselben Escapes. Sein Text lässt sich mit der umgebenden Anweisung einrücken:

| Teil des Blockstrings                       | Was damit passiert                |
| ------------------------------------------- | --------------------------------- |
| Der Rest der Zeile nach dem öffnenden `"""` | Entfällt, wenn leer               |
| Die Zeile des schließenden `"""`            | Entfällt, wenn leer               |
| Die gemeinsame Einrückung der Textzeilen    | Entfällt                          |
| Leere Zeilen darin                          | Bleiben als leere Zeilen erhalten |

```
db = container "Orders DB" description """
  Orders and their lines.

  Archived after two years.
"""
```

Blockstrings gehen überall, wo eine Zeichenkette geht. `diadraw format` schreibt eine mehrzeilige `description` als Blockstring und jede andere Zeichenkette mit `\n`.

### Kontextabhängige Schlüsselwörter

Schlüsselwörter hängen vom Kontext ab: Die Wörter aus [Schlüsselwörter](keywords.md) sind welche, wo die Grammatik eines erwartet, und sonst gewöhnliche Namen (`layout = container "Layout"` ist in Ordnung).

Entfernte Wörter werden nur gelesen, um zu melden, was stattdessen zu schreiben ist. Dazu gehören:

| Entfernt                                           | Nur gelesen, um zu melden             |
| -------------------------------------------------- | ------------------------------------- |
| Die Angabe `port` und ihre `north south east west` | Das Kind, das du schreiben sollst     |
| `use`                                              | Den `import`, den du schreiben sollst |

Eine Liste von Namen endet mit ihrer Zeile, und eine Zeile enthält eine Anweisung. Jedes Wort einer Liste ist also ein Name, außer dem Wort, das sie beendet: `include layout web` nennt die Elemente `layout` und `web`.

Gemeint sind die Listen nach `include`, `exclude`, `align`, `order`, `around`, `over` oder `in` und die nach `pin`, wenn `first` oder `last` seine Zeile beendet.

Das Wort, das eine Liste beendet, ist die Achse nach `align`, `first` oder `last` nach `pin` oder das Wort einer Angabe nach `in` oder `around`.

Eine Liste nach `include` oder `exclude` nimmt auch `*`, `**` und die Selektoren `tag "…"` an, und die Liste eines `align` oder eines `pin … first` oder `last` nimmt die Selektoren `tag "…"` an.

Ein Wort, das eine Angabe beginnt, ist überall eine Angabe, wo eine Anweisung fortgesetzt wird. Das gilt für `source`, `target`, `on`, `in` und die Fakten eines Linienendes:

| Die Zeile                     | Liest sie als                  |
| ----------------------------- | ------------------------------ |
| Setzt eine Deklaration fort   | Angaben, immer                 |
| Beginnt eine eigene Anweisung | Namen, wie in `source = queue` |

## Grammatik (informell)

```
Document     := (Use | Import | ThemeDef | Theme | KindDef | StyleBlock | ModelBlock | ViewBlock)*

Import       := "import" String ("as" Name)?       // a library (docs/libraries.md), or a file
                                                   // when String ends in .draw (no "as"), see below
Use          := "use" String ("as" Name)?          // removed: read only for the error that
                                                   // shows the import to write

Theme        := "theme" QName
ThemeDef     := "theme" Name ("extends" QName)? "{" (Name Value | StyleBlock)* "}"   // "node" Name
                                                   // "{" … "}": removed, read for its error
KindDef      := "kind" Name ("=" Kind)? "{" ("shape" QName | Compartment | Name Value)* "}"
Compartment  := "compartment" Name Label? ("{" CompartmentOption* "}")?   // Label is its title
CompartmentOption := "keepEmpty" ("true" | "false") | "placement" "corner"
StyleBlock   := "style" StyleSelector Look
Look         := "{" (Name (String | Number | Ident | QName))* "}"
StyleSelector:= ("*" | "relationship" | Kind | QName) ("tag" String)? | "tag" String   // QName: an element

ModelBlock   := "model" Label? ("description" String)* ModelBody   // the model's title and description
ModelBody    := "{" ModelItem* "}"
ModelItem    := ElementDecl | Relationship | Scenario | Group

ElementDecl  := Name "=" Kind Label? Property* ModelBody?
Kind         := Ident | Alias ":" Ident               // built in, declared, or a library's kind
Relationship := (Name "=")? QName Arrow QName Label? Property*
Arrow        := "->" | "<->" (both ends) | "->>" (async) | "-[" Kind "]->" | "<-[" Kind "]->"
Scenario     := Name "=" "scenario" Label? SeqBody?
Group        := "group" Label ModelBody
Property     := "classifier" String               // repeats, as tag does
              | "shape" QName                      // removed: read only for the error that shows
                                                   // the style block to write
              | "tag" String
              | "description" String
              | "style" String                     // removed, as shape is
              | "prop" String String               // repeatable
              | Name String                        // a line of the compartment Name, which the kind
                                                   // declares (attribute, method, slot …); repeats
              | "on" QName                         // the element this one is attached to
              | "in" QName+                        // the groups this one belongs to; after
                                                   // the facts, as it takes the names after it
              | End                                // on a line: what it says about one end
              | Name (String | QName)              // a fact its library kind declares; see below.
                                                   // Name String is the kind's fact of that
                                                   // name, else its compartment's line, else a
                                                   // fact (see Kind facts)
End          := ("source" | "target") String? EndFact*   // all on the keyword's line
EndFact      := "multiplicity" String | "navigable" | "not" "navigable" | "composite" | "shared"
              | "owned" | "qualifier" String          // qualifier repeats

ViewBlock    := "view" Name ("of" QName)? "{" ViewItem* "}"   // QName: an element or a scenario
ViewItem     := "include" Selector+
              | "exclude" Selector+
              | "layout" Algorithm ("direction" Dir | "spacing" Number)*
              | "layout" "of" QName "direction" Dir    // a container's children, in a layered view
              | "pin" QName (Placement QName | "at" Coord Size?)
              | "pin" Listed+ ("first" | "last")   // the word ends the line
              | "route" Line ("via" Coord+)? ("from" Coord)? ("to" Coord)?
              | "size" QName Coord                 // width, height in this view
              | "rotate" QName Number              // degrees, clockwise
              | "connector" String Line            // the line drawn as connectors labelled so
              | "align" (TagSelector | Listed Listed+) ("horizontally" | "vertically")?  // none: across the flow
              | "order" QName QName+
              | "autonumber"                       // in a scenario's view: number the messages
              | "theme" QName
              | "notation" QName                   // a library's notation, alias:name
              | ("note" | "text") Name? String Anchor? Size? Look?
              | "box" Name? String? ("around" QName+ | "at" Coord Size) Look?
              | "legend" Name? Anchor? Size? Look?  // a key to what the view draws
              | (Name "=")? QName "->" QName Look?  // a line from a decoration
Selector     := "*" | "**" | QName | TagSelector  // an element or a kind
TagSelector  := QName? "tag" String               // a kind and a tag, or a tag
Listed       := QName | TagSelector               // an element, not a kind
Line         := QName | QName Arrow QName ("#" Number)?  // name, or ends
Algorithm    := Name                               // layered (default), tree, grid, radial, force, fixed, sequence
Dir          := "right" | "left" | "down" | "up"
Placement    := "below" | "above" | "left" "of" | "right" "of"
Coord        := Number "," Number
Anchor       := Placement QName | "at" Coord
Size         := "size" Coord                       // width, height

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
