# Règles lexicales et grammaire

## Règles lexicales

- Les espaces ne sont pas significatifs ; les instructions ne nécessitent pas de séparateur.
- Commentaires : `// to end of line` et `/* block */`. Les deux sont conservés dans l’arbre syntaxique.
- Identifiants : `[A-Za-z_][A-Za-z0-9_]*`. Les références aux éléments imbriqués utilisent des points : `shop.web`.
- Chaînes : entre guillemets doubles, sur une seule ligne, avec `\` comme caractère d’échappement (`\n` est un saut de ligne). Une **chaîne bloc** s’étend sur plusieurs lignes : elle s’ouvre par `"""` et se termine au `"""` suivant, avec les mêmes échappements. La fin de la ligne après le `"""` ouvrant et la ligne du `"""` fermant sont ignorées si elles sont vides, ainsi que l’indentation commune aux autres lignes, ce qui permet d’indenter le texte avec l’instruction qui l’entoure. Les lignes vides à l’intérieur sont conservées :

  ```
  db = container "Orders DB" description """
    Orders and their lines.

    Archived after two years.
  """
  ```

  Les chaînes blocs s’utilisent partout où une chaîne est permise. `format` écrit une `description` sur plusieurs lignes en chaîne bloc, et toute autre chaîne avec `\n`.

- Nombres : `-?digits(.digits)?`. `#` suivi d’un nombre (`#2`) choisit l’une de plusieurs lignes dans une `route` ou un `connector`.
- Les mots-clés sont contextuels : `use as model view of group classifier shape tag
description style prop include exclude layout direction spacing right left down up pin below
above at size rotate route via from to align horizontally vertically order scenario activate
deactivate note over divider delay ref autonumber alt opt loop par critical break else theme notation relationship extends node
kind text box around compartment multiplicity on source target navigable not composite shared owned
qualifier in new lost found destroy coregion continuation invariant time duration before seq
strict neg assert ignore consider connector` sont des mots-clés là où la grammaire en attend un et des noms ordinaires ailleurs (`layout = container "Layout"` est valable). Une liste de noms (après `include`, `exclude`, `align`, `order` ou `around`) s’arrête à la fin de sa ligne : la ligne suivante commence donc toujours une instruction à part. Si les deux lectures sont possibles sur la ligne, par exemple lorsqu’une liste de sélecteurs est suivie de `layout …`, c’est le mot-clé qui l’emporte, sauf pour le premier nom après `include` ou `exclude`, qui est toujours un nom : `include layout web` désigne les éléments `layout` et `web`.

## Grammaire informelle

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
              | Name String                        // une ligne du compartiment Name, que le type
                                                   // déclare (attribute, method, slot …) ; se répète
              | "on" QName                         // the element this one is attached to
              | "in" QName+                        // les groupes auxquels il appartient ;
                                                   // après les faits, car il prend les noms qui le suivent
              | End                                // on a line: what it says about one end
              | Name (String | QName)              // un fait que déclare son type de bibliothèque.
                                                   // Name String est le fait du type de ce
                                                   // nom, sinon la ligne de son compartiment,
                                                   // sinon un fait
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
