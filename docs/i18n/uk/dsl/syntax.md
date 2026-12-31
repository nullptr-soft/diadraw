# Лексичні правила та граматика

## Рядки та інструкції

DiaDraw читає текст рядками: де закінчується інструкція, визначають рядки, а ніколи не слова, що йдуть далі. Рядок читається однаково, хоч що написано навколо нього, вручну чи з полотна.

У цій частині рядок — це рядок тексту, а лінія — це зв’язок, намальований на полотні. [Рядки та інструкції](lines.md) пояснюють кожне правило прикладами й показують помилки, які воно дає.

| Правило | Коротко                                                                                                             |
| ------- | ------------------------------------------------------------------------------------------------------------------- |
| 1       | Інструкція закінчується разом зі своїм рядком                                                                       |
| 2       | Рядок з більшим відступом, ніж рядок, де починається інструкція, продовжує її                                       |
| 3       | `{` відкриває блок, рядки якого є окремими інструкціями                                                             |
| 4       | У рядку одна інструкція                                                                                             |
| 5       | Блоковий рядок — це один рядок у лапках                                                                             |
| 6       | Список імен, факти кінця лінії, крок, що закінчується іменем, та ім’я після `on` закінчуються разом зі своїм рядком |

### 1. Інструкція закінчується разом зі своїм рядком

Порожній рядок або рядок лише з коментарями — не інструкція, і жодної він не закінчує.

### 2. Рядок з більшим відступом продовжує інструкцію

Рядок з більшим відступом, ніж рядок, де починається інструкція, продовжує її. Будь-який інший рядок починає окрему інструкцію.

```
loan -[uml:associates]-> item "of"
  source multiplicity "0..*" qualifier "copy: Int"
  target navigable
order = uml:class "Order"
  attribute "id: UUID"
```

Табуляція та пробіл рахуються по одному стовпцю, тож табуляція, яку редактор малює ширшою за два пробіли, — це все одно один стовпець. Робіть відступи або тим, або іншим: помилка про відступ каже, коли рядки, які вона порівнює, їх змішують.

Ці рядки не на своєму місці дають помилку, яка каже, як їх виправити:

| Запис                                                                                          | Помилка каже                              |
| ---------------------------------------------------------------------------------------------- | ----------------------------------------- |
| Клауза оголошення чи зв’язку, написана під ним без відступу, через що стає окремою інструкцією | Зробити їй відступ                        |
| Рядок з відступом під інструкцією, який її не продовжує                                        | Написати його з відступом цієї інструкції |

### 3. Блоки

`{` відкриває блок. Рядки блоку аж до відповідної `}` — окремі інструкції, хоч який у них відступ.

| `{` стоїть                | Що робить                                                                                                                 |
| ------------------------- | ------------------------------------------------------------------------------------------------------------------------- |
| У рядку своєї інструкції  | Відкриває блок цієї інструкції                                                                                            |
| На початку окремого рядка | Продовжує інструкцію над собою, з будь-яким відступом. Полотно пише її так, коли рядок інструкції закінчується коментарем |

Інструкція, написана після `{` у тому самому рядку, закінчується разом із цим рядком (`model { a = person }`), якщо наступний рядок не починається з `{`. Рядок з відступом під нею — окрема інструкція.

Блоки можна вкладати не більш як на 500 рівнів, разом із блоком `model`. Глибший — це помилка, і його вміст пропускається. Зміна на полотні, яка вклала б блок глибше, відхиляється.

### 4. Одна інструкція в рядку

У рядку одна інструкція. Друга інструкція в тому самому рядку — це помилка. Єдиний виняток — вигляд: його записи — це пари `key value`, тож в одному рядку їх може бути кілька (`style tag "x" { fill "#ffffff" dashed true }`).

Вигляд — це блок `style` чи `kind`, `{ … }` оздоблення або записи блоку `theme`. Правила `style` теми — це інструкції, по одній у рядку.

### 5. Блоковий рядок — це один рядок у лапках

Блоковий рядок записується як `"""` … `"""`. Рядки всередині нього не є рядками інструкції.

### 6. Що закінчується разом із рядком

Усередині інструкції ці її частини закінчуються разом зі своїм рядком. Рядок, який продовжує інструкцію, починає її наступну клаузу. Приклади, помилки та те, що робить `over` без імені у своєму рядку, показує сторінка [Що закінчується разом із рядком](line-ends.md).

| Що закінчується разом із рядком | Який саме                                                                              |
| ------------------------------- | -------------------------------------------------------------------------------------- |
| Список імен                     | Той, що після `include`, `exclude`, `align`, `order`, `around`, `over` або `in`        |
| Факти кінця лінії               | Ті, що після `source` або `target`                                                     |
| Крок, що закінчується іменем    | `activate`, `deactivate`, `destroy`, `time … at`, `duration … from … to`, `… before …` |
| Ім’я                            | Те, що після `on`                                                                      |

Кожне слово після `include` або `exclude` у тому самому рядку — це ім’я або селектор `tag "…"`, який [приєднується до імені перед ним](views-and-scenarios.md#подання-та-селектори).

Тож `include api layout web` перелічує три елементи, коли в моделі є елемент `layout`. Коли його немає, помилка про невідоме ім’я каже почати `layout` в окремому рядку.

Інші списки закінчуються і на власних словах у тому самому рядку:

| Список після | Закінчується на                                                                                         |
| ------------ | ------------------------------------------------------------------------------------------------------- |
| `align`      | `horizontally` або `vertically`                                                                         |
| `around`     | `style`, [вилученому написанні](keywords.md#вилучені-написання), яке читається лише заради його помилки |
| `in`         | Слові наступної клаузи                                                                                  |

### Форматування

[Format source](../guide/formatting.md), у VS Code Format Document, ніколи не переносить рядка з однієї інструкції до іншої.

| Рядок                                     | Його відступ                                                                |
| ----------------------------------------- | --------------------------------------------------------------------------- |
| Продовжує інструкцію                      | На крок більший, ніж в інструкції                                           |
| Продовжує інструкцію та починається з `{` | Такий, як в інструкції                                                      |
| Є коментарем в окремому рядку             | Такий, як в інструкції з рядка під ним, а перед `}` — як в інструкцій блоку |

## Лексичні правила

| У тексті             | Правило                                                                                                                                   |
| -------------------- | ----------------------------------------------------------------------------------------------------------------------------------------- |
| Пробіли та табуляції | Усередині рядка розділяють слова й більше нічого не означають, крім пробілу перед `.`, з якої починається ім’я                            |
| Розриви рядків       | Разом із відступом на початку рядка вони підлягають [правилам рядків](#рядки-та-інструкції)                                               |
| Коментарі            | `// to end of line` і `/* block */`. Обидва зберігаються в синтаксичному дереві                                                           |
| Ідентифікатори       | `[A-Za-z_][A-Za-z0-9_]*`. На вкладені елементи посилаються через крапки: `shop.web`                                                       |
| Рядки в лапках       | У подвійних лапках, з екрануванням через `\` (`\n` — розрив рядка), в одному рядку. [Блоковий рядок](#блокові-рядки) займає кілька рядків |
| Числа                | `-?digits(.digits)?`                                                                                                                      |
| Ключові слова        | [Контекстні](#контекстні-ключові-слова): ключові слова там, де граматика їх очікує, і звичайні імена в інших місцях                       |

`.` перед іменем означає, що його слід читати від верхнього рівня, хоч де воно стоїть: `.db` (див. [Посилання](references-and-diagnostics.md#від-верхнього-рівня)). Тому пробіл там має значення: `g.db` — одне ім’я, а `g .db` — два, друге з яких читається від верхнього рівня.

### Блокові рядки

**Блоковий рядок** займає кілька рядків: він відкривається `"""` і закінчується наступним `"""`, з тим самим екрануванням. Його тексту можна дати відступ разом з інструкцією навколо:

| Частина блокового рядка                 | Що з цим відбувається         |
| --------------------------------------- | ----------------------------- |
| Кінець рядка після відкривального `"""` | Відкидається, коли порожній   |
| Рядок закривального `"""`               | Відкидається, коли порожній   |
| Відступ, спільний для рядків тексту     | Відкидається                  |
| Порожні рядки всередині                 | Зберігаються як порожні рядки |

```
db = container "Orders DB" description """
  Orders and their lines.

  Archived after two years.
"""
```

Блокові рядки працюють усюди, де й звичайні рядки в лапках. `diadraw format` записує `description` на кілька рядків як блоковий рядок, а будь-який інший текст — з `\n`.

### Контекстні ключові слова

Ключові слова залежать від контексту: слова зі сторінки [Ключові слова](keywords.md) є ними там, де граматика їх очікує, а в інших місцях це звичайні імена (`layout = container "Layout"` — правильний запис).

Вилучені слова читаються лише для того, щоб повідомити, що писати натомість. Серед них:

| Вилучено                                    | Читається, лише щоб назвати           |
| ------------------------------------------- | ------------------------------------- |
| Клауза `port` та її `north south east west` | Дочірній елемент, який треба написати |
| `use`                                       | `import`, який треба написати         |

Список імен закінчується разом зі своїм рядком, а в рядку одна інструкція. Тож кожне слово списку — це ім’я, крім слова, яке його закінчує: `include layout web` перелічує елементи `layout` і `web`.

Це списки після `include`, `exclude`, `align`, `order`, `around`, `over` або `in`, а також після `pin`, коли його рядок закінчується на `first` або `last`.

Слово, що закінчує список, — це вісь після `align`, `first` чи `last` після `pin` або слово клаузи після `in` чи `around`.

Список після `include` або `exclude` приймає також `*`, `**` і селектори `tag "…"`, а список після `align` або в `pin … first` чи `last` приймає селектори `tag "…"`.

Слово, що починає клаузу, є клаузою всюди, де інструкція продовжується. Це стосується `source`, `target`, `on`, `in` і фактів кінця лінії:

| Рядок                     | Читає їх як                  |
| ------------------------- | ---------------------------- |
| Продовжує оголошення      | Клаузи, завжди               |
| Починає окрему інструкцію | Імена, як у `source = queue` |

## Граматика (неформально)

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
