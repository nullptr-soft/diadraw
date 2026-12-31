# Lexical rules and grammar

## Lines and statements

DiaDraw is line-oriented: where a statement ends is told by lines, never by the words that come
next. A line reads the same whatever is written around it, by hand or by the canvas.

In this section a line is a line of text; elsewhere a relationship is often called a line, as it
is drawn. [Lines and statements](lines.md) explains each rule with examples and the errors it
gives.

| Rule | In short                                                                                                |
| ---- | ------------------------------------------------------------------------------------------------------- |
| 1    | A statement ends with its line                                                                          |
| 2    | A line indented deeper than the line its statement starts on continues that statement                   |
| 3    | A `{` opens a block, whose lines are its own statements                                                 |
| 4    | A line holds one statement                                                                              |
| 5    | A block string is one string                                                                            |
| 6    | A list of names, an end's facts, a step that ends in a name and the name after `on` end with their line |

### 1. A statement ends with its line

A blank line or a line of only comments is not a statement and does not end one.

### 2. A deeper line continues the statement

A line indented deeper than the line its statement starts on continues that statement. Any other
line starts a statement of its own.

```
loan -[uml:associates]-> item "of"
  source multiplicity "0..*" qualifier "copy: Int"
  target navigable
order = uml:class "Order"
  attribute "id: UUID"
```

Tabs and spaces count one column each, so a tab that an editor draws wider than two spaces is
still one column. Indent with one or the other: an error about indentation says when the lines
it compares mix them.

These misplaced lines get an error that says how to put them right:

| Written                                                                                                                     | The error says                             |
| --------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------ |
| A clause of a declaration or a relationship, written under it without being indented, which makes it a statement of its own | To indent it                               |
| A line indented under a statement that does not go on with it                                                               | To write it at the statement's indentation |

### 3. Blocks

A `{` opens a block. The block's lines are its own statements up to the matching `}`, whatever their
indentation.

| The `{` is                     | It                                                                                                                  |
| ------------------------------ | ------------------------------------------------------------------------------------------------------------------- |
| On its statement's line        | Opens the statement's block                                                                                         |
| The start of a line of its own | Continues the statement above, at any indentation. The canvas writes it so when a comment ends the statement's line |

A statement written after a `{` on the same line ends with that line (`model { a = person }`),
unless the next line starts with `{`. A line indented under it is a statement of its own.

Blocks can be nested at most 500 levels deep, the `model` block included. A deeper one is an
error, and what is in it is left out. An edit on the canvas that would nest a block deeper is
refused.

### 4. One statement to a line

A line holds one statement. A second statement on the same line is an error. A look is the one
exception: its entries are `key value` pairs, so several may share a line
(`style tag "x" { fill "#ffffff" dashed true }`).

A look is a `style` or `kind` block, a decoration's `{ … }`, or the entries of a `theme` block. A
theme's `style` rules are statements, one to a line.

### 5. A block string is one string

A block string is written `"""` … `"""`. The lines inside it are not lines of the statement.

### 6. What ends with its line

Inside a statement, these end with their line. A line that continues the statement goes on with
its next clause. [What ends with its line](line-ends.md) has examples, the errors, and what `over`
does with no name on its line.

| What ends with its line    | Which                                                                                  |
| -------------------------- | -------------------------------------------------------------------------------------- |
| A list of names            | The one after `include`, `exclude`, `align`, `order`, `around`, `over` or `in`         |
| An end's facts             | Those after `source` or `target`                                                       |
| A step that ends in a name | `activate`, `deactivate`, `destroy`, `time … at`, `duration … from … to`, `… before …` |
| A name                     | The one after `on`                                                                     |

On its line, every word after `include` or `exclude` is a name, or a `tag "…"` selector, which
[joins the name before it](views-and-scenarios.md#views-and-selectors).

So `include api layout web` lists three elements, when the model has an element `layout`. When
it has none, the error for the unknown name says to start `layout` on a line of its own.

The other lists also end at their own words, on the same line:

| The list of | Ends at                                                                         |
| ----------- | ------------------------------------------------------------------------------- |
| `align`     | `horizontally` or `vertically`                                                  |
| `around`    | `style`, a [removed spelling](keywords.md#removed-spellings) read for its error |
| `in`        | The next clause's word                                                          |

### Formatting

[Format source](../guide/formatting.md), which VS Code calls Format Document, never moves a line
from one statement to another.

| The line                                  | It is indented                                                                   |
| ----------------------------------------- | -------------------------------------------------------------------------------- |
| Continues a statement                     | One step deeper than the statement                                               |
| Continues a statement and starts with `{` | At the statement's indentation                                                   |
| Is a comment on a line of its own         | As the statement of the line below it, or as the block's statements before a `}` |

## Lexical rules

| In the text     | Rule                                                                                                              |
| --------------- | ----------------------------------------------------------------------------------------------------------------- |
| Spaces and tabs | Inside a line they separate words and are otherwise insignificant, but for a `.` before a name                    |
| Line breaks     | They and the indentation at a line's start follow [the line rules](#lines-and-statements)                         |
| Comments        | `// to end of line` and `/* block */`. Both are kept in the syntax tree                                           |
| Identifiers     | `[A-Za-z_][A-Za-z0-9_]*`. Nested elements are referenced with dots: `shop.web`                                    |
| Strings         | Double-quoted, with `\` escapes (`\n` is a line break), on one line. A [block string](#block-strings) spans lines |
| Numbers         | `-?digits(.digits)?`                                                                                              |
| Keywords        | [Contextual](#contextual-keywords): keywords where the grammar expects one, and ordinary names elsewhere          |

A `.` before a name reads it from the top level, wherever it is written: `.db` (see
[References](references-and-diagnostics.md#from-the-top-level)). That is why a space counts there:
`g.db`
is one name and `g .db` two, the second read from the top level.

### Block strings

A **block string** spans lines: it opens with `"""` and ends at the next `"""`, with the same
escapes. Its text can be indented with the statement around it:

| Part of the block string                     | What happens to it   |
| -------------------------------------------- | -------------------- |
| The rest of the line after the opening `"""` | Dropped when blank   |
| The line of the closing `"""`                | Dropped when blank   |
| The indentation the lines of the text share  | Dropped              |
| Blank lines inside                           | Kept, as empty lines |

```
db = container "Orders DB" description """
  Orders and their lines.

  Archived after two years.
"""
```

Block strings work wherever a string does. `diadraw format` prints a `description` that spans
lines as a block string, and every other string with `\n`.

### Contextual keywords

Keywords are contextual: the words [Keywords](keywords.md) lists are keywords where the grammar
expects one, and ordinary names elsewhere (`layout = container "Layout"` is fine).

Removed words are read only to report what to write instead. Among them:

| Removed                                           | Read only to report   |
| ------------------------------------------------- | --------------------- |
| The `port` clause and its `north south east west` | The child to write    |
| `use`                                             | The `import` to write |

A list of names ends with its line, and a line holds one statement. So every word of a list is a
name, but for the word that ends it: `include layout web` lists the elements `layout` and `web`.

The lists are those after `include`, `exclude`, `align`, `order`, `around`, `over` or `in`, and
after `pin` when `first` or `last` ends its line.

The word that ends a list is the axis after `align`, `first` or `last` after `pin`, or a clause
word after `in` or `around`.

An `include` or `exclude` list also takes `*`, `**` and `tag "…"` selectors, and the list of an
`align` or of a `pin … first` or `last` takes `tag "…"` ones.

A word that starts a clause is a clause wherever a statement goes on. This holds for `source`,
`target`, `on`, `in` and an end's facts:

| The line                      | Reads them as                 |
| ----------------------------- | ----------------------------- |
| Continues a declaration       | Clauses, always               |
| Starts a statement of its own | Names, as in `source = queue` |

## Grammar (informal)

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
