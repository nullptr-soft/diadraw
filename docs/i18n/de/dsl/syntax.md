# Lexikalische Regeln und Grammatik

## Lexikalische Regeln

- Leerraum ist nicht bedeutungstragend; Anweisungen benötigen keine Trennzeichen.
- Kommentare: `// to end of line` und `/* block */`. Beide bleiben im Syntaxbaum erhalten.
- Bezeichner: `[A-Za-z_][A-Za-z0-9_]*`. Verschachtelte Elemente werden mit Punkten angesprochen: `shop.web`.
- Zeichenketten: einzeilig, in doppelten Anführungszeichen, mit `\` als Escape-Zeichen (`\n` ist ein Zeilenumbruch). Ein **Blockstring** erstreckt sich über mehrere Zeilen: Er beginnt mit `"""` und endet beim nächsten `"""`, mit denselben Escapes. Der Rest der Zeile nach dem öffnenden `"""` und die Zeile des schließenden `"""` entfallen, wenn sie leer sind, ebenso die Einrückung, die alle übrigen Zeilen gemeinsam haben. So lässt sich der Text mit der umgebenden Anweisung einrücken. Leerzeilen darin bleiben erhalten:

  ```
  db = container "Orders DB" description """
    Orders and their lines.

    Archived after two years.
  """
  ```

  Blockstrings sind überall erlaubt, wo eine Zeichenkette steht. `format` schreibt eine mehrzeilige `description` als Blockstring und jede andere Zeichenkette mit `\n`.

- Zahlen: `-?digits(.digits)?`. `#` mit einer Zahl (`#2`) wählt in einer `route` oder einem `connector` eine von mehreren Linien aus.
- Schlüsselwörter sind kontextabhängig: `use as model view of group classifier shape tag
description style prop include exclude layout direction spacing right left down up pin below
above at size rotate route via from to align horizontally vertically order scenario activate
deactivate note over divider delay ref autonumber alt opt loop par critical break else theme notation relationship extends node
kind text box around compartment multiplicity on source target navigable not composite shared owned
qualifier in new lost found destroy coregion continuation invariant time duration before seq
strict neg assert ignore consider connector` sind Schlüsselwörter, wo die Grammatik eines erwartet, und sonst gewöhnliche Namen (`layout = container "Layout"` ist gültig). Eine Liste von Namen (nach `include`, `exclude`, `align`, `order` oder `around`) endet mit ihrer Zeile; die nächste Zeile beginnt also immer eine eigene Anweisung. Sind in der Zeile beide Lesarten möglich, etwa in einer Selektorliste gefolgt von `layout …`, hat die Lesart als Schlüsselwort Vorrang, außer beim ersten Namen nach `include` oder `exclude`, der immer ein Name ist: `include layout web` nennt die Elemente `layout` und `web`.

## Grammatik (informell)

```
Document     := (Use | ThemeDef | Theme | KindDef | StyleBlock | ModelBlock | ViewBlock)*

Use          := "use" String ("as" Name)?          // see docs/libraries.md

Theme        := "theme" QName
ThemeDef     := "theme" Name ("extends" QName)? "{" (Name Value | "node" Name "{" (Name Value)* "}")* "}"
KindDef      := "kind" Name ("=" Kind)? "{" ("shape" QName | "compartment" Name | Name Value)* "}"
StyleBlock   := "style" StyleSelector Look
Look         := "{" (Name (String | Number | Ident | QName))* "}"
StyleSelector:= ("*" | "relationship" | Kind | QName) ("tag" String)? | "tag" String   // QName: an element

ModelBlock   := "model" ModelBody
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
              | Name String                        // eine Zeile des Bereichs Name, den die Art
                                                   // deklariert (attribute, method, slot …); wiederholbar
              | "on" QName                         // the element this one is attached to
              | "in" QName+                        // die Gruppen, zu denen es gehört; nach
                                                   // den Fakten, da es die Namen danach nimmt
              | End                                // on a line: what it says about one end
              | Name (String | QName)              // ein Fakt, den seine Bibliotheksart deklariert.
                                                   // Name String ist der Fakt der Art mit
                                                   // diesem Namen, sonst die Zeile ihres
                                                   // Bereichs, sonst ein Fakt
End          := ("source" | "target") String? EndFact*   // all on the keyword's line
EndFact      := "multiplicity" String | "navigable" | "not" "navigable" | "composite" | "shared"
              | "owned" | "qualifier" String          // qualifier repeats

ViewBlock    := "view" Name ("of" QName)? "{" ViewItem* "}"   // QName: an element or a scenario
ViewItem     := "include" Selector+
              | "exclude" Selector+
              | "layout" Algorithm ("direction" Dir | "spacing" Number)*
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
              | "legend" Name? Anchor? Look?        // a key to what the view draws
              | ("note" | "text") Name? String Anchor? Look?
              | "box" Name? String? ("around" QName+ | "at" Coord "size" Coord) Look?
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
