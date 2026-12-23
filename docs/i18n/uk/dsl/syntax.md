# Лексичні правила та граматика

## Лексичні правила

- Пробільні символи несуттєві; роздільники інструкцій не потрібні.
- Коментарі: `// to end of line` та `/* block */`. Обидва зберігаються в синтаксичному дереві.
- Ідентифікатори: `[A-Za-z_][A-Za-z0-9_]*`. Посилання на вкладені елементи використовують крапки: `shop.web`.
- Рядки: в подвійних лапках, з екрануванням через `\` (`\n` — перенесення рядка), в один рядок. **Блоковий рядок** займає кілька рядків: він відкривається `"""` і закінчується наступним `"""`, з тим самим екрануванням. Залишок рядка після відкривального `"""` і рядок закривального `"""` відкидаються, якщо вони порожні, як і відступ, спільний для решти рядків, тож текст можна відступати разом з інструкцією навколо. Порожні рядки всередині зберігаються:

  ```
  db = container "Orders DB" description """
    Orders and their lines.

    Archived after two years.
  """
  ```

  Блокові рядки можна писати всюди, де й звичайні. `format` записує багаторядковий `description` блоковим рядком, а решту рядків — з `\n`.

- Числа: `-?digits(.digits)?`. `#` із числом (`#2`) вибирає в `route` або `connector` одну з кількох ліній.
- Ключові слова контекстні: `use as model view of group classifier shape tag
description style prop include exclude layout direction spacing right left down up pin below
above at size rotate route via from to align horizontally vertically order scenario activate
deactivate note over divider delay ref autonumber alt opt loop par critical break else theme notation relationship extends node
kind text box around compartment multiplicity on source target navigable not composite shared owned
qualifier in new lost found destroy coregion continuation invariant time duration before seq
strict neg assert ignore consider connector` є ключовими словами там, де цього вимагає граматика, і звичайними іменами в інших місцях (`layout = container "Layout"` допустимо). Список імен (після `include`, `exclude`, `align`, `order` чи `around`) закінчується разом зі своїм рядком, тож наступний рядок завжди починає окрему інструкцію. Якщо в рядку можливі обидва тлумачення, як у списку селекторів, за яким іде `layout …`, перевагу має ключове слово, окрім першого імені після `include` чи `exclude`, яке завжди є іменем: `include layout web` перелічує елементи `layout` і `web`.

## Неформальна граматика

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
              | Name String                        // рядок відділу Name, який оголошує вид
                                                   // (attribute, method, slot …); повторюється
              | "on" QName                         // the element this one is attached to
              | "in" QName+                        // групи, до яких він належить; після
                                                   // фактів, бо бере назви, що стоять після нього
              | End                                // on a line: what it says about one end
              | Name (String | QName)              // факт, який оголошує вид із бібліотеки.
                                                   // Name String — факт виду з такою назвою,
                                                   // інакше рядок його відділу, інакше
                                                   // факт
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
