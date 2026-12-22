# Reguły leksykalne i gramatyka

## Reguły leksykalne

- Białe znaki nie mają znaczenia; instrukcje nie wymagają separatorów.
- Komentarze: `// to end of line` oraz `/* block */`. Oba rodzaje pozostają w drzewie składniowym.
- Identyfikatory: `[A-Za-z_][A-Za-z0-9_]*`. Odwołania do zagnieżdżonych elementów zapisuje się z kropkami: `shop.web`.
- Ciągi znaków: w podwójnym cudzysłowie, z sekwencjami specjalnymi zaczynającymi się od `\` (`\n` to podział wiersza), w jednym wierszu. **Ciąg blokowy** obejmuje wiele wierszy: zaczyna się od `"""` i kończy na następnym `"""`, z tymi samymi sekwencjami specjalnymi. Reszta wiersza po otwierającym `"""` i wiersz zamykającego `"""` są pomijane, jeśli są puste, podobnie jak wcięcie wspólne dla pozostałych wierszy, więc tekst można wciąć razem z otaczającą instrukcją. Puste wiersze w środku zostają:

  ```
  db = container "Orders DB" description """
    Orders and their lines.

    Archived after two years.
  """
  ```

  Ciągi blokowe działają wszędzie tam, gdzie zwykłe ciągi. `format` zapisuje wielowierszowy `description` jako ciąg blokowy, a każdy inny ciąg z `\n`.

- Liczby: `-?digits(.digits)?`. `#` z liczbą (`#2`) wybiera w `route` lub `connector` jedną z kilku linii.
- Słowa kluczowe są kontekstowe: `use as model view of group classifier shape tag
description style prop include exclude layout direction spacing right left down up pin below
above at size rotate route via from to align horizontally vertically order scenario activate
deactivate note over divider delay ref autonumber alt opt loop par critical break else theme notation relationship extends node
kind text box around compartment multiplicity on source target navigable not composite shared owned
qualifier in new lost found destroy coregion continuation invariant time duration before seq
strict neg assert ignore consider connector` są słowami kluczowymi tam, gdzie gramatyka oczekuje słowa kluczowego, a wszędzie indziej — zwykłymi nazwami (`layout = container "Layout"` jest poprawne). Lista nazw (po `include`, `exclude`, `align`, `order` lub `around`) kończy się wraz z wierszem, więc następny wiersz zawsze zaczyna osobną instrukcję. Gdy w wierszu obie interpretacje są możliwe, na przykład po liście selektorów, po której następuje `layout …`, pierwszeństwo ma interpretacja jako słowo kluczowe, z wyjątkiem pierwszej nazwy po `include` lub `exclude`, która zawsze jest nazwą: `include layout web` wymienia elementy `layout` i `web`.

## Gramatyka (zapis nieformalny)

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
              | Name String                        // wiersz przegródki Name, którą deklaruje
                                                   // rodzaj (attribute, method, slot …); powtarza się
              | "on" QName                         // the element this one is attached to
              | "in" QName+                        // grupy, do których należy; po faktach,
                                                   // bo bierze nazwy, które po nim stoją
              | End                                // on a line: what it says about one end
              | Name (String | QName)              // fakt, który deklaruje rodzaj z biblioteki.
                                                   // Name String to fakt rodzaju o tej nazwie,
                                                   // inaczej wiersz jego przegródki, a
                                                   // inaczej fakt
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
