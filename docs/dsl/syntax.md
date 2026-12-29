# Lexical rules and grammar

## Lines and statements

DiaDraw is line-oriented: where a statement ends is told by lines, never by the words that come
next, so a line reads the same whatever is written around it, by hand or by the canvas. (In this
section a line is a line of text; elsewhere a relationship is often called a line, as it is
drawn.) [Lines and statements](lines.md) explains each rule with examples and the errors it
gives.

1. A statement ends with its line. A blank line or a line of only comments is not a statement
   and does not end one.
2. A line indented deeper than the line its statement starts on continues that statement. Any
   other line starts a statement of its own. Tabs and spaces count one column each, so a tab
   that an editor draws wider than two spaces is still one column: indent with one or the other,
   and an error about indentation says when the lines it compares mix them.

   ```
   loan -[uml:associates]-> item "of"
     source multiplicity "0..*" qualifier "copy: Int"
     target navigable
   order = uml:class "Order"
     attribute "id: UUID"
   ```

3. A `{` opens a block, whose lines are its own statements up to the matching `}`, whatever
   their indentation. The `{` goes on its statement's line, or starts a line of its own, which
   continues the statement above at any indentation (as the canvas writes it when a comment ends
   the statement's line). A statement written after a `{` on the same line ends with that line
   (`model { a = person }`), unless the next line starts with `{`; a line indented under it is a
   statement of its own. Blocks can be nested at most 500 levels deep, the `model` block included;
   a deeper one is an error, and what is in it is left out. An edit on the canvas that would nest
   a block deeper is refused.
4. A line holds one statement: a second one on the same line is an error. A look (a `style` or
   `kind` block, a decoration's `{ … }`, or the entries of a `theme` block) is the one exception:
   its entries are `key value` pairs, so several may share a line
   (`style tag "x" { fill "#ffffff" dashed true }`). A theme's `style` rules are statements, one
   to a line.
5. A block string (`"""` … `"""`) is one string, so the lines inside it are not lines of the
   statement.
6. Inside a statement, a list of names (after `include`, `exclude`, `align`, `order`, `around`,
   `over` or `in`), an end's facts after `source` or `target`, and a step that ends in a name
   (`activate`, `deactivate`, `destroy`, `time … at`, `duration … from … to`, `… before …`)
   end with their line: a line that continues the statement goes on with its next clause. On its
   line, every word after `include` or `exclude` is a name (or a `tag "…"` selector, which
   [joins the name before it](views-and-scenarios.md#views-and-selectors)), so
   `include api layout web` lists three elements, and a name there that is a view keyword gets
   an error that says to start it on a line of its own. The other lists also end at their own
   words, on the same line: `align`'s at `horizontally` or `vertically`, `around`'s at `style`,
   and `in`'s at the next clause's word.

`format` indents a line that continues a statement one step deeper than the statement (a line
that starts with `{` at the statement's indentation), and never moves a line from one statement
to another. A comment on a line of its own is indented as the statement of the line below it,
or as the block's statements before a `}`. A clause written under a statement without being
indented is a statement of its own, and its error says to indent it; a line indented under a
statement that does not go on with it is an error that says to write it at the statement's
indentation.

## Lexical rules

- Spaces and tabs inside a line separate words and are otherwise insignificant, but for a `.`
  before a name: `g.db` is one name and `g .db` two (the second read from the top level). Line
  breaks and the indentation at a line's start follow [the line rules](#lines-and-statements).
- Comments: `// to end of line` and `/* block */`. Both are kept in the syntax tree.
- Identifiers: `[A-Za-z_][A-Za-z0-9_]*`. Nested elements are referenced with dots: `shop.web`.
  A `.` before a name reads it from the top level, wherever it is written: `.db` (see
  [References](references-and-diagnostics.md#references)).
- Strings: double-quoted, with `\` escapes (`\n` is a line break), on one line. A **block
  string** spans lines: it opens with `"""` and ends at the next `"""`, with the same escapes.
  The rest of the line after the opening `"""` and the line of the closing one are dropped when
  they are blank, and so is the indentation the other lines share, so the text can be indented
  with the statement around it. Blank lines inside are kept, as empty lines:

  ```
  db = container "Orders DB" description """
    Orders and their lines.

    Archived after two years.
  """
  ```

  Block strings work wherever a string does. `format` prints a `description` that spans lines
  as a block string, and every other string with `\n`.

- Numbers: `-?digits(.digits)?`.
- Keywords are contextual: `import as model view of group classifier shape tag
description style prop include exclude layout direction spacing right left down up pin below
above at size rotate route via from to align horizontally vertically order scenario activate
deactivate note over divider delay ref autonumber alt opt loop par critical break else theme notation relationship extends node
kind text box around compartment multiplicity on source target navigable not composite shared owned
qualifier in new lost found destroy coregion continuation invariant time duration before seq
strict neg assert ignore consider connector legend` are
  keywords where the grammar expects one, and ordinary names elsewhere
  (`layout = container "Layout"` is fine). The old `port`
  clause and its `north south east west` are read only to report the child to write, and the old
  `use` only to report the `import` to write. A list of
  names (after `include`, `exclude`, `align`, `order`, `around`, `over` or `in`) ends with its line, and a line
  holds one statement, so every word of a list is a name: `include layout web` lists the elements
  `layout` and `web`. A word that starts a clause is a clause wherever a statement goes on: on
  a line that continues a declaration, `source`, `target`, `on`, `in` and an end's facts are
  always clauses; a line that starts a statement of its own reads them as names (`source = queue`).

## Grammar (informal)

```
Document     := (Use | Import | ThemeDef | Theme | KindDef | StyleBlock | ModelBlock | ViewBlock)*

Import       := "import" String ("as" Name)?       // a library (docs/libraries.md), or a file
                                                   // when String ends in .draw (no "as"), see below
Use          := "use" String ("as" Name)?          // removed: read only for the error that
                                                   // shows the import to write

Theme        := "theme" QName
ThemeDef     := "theme" Name ("extends" QName)? "{" (Name Value | "node" Name "{" (Name Value)* "}")* "}"
KindDef      := "kind" Name ("=" Kind)? "{" ("shape" QName | "compartment" Name | Name Value)* "}"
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
              | "shape" QName                      // a base shape, or alias:shape from a library
              | "tag" String
              | "description" String
              | "style" String                     // "key=value;key=value"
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
              | ("note" | "text") Name? String Anchor? Look?
              | "box" Name? String? ("around" QName+ | "at" Coord "size" Coord) Look?
              | "legend" Name? Anchor? Look?        // a key to what the view draws
              | (Name "=")? QName "->" QName Look?  // a line from a decoration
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
