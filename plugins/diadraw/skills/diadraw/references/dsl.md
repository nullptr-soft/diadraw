# DiaDraw DSL cheat sheet

A summary of the language. The full reference is `docs/dsl/` in the DiaDraw repository, published
at <https://nullptr-soft.github.io/diadraw/language/>.

## A file

```diadraw
import "c4"                          // a library; its names are written c4:name
theme dark                           // the colours every view is drawn with
style container { fill "#438dd5" }   // a look for every element of a kind

model {
  customer = person "Customer"
  shop = system "Shop" {
    web = c4:browserapp "Web app" classifier "React"
    db = database "Orders DB"
  }
  customer -> shop.web "places order"
  shop.web -> shop.db "writes"
}

view checkout of shop {
  include **
  layout direction right
}
```

| Statement                      | What it is                                                                        |
| ------------------------------ | --------------------------------------------------------------------------------- |
| `import "uml"`                 | A library. `import "flowchart" as fc` gives it another alias.                     |
| `import "people.draw"`         | Another file's model, by its path from this file. It takes no `as`.               |
| `theme dark`                   | `default`, `dark`, `mono` and more, or a theme the file declares.                 |
| `style … { … }`                | A look for a kind, a tag, one element or one line. See [Styles](#styles).         |
| `kind phase = process { … }`   | A kind of the file's own, built on another kind.                                  |
| `model { … }`                  | Elements, relationships and scenarios, declared once.                             |
| `model "Shop" description "…"` | The same, with the model's title and what it is about, before the `{`.            |
| `view name [of parent] { … }`  | A view of the model; a file has one or more. `of` takes an element or a scenario. |

## Lines

The language is line-oriented. Where a statement ends is told by its line, not by the next word.

| Rule                                          | Example                                                         |
| --------------------------------------------- | --------------------------------------------------------------- |
| One statement to a line.                      | `a = person "A" b = person "B"` on one line is an error.        |
| A line indented deeper continues it.          | `classifier "React"` on its own line, indented under `web = …`. |
| A `{` opens a block of statements.            | It ends the statement's last line, after every clause.          |
| Only a look's `key value` pairs share a line. | `style tag "draft" { fill "#ffffff" dashed true }`              |
| A list of names ends with its line.           | Every word after `include` on its line is a name.               |

- Comments are `//` to the end of the line and `/* … */`.
- Identifiers are `[A-Za-z_][A-Za-z0-9_]*`. A nested element is `shop.web`; `.db` reads `db` from
  the top level, wherever it is written.
- A string is in double quotes on one line, with `\n` for a line break. A block string, between
  `"""` and `"""`, spans lines, and works wherever a string does.
- A kind's name is never an element's name: `queue = queue "Jobs"` is an error. The same goes for
  `relationship`, `async`, `tag`, `note` and the alias of an imported library.

## Elements

```text
name = kind ["Label"] [classifier "…"] [fact value]… [on other] [in group…] [tag "…"]
  [description "…"] [prop "k" "v"]…
  [compartment "…"]…
  [{ children }]
```

| Clause                 | Meaning                                                                                 |
| ---------------------- | --------------------------------------------------------------------------------------- |
| `"Label"`              | The name drawn. Without one it is the identifier, or the kind's label where it has one. |
| `classifier "React"`   | What it is or is built with, drawn as `[React]`. Repeats.                               |
| `tag "legacy"`         | Repeats. `style tag "legacy" { … }` styles it; see [Styles](#styles) for built-in tags. |
| `description "…"`      | Longer text, shown in the app's properties.                                             |
| `prop "k" "v"`         | A property of your own. Repeats.                                                        |
| `attribute "id: UUID"` | A line of a compartment its kind declares. Repeats.                                     |
| `trigger timer`        | A fact its library kind declares: a word, `true` or `false`, a text or an element.      |
| `on task`              | The element or the named line this one is attached to.                                  |
| `in finance europe`    | The groups it belongs to without being drawn inside them. After the facts.              |
| `{ … }`                | Its children, drawn inside it as a boundary.                                            |

- An element's look is never on its declaration. Write a block that names it:
  `style db { shape cylinder fill "#ffffff" }`. `shape` or `style "…"` on a declaration is an
  error.
- A note is not an element: `n = note "…"` is an error. Write it in a view (`note "…" below web`).
- `group "Label" { … }` in the model draws a dotted frame around its members without adding a
  level to their names.

### Kinds

Twelve kinds are built in: `person system container component database queue process decision
start end group port`. `person`, `decision`, `start`, `end` and a port can't contain other
elements. Any other kind is accepted with a warning, so a typo still draws.

A library's kinds are written with its alias, which is the library's name unless `as` gives
another: `import "uml"` gives `uml:class`. These libraries are built in. In a row, a word without
an alias takes the row's alias: `uml:class object` lists `uml:class` and `uml:object`.

| Library                         | Element kinds                                                                                                            |
| ------------------------------- | ------------------------------------------------------------------------------------------------------------------------ |
| `c4`                            | `c4:browserapp mobileapp`                                                                                                |
| `c4`, deployment                | `c4:environment node infrastructure instance`                                                                            |
| `uml`, classifiers              | `uml:class object interface datatype enumeration signal component part association collaboration collaborationuse`       |
| `uml`, packages                 | `uml:package model profile stereotype`                                                                                   |
| `uml`, annotation               | `uml:comment constraint generalizationset`                                                                               |
| `uml`, deployment               | `uml:node device executionenvironment artifact deploymentspec`                                                           |
| `uml`, use cases                | `uml:usecase actor`                                                                                                      |
| `uml`, states                   | `uml:state region shallowhistory deephistory entrypoint exitpoint junction terminate`                                    |
| `uml`, control nodes            | `uml:initial final fork join decision flowfinal merge`                                                                   |
| `uml`, activities               | `uml:activity action callbehavior sendsignal acceptevent accepttime objectnode parameternode inputpin outputpin`         |
| `uml`, activity groups          | `uml:partition interruptible structured expansionregion expansionnode`                                                   |
| `bpmn`, activities              | `bpmn:task usertask servicetask sendtask receivetask manualtask businessruletask scripttask callactivity`                |
| `bpmn`, sub-processes           | `bpmn:subprocess transaction adhocsubprocess eventsubprocess`                                                            |
| `bpmn`, events                  | `bpmn:start catch throw boundary end`                                                                                    |
| `bpmn`, gateways                | `bpmn:exclusive inclusive parallel complex eventbased`                                                                   |
| `bpmn`, data                    | `bpmn:dataobject datainput dataoutput datastore message`                                                                 |
| `bpmn`, artifacts and swimlanes | `bpmn:annotation group pool lane`                                                                                        |
| `bpmn`, choreographies          | `bpmn:choreographytask subchoreography callchoreography`                                                                 |
| `bpmn`, conversations           | `bpmn:conversation subconversation callconversation`                                                                     |
| `er`                            | `er:entity attribute relationship associative category arc`                                                              |
| `flowchart`, operations         | `fc:predefined preparation manual auxiliary merge extract collate sort delay`                                            |
| `flowchart`, data and media     | `fc:data document documents manualinput card carddeck cardfile papertape tape drum disk internal stored offline display` |
| `flowchart`, flow and notes     | `fc:parallel loop comment`                                                                                               |
| `dmn`                           | `dmn:decision businessknowledgemodel decisionservice inputdata knowledgesource annotation group`                         |
| `cmmn`, stages and tasks        | `cmmn:caseplan stage planfragment task humantask processtask casetask decisiontask`                                      |
| `cmmn`, the rest                | `cmmn:milestone eventlistener timereventlistener usereventlistener casefileitem entrycriterion exitcriterion annotation` |
| `aws`, services                 | `aws:lambda s3 dynamodb sqs ec2instance iamrole` and the rest of AWS's services and resources                            |
| `aws`, groups                   | `aws:cloud region availabilityzone account publicsubnet privatesubnet securitygroup` and more                            |
| `gcp`, products                 | `gcp:cloudrun cloudsql bigquery pubsub gke` and the rest of Google Cloud's products                                      |
| `gcp`, boundaries               | `gcp:cloud project region zone subnet` and more                                                                          |

The flowchart rows are written for `import "flowchart" as fc`.

- A library's name is written `alias:name` (`uml:class`, `-[uml:inherits]->`, `shape c4:database`,
  `notation er:chen`). A dot only joins an element's id (`shop.web`).
- The flowchart's `process decision start end` stay built in. A loop's children are its body. A
  predefined process's children are its definition, drawn only in a `view … of` it or
  in a view that names them.
- An AWS or Google Cloud kind draws the vendor's icon and its kind's label (`[AWS Lambda]`) under
  the name. `fn = aws:lambda` without a label shows `AWS Lambda`.
- An `er:entity` draws its `er:attribute` children as rows under its name.
- `uml:entrypoint`, `uml:exitpoint`, `uml:inputpin` and `uml:outputpin` are kinds of port: declare
  each inside its element, as `http = port` is.
- The PlantUML icon sets (`plantuml-azure`, `plantuml-kubernetes`, …) are libraries of shapes.

### Compartments

A line in a compartment is a clause: the compartment's word and the text. Several read best each
on a line of its own, indented under the element:

```diadraw
import "uml"

model {
  order = uml:class "Order"
    attribute "id: UUID"
    method "pay()"
  colour = uml:enumeration "Colour"
    literal "RED"
}
```

| Kind                           | Compartments                 |
| ------------------------------ | ---------------------------- |
| `uml:class`                    | `parameter attribute method` |
| `uml:interface` `uml:datatype` | `attribute method`           |
| `uml:enumeration`              | `literal attribute method`   |
| `uml:signal` `uml:stereotype`  | `attribute`                  |
| `uml:object`                   | `slot`                       |
| `uml:usecase`                  | `extension`                  |
| `uml:state`                    | `behavior`                   |
| `uml:component`                | `provided required`          |

A word the kind does not declare is an error. The built-in kinds and the `er` kinds have none: an
entity's attributes are elements inside it. A kind of your own declares one with `compartment name`
in its block.

- `provided "IOrders"` and `required "IPayment"` list a component's interfaces by name, as text.
  To show which components they join, write `uml:interface` elements with `uml:provides` and
  `uml:requires` lines, and leave the names out. A name that is also an interface's, without such a
  line, is a warning.
- An element with compartment lines and children draws the lines above its children.

### Facts

A library kind may declare facts, written as `name value` clauses after the label:

```diadraw
import "bpmn"

model {
  check = bpmn:usertask "Check" loop parallel
  late = bpmn:boundary "2 days" on check trigger timer interrupting false
  ok = bpmn:exclusive "Approved?"
  done = bpmn:end "Done"
  check -> ok
  ok -> done condition "approved"
}
```

- A value is a word the kind lists, `true` or `false`, a text in quotes, or an element.
- A style key (`fill`, `dashed`) is never a fact, and a fact is never written as `prop`.
- Facts go before `in`, which takes the names after it.
- The diagnostics list the facts and values a kind takes. The `er` kinds' facts are `key true`,
  `foreign true`, `alternate "AK1"`, `identifying true` and so on.

### Groups with `in`

`in finance europe` names the groups an element or a line belongs to: activity partitions,
interruptible regions, generalization sets. In a `layered` view a group drawn as a `swimlane` is a
lane, and any other group is a box around its members. A BPMN flow node stays in its `bpmn:pool`
and says `in <lane>`.

## Relationships

```text
[name =] from -> to ["Label"] [classifier "…"] [fact value]… [tag "…"] [in group…] [prop "k" "v"]…
  [source ["role"] end-fact…]
  [target ["role"] end-fact…]
```

| Arrow               | Drawn as                                 |
| ------------------- | ---------------------------------------- |
| `->`                | solid line, one arrowhead                |
| `<->`               | arrowheads at both ends                  |
| `->>`               | asynchronous flow (kind `async`): dashed |
| `-[uml:inherits]->` | a relationship kind, drawn its own way   |
| `<-[kind]->`        | a kind with arrowheads at both ends      |

`-->` is an error in the model: it is a sequence's reply.

| Library             | Relationship kinds                                                                                                  |
| ------------------- | ------------------------------------------------------------------------------------------------------------------- |
| built in            | `async`, written `->>`                                                                                              |
| `uml`, structure    | `uml:associates composes aggregates inherits realizes connects substitutes binds`                                   |
| `uml`, dependencies | `uml:depends requires provides imports merges applies deploys manifests flows extension extends includes annotates` |
| `uml`, behaviour    | `uml:transition controlflow objectflow interrupts`                                                                  |
| `bpmn`              | `bpmn:messageflow association dataassociation conversationlink`                                                     |
| `er`                | `er:relates participates subtype`                                                                                   |
| `flowchart`         | `fc:transport link deferred jump annotates`                                                                         |
| `dmn`               | `dmn:information knowledge authority association`                                                                   |
| `cmmn`              | `cmmn:onpart planning association`                                                                                  |
| the file's own      | `kind weak = relationship { … }`, written `-[weak]->`                                                               |

- The ends are `a`, `parent.child`, or a port `a.http`, declared as `http = port` inside `a`. A
  port's side is in a style block: `style a.http { side east }`.
- A line is named as an element is: `calls = a -> b`. A line's look is a style block that names
  it, so name the line: `style calls { dashed true }`.
- A view's `route` and `connector` take the name, or the two ends when one line joins them
  (`route a -> b`). Lines are never numbered.
- An end can be a named line (`audit -[uml:depends]-> calls`), drawn to its middle.
- `source` and `target` say what the line says about each end: a role, then any of
  `multiplicity "1..*"`, `navigable`, `not navigable`, `composite`, `shared`, `owned` and
  `qualifier "key"`. Write each on a line of its own, indented under the line. The old
  `multiplicity "src" "tgt"` is an error.
- `uml:composes` and `uml:aggregates` are `uml:associates` with a composite or shared source.
- The uml keyword dependencies draw their keyword (`-[uml:includes]->` draws «include»), so do
  not write it as a label.
- A plain `->` between BPMN flow nodes is a sequence flow, and takes `condition "…"` and
  `default true`. An association to both ends is `-[bpmn:association]-> … towards both`.

## Views

```text
view name [of parent] {
  include * | ** | a b c … | kind | tag "…" | kind tag "…"    // default: include *
  exclude a …
  layout layered|tree|grid|radial|force|fixed|sequence [direction down|right|up|left] [spacing N]
  layout of a direction right          // a container's children, in a layered view
  pin a below|above|left of|right of b
  pin a at X, Y [size W, H]            // mostly for fixed views; not in a sequence
  pin a b … first|last                 // the first or the last layer, in a layered view
  align a b … [horizontally|vertically]    // without an axis: across the flow, in one layer
  order a b c …
  size a W, H
  rotate a DEG
  route a -> b [via X, Y …] [from EX, EY] [to NX, NY]    // fixed views; or route name
  connector "label" a -> b             // or connector "label" name
  theme dark
  notation er:chen                     // er:chen, er:idef1x, er:barker, uml:interfacelists
  note [name] "text" [anchor] [size W, H] [{ key value … }]
  text [name] "text" [anchor] [size W, H] [{ key value … }]
  box [name] ["label"] around a b … [{ key value … }]
  box [name] ["label"] at X, Y size W, H [{ key value … }]
  legend [name] [anchor] [size W, H] [{ key value … }]
  name -> a                            // a named note, text, box or legend, to an element or to another
  autonumber                           // in a sequence view: number the messages
}
```

- A view `of shop` shows the children of `shop`. A view without `of` shows every element.
- `include **` in a view `of shop` adds the shop itself as an outline, and the elements outside it
  with a line to or from anything inside it.
- `exclude` wins over `include`, and takes everything inside the element it picks.
- An `align` and a `pin … first` or `last` also take a tag, or a kind and a tag:
  `align tag "db"`, `pin database tag "db" last`. A kind alone is an error there.
- A name just before `tag` is read as a kind. Write the tag before the names
  (`align tag "db" web`), and in `include` or `exclude` on a line of its own.
- `pin shop.web at 40, 60` counts from the top-left corner of `shop`'s box when the view draws
  `shop`, and from the page's corner when it does not. The points of a `route`, and a note's, a
  text's or a box's `at X, Y`, always count from the page's corner.
- `uml:interfacelists` lists a component's interfaces in its box in place of balls and sockets.
- An anchor is `below`, `above`, `left of` or `right of` an element, or `at X, Y`.
- Notes, text, boxes and legends belong to the view, not the model.

### Picking a layout

| Algorithm  | Good for                                                       |
| ---------- | -------------------------------------------------------------- |
| `layered`  | default; architecture, flowcharts, anything with a flow        |
| `tree`     | org charts, hierarchies, decision trees (`a -> b`: b under a)  |
| `grid`     | catalogs and inventories with few lines, in `include` order    |
| `radial`   | hub and spoke: one central element and its neighbours          |
| `force`    | networks with no main direction                                |
| `fixed`    | hand placement with `pin … at` and `route`; BPMN-style layouts |
| `sequence` | interactions over time: the view of a scenario                 |

`direction right` suits wide pipelines and C4 containers; `down` suits flowcharts and trees.

## Scenarios

A scenario holds the steps of a sequence diagram, in the model. A view `of` it draws them.

```diadraw
model {
  a = person "Customer"
  b = system "Shop"
  c = system "Session"

  login = scenario "Log in" {
    a -> b "call"          // ->  call, ->> async, --> reply
    activate b
    b --> a "reply"
    deactivate b
    alt "ok" {             // also opt loop par critical break group,
      a -> b "go on"       // seq strict neg assert ignore consider
    } else "error" {
      a -> b "retry"
    }
    note "text" over a b   // or: note "text" left of a, note "text" right of a
    divider "Later"
    delay "5 minutes"
    ref "Logout" over a b
    sent = a -> b "send"   // a named message, for time, duration and order
    b -> new c "open"      // starts c's lifeline here; destroy c ends it
    destroy c
    b -> lost "ping"       // found -> b "tick"; [ -> b and b -> ] are gates
    coregion over b {
      a -> b "any order"
    }
    continuation "Ready" over a b
    invariant "{x > 0}" over b
    got = b --> a "done"
    time "{t..t+3}" at sent
    duration "{0..13}" from sent to got
    sent before got
  }
}

view login of login {
  order b a                // optional; without it the lifelines come as the steps name them
  autonumber
}
```

- Every lifeline is an element of the model, `c` included.
- The view draws every element the steps name. `include a b` draws those two and no other, and
  leaves out the steps of the others with a warning.
- The scenario's name is an element name: `include login` or `a -> login` is an error.
- A scenario no view draws gets a view of its own.
- A view of a scenario with a box layout (`layout layered direction right`) draws it on the boxes,
  as a C4 dynamic diagram: each message is a numbered line between the elements' boxes. Leave
  `autonumber` out there.

## Styles

```diadraw
style * { fontSize 13 }
style container { fill "#438dd5" stroke "#3c7fc0" }
style tag "legacy" { fill "#999999" dashed true }
style container tag "legacy" { opacity 60 }
style relationship { endArrow open }
style relationship uml:inherits { stroke "#999999" }   // every line of that kind
style shop.db { shape cylinder }          // one element, by its id
style calls { dashed true }               // one line, by its name

import "uml"

model {
  shop = system "Shop" {
    web = container "Web app" tag "legacy"
    db = container "Orders DB"
    calls = web -> db "reads"
  }
  a = uml:class "A"
  b = uml:class "B"
  a -[uml:inherits]-> b
}
```

A block keeps the theme's look and changes only what it sets. Each entry is `key value`.

| Keys for            | Names                                                                                                                                                               |
| ------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| elements            | `shape fill stroke strokeWidth dashed dashPattern rounded double opacity fontColor fontSize fontFamily bold italic fontStyle align verticalAlign bodyFill kindText` |
| relationships       | `stroke strokeWidth dashed dashPattern double curved rounded edgeStyle startArrow endArrow startFill endFill labelAt fontColor fontSize fontFamily`                 |
| a note, text or box | `fill stroke strokeWidth dashed dashPattern rounded opacity fontColor fontSize bold italic align verticalAlign`                                                     |
| a port              | `side` (`north south east west`)                                                                                                                                    |

- A colour is hex in quotes (`"#dae8fc"`) or a web colour name in lower case (`fill aliceblue`).
  A number has no quotes (`strokeWidth 2`).
- `bold true` makes text bold and `italic true` slants it. `fontStyle` adds up numbers for the rest:
  underline 4, strike-through 8.
- `bodyFill` colours a swimlane's or a frame's body. `kindText false` leaves out a kind's label.
- `labelAt` is `start`, `middle` or `end` on a line. `edgeStyle` is `none` (straight),
  `perpendicular` or `orthogonalEdgeStyle` (right angles).
- A key one or two letters from a known one (`colour`) is a warning. Any other unknown key is kept
  and does nothing.
- Line ends: `classic block open async diamond oval box cross none ERone ERmandOne ERzeroToOne
ERmany ERoneToMany ERzeroToMany` and more. `endFill false` makes an end hollow.
- Every built-in theme styles the tags `grey red orange yellow green teal blue purple pink`, so
  `tag "blue"` is all an element or a line needs. `tag "external"` gets a grey look, except
  in the theme `drawio`.

Base shapes for `shape`: `rect rounded ellipse circle rhombus triangle hexagon octagon cylinder
parallelogram trapezoid document cloud actor person note card step arrow process stadium cube
swimlane folder queue interface text image invisible bar frame module lifeline port delay display
stored internal tape drum documents papertape manualinput manual merge extract collate sort
offline parallel bracket cardfile looplimit table row category arc pushpin`. A library's shape is
`alias:shape` (`shape c4:database`).

A kind of your own is built on another kind, or on `relationship` for a kind of line. Its block
takes a style block's keys, and `compartment name` for a compartment of its own. A title in quotes
is drawn over the lines (`compartment risk "Risks"`). `{ keepEmpty true }` draws the compartment
without lines too, and `{ placement corner }` puts its lines in a box in the top right corner,
where it takes no title:

```diadraw
kind phase = process {
  shape ellipse
  fill "#fef3c7"
  compartment risk
}
kind weak = relationship {
  dashed true
}

model {
  draft = phase "Draft" risk "high"
  review = phase "In review"
  draft -[weak]-> review
}
```

A style block or a selector for a kind reaches the kinds built on it: `style process { … }` and
`include process` pick the phases too.

A theme of your own extends another. Its entries and its `style` rules each take a line:

```diadraw
theme brand extends dark {
  background "#101418"
  style person { fill "#08427b" }
}
theme brand

model {
  user = person "User"
}
```

## Libraries

Each built-in library is read only when a document imports it. `diadraw lib` installs others;
see `docs/libraries.md`, published at <https://nullptr-soft.github.io/diadraw/libraries/>.

- `plantuml-aws` and `plantuml-gcp` are retired for `aws` and `gcp`.
- draw.io's stencil sets (`drawio-<set>`) are not shipped. Point `$DIADRAW_DRAWIO` (or
  `setFileSystem(fs, { drawio })` in WebAssembly) at a folder of converted sets (`index.json.gz`
  and `sets/`, such as a repository clone's `assets/drawio/`) to use them.
