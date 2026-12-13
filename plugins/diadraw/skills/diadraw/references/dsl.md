# DiaDraw DSL cheat sheet

A summary of `docs/dsl.md` in the DiaDraw repository, which is the full reference.

## File structure

```
use "c4@^1" as c4                  // optional: shape libraries
theme dark                          // optional: default | dark | mono | your own
style container { fill "#438dd5" }  // optional: shared looks
model { … }                         // elements, relationships and scenarios, declared once
view name [of parent|scenario] { … } // one or more views of the model
```

Comments are `//` and `/* … */`. Whitespace is free; statements need no separators.

## Elements

```
name = kind "Label" [classifier "…"] [on other] [fact value]… [in group…] [tag "…"] [description "…"] [prop "k" "v"]…
       [<compartment> "…"]… [{ children }]
```

- An element's look is a style block that names it: `style name { shape cylinder fill "#fff" }`.
  `shape` or `style "…"` on the declaration is an error (only draw.io imports, which carry
  `prop "drawio.id"`, keep them inline; their shared looks are `style tag "…"` blocks that
  the import writes).

- Built-in kinds: `person system container component database queue process decision start end
note group port`. A library's names are written `alias:name` (`uml:class`, `-[uml:inherits]->`,
  `shape c4:database`, `notation er:chen`); a dot only joins an element's id (`shop.web`). The
  old `uml.class` is an error that shows the new spelling, and a colon where an element goes
  (`a -> shop:web`) is an error that names the dot. More C4 kinds come from
  `use "c4@^1" as c4`: `c4:browserapp c4:mobileapp` (containers) and, for deployment,
  `c4:environment c4:node` (fact `instances`) `c4:infrastructure c4:instance` (fact `of`, what it is
  an instance of; it takes that element's lines between instances in one environment).
  AWS's services and resources are `use "aws@^1" as aws` (`aws:lambda aws:s3 aws:dynamodb aws:sqs
aws:ec2instance aws:iamrole`, …; groups `aws:cloud aws:region aws:availabilityzone aws:account
aws:publicsubnet aws:privatesubnet aws:securitygroup`, …), and Google Cloud's products
  `use "gcp@^1" as gcp` (`gcp:cloudrun gcp:cloudsql gcp:bigquery gcp:pubsub gcp:gke`, …; boundaries
  `gcp:cloud gcp:project gcp:region gcp:zone gcp:subnet`, …); both draw the vendor's icon and
  their kind's label (`[AWS Lambda]`) under the name. UML's, BPMN's and ER's kinds are their libraries': with `use "uml@^1" as uml`, classifiers
  `uml:class interface datatype enumeration signal component object part association
collaboration collaborationuse`, packages `uml:package model profile stereotype`, annotation
  `uml:comment constraint generalizationset`, deployment `uml:node device executionenvironment
artifact deploymentspec`, state machines `uml:state region initial final shallowhistory
deephistory entrypoint exitpoint junction decision terminate fork join`, activities
  `uml:activity action callbehavior sendsignal acceptevent accepttime objectnode parameternode
inputpin outputpin flowfinal merge partition interruptible structured expansionregion
expansionnode` and use cases `uml:usecase actor`; one kind per BPMN element (`bpmn:task usertask servicetask sendtask
receivetask manualtask businessruletask scripttask subprocess transaction adhocsubprocess
eventsubprocess callactivity start catch throw boundary end exclusive inclusive parallel complex
eventbased dataobject datainput dataoutput datastore message annotation group pool lane
choreographytask subchoreography callchoreography conversation subconversation callconversation`)
  with `use "bpmn@^1" as bpmn`, where `bpmn:event`, `bpmn:gateway` and `bpmn:data` are only built on;
  `er:entity er:attribute er:relationship er:associative er:category er:arc` with
  `use "er@^1" as er`. Flowchart
  symbols come from `use "flowchart@^1" as fc`: `fc:data` and the media built on it (`fc:document
fc:documents fc:manualinput fc:card fc:carddeck fc:cardfile fc:papertape fc:tape fc:drum fc:disk
fc:internal fc:stored fc:offline fc:display`), the operations built on `process` (`fc:predefined
fc:preparation fc:manual fc:auxiliary fc:merge fc:extract fc:collate fc:sort fc:delay`),
  `fc:parallel fc:loop fc:comment` (a loop's children are its body, drawn between its limits; a
  predefined process's its definition, drawn only in `view … of` it), and the line kinds `-[fc:transport]-> -[fc:link]->
-[fc:deferred]-> -[fc:jump]-> -[fc:annotates]->`; `process decision start end` stay built in.
  Other kinds are accepted with a warning.
- Without a label the name is the identifier, or the kind's label alone for a kind that draws
  one (`fn = aws:lambda` shows `AWS Lambda`). A classifier on such a kind writes `[Cloud SQL: PostgreSQL 15]`.
- `tag` is repeatable and drives `style tag "…"` blocks; `external` gets a grey look.
- Children go in `{ … }` and draw inside their parent as a boundary; a `table` (`er:entity`)
  draws `row` children (`er:attribute`) as rows under its name instead.
- A line in a compartment is its compartment's word and the text: `attribute "id: UUID"`,
  `method "pay()"`, `literal "RED"`. The kind declares which compartments it has (`uml:class`:
  `parameter attribute method`; `uml:object`: `slot`; `uml:interface` and `uml:datatype`:
  `attribute method`; `uml:enumeration`: `literal attribute method`; `uml:signal` and
  `uml:stereotype`: `attribute`; `uml:usecase`: `extension`;
  `uml:state`: `behavior`; a built-in kind and the `er` kinds have none: an entity's attributes
  are elements inside it), and a word it does not declare is an error.
  Lines may go on lines of their own after the head. A kind of your own declares them with
  `compartment name` in its body. `on task` names the element this one is attached to, such as a
  BPMN boundary event's task (it does not place it), or a named line it sits on, such as a UML
  association class's association (`on enrol`), drawn with a dashed link.
- `in finance europe` names the groups an element or a line belongs to without being drawn inside
  them: activity partitions, interruptible regions, generalization sets. In a `layered` view a
  group drawn as `swimlane` is a lane (two lanes that share a member make a grid), and any other
  group is a box around its members. BPMN flow nodes stay in their `bpmn:pool` and say
  `in <lane>` after their facts; a `bpmn:lane` owns only its child lanes.
- A library kind may declare facts, written as `name value` clauses after the head:
  `late = flow:event "2 days" trigger timer interrupting false`. A value is a word the kind lists,
  `true`/`false`, a text in quotes or an element; an `elements` fact repeats (`party a party b`).
  Facts may go on lines of their own after the head, but a line like `b person` is read as a
  declaration missing its `=`. A style key (`fill`, `dashed`) is never a fact: looks go in style
  rules. A fact is never written as `prop "name" "value"`. A text fact (`alternate "AK1"`) is
  read as the fact when the kind declares it, else as a compartment's line when the kind has
  that compartment, else as a fact when the kind declares facts. Facts go before `in` (which takes the names after it) and
  on a line's head, not after `source`/`target`. The diagnostics list the facts and values a
  kind takes; the `er` kinds' facts are `key true`, `foreign true`, `alternate "AK1"`,
  `identifying true` and so on.
- `group "Label" { … }` inside the model draws a dotted frame around its members without adding
  a level to their names.

Base shapes for `shape` (in a style block): `rect rounded ellipse circle rhombus triangle hexagon octagon cylinder
parallelogram trapezoid document cloud actor person note card step arrow process stadium cube
swimlane folder queue interface text image invisible bar frame module lifeline port delay display
stored internal tape drum documents papertape manualinput manual merge extract collate sort
offline parallel bracket cardfile looplimit table row category arc`. `category` and `arc` are drawn
from the lines `in` them: a category set's circle and an exclusive arc.

## Relationships

```
[name =] from -> to ["Label"] [classifier "…"] [fact value]… [tag "…"] [in group…] [prop "k" "v"]…
  [source ["role"] end-fact…]
  [target ["role"] end-fact…]
```

`source` and `target` say what the line says about each end, all on the keyword's line: a role,
then any of `multiplicity "1..*"`, `navigable`, `not navigable`, `composite`, `shared` (on the
whole's end, where the diamond is drawn), `owned` and `qualifier "key"`. `uml:composes` and
`uml:aggregates` are `uml:associates` with a composite or shared source. The old
`multiplicity "src" "tgt"` is an error.
A plain `->` takes the facts of its source kind's library (`a -> b condition "paid"`, `default
true`); a line of a library kind takes that kind's.

A line's look is a style block that names it, so name the line: `calls = a -> b` with
`style calls { dashed true }`.

| Arrow               | Drawn as                                 |
| ------------------- | ---------------------------------------- |
| `->`                | solid line, one arrowhead                |
| `<->`               | arrowheads at both ends                  |
| `->>`               | asynchronous flow (kind `async`): dashed |
| `-[uml:inherits]->` | a relationship kind, drawn its own way   |
| `<-[kind]->`        | a kind with arrowheads at both ends      |

`-->` is an error in the model (it is a sequence reply). Kinds: `async`; `uml:associates connects
inherits realizes substitutes binds composes aggregates depends requires provides imports merges
applies deploys manifests flows extension extends includes annotates transition controlflow
objectflow interrupts` (with `use "uml@^1" as uml`; the keyword dependencies draw their keyword,
`-[uml:includes]->` «include», so do not write it as a label or classifier); `bpmn:messageflow
association dataassociation conversationlink` (an association to both ends is `-[bpmn:association]-> … towards both`); declared ones (`kind weak = relationship { dashed true }`).

Ends are `a`, `parent.child` or a port `a.http` (declared as `http = port` in `a`, its side in a style rule: `style a.http { side east }`). The id is
`a->b` (`a->b#2` for a repeat) unless named. An end can also be a named line
(`enrol = a -> b`, then `audit -[uml:depends]-> enrol`), drawn to its middle; a note about a line
is written `on enrol` instead.

## Views

```
view name [of parent] {
  include * | a b c …              // default: include *
  exclude a …
  layout layered|tree|grid|radial|force|fixed|sequence [direction down|right|up|left] [spacing N]
  pin a below|above|left of|right of b
  pin a at X, Y [size W, H]        // fixed views
  align a b … [horizontally|vertically]
  order a b c …
  size a W, H
  rotate a DEG
  route a -> b [#n] via X, Y … [from EX, EY] [to NX, NY]   // fixed views; or route name
  connector "label" a -> b [#n]    // or connector "label" name: a pair of circles, or off-page when one end is left out
  theme dark
  notation er:chen                 // a library's other drawing of its kinds: er:chen, er:idef1x, er:barker
  note [name] "text" [below|above|left of|right of el | at X, Y [size W, H]] [{ key value … }]
  text [name] "text" [anchor] [{ key value … }]
  box [name] ["label"] around a b … [{ key value … }]
  legend [name] [anchor] [{ key value … }]  // a key to the kinds, tags and line kinds drawn
  autonumber                        // in a sequence view of a scenario: number the messages
}
```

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

A scenario holds the steps of a sequence diagram, in the model; a view `of` it draws them.

```
model {
  …
  login = scenario "Log in" {
    a -> b "call"          // ->  call, ->> async, --> reply
    activate b
    b --> a "reply"
    deactivate b
    alt "ok" { … } else "error" { … }   // also opt loop par critical break group,
                                        // seq strict neg assert ignore consider
    note "text" over a b   // or: note "text" left of a, note "text" right of a
    divider "Later"
    delay "5 minutes"
    ref "Logout" over a b
    sent = a -> b "send"   // a named message, for time, duration and order
    b -> new c "open"      // creates c; destroy c ends its lifeline
    destroy c
    b -> lost "ping"       // found -> b "tick"; [ -> b and b -> ] are gates
    coregion over b { … }
    continuation "Ready" over a b
    invariant "{x > 0}" over b
    got = b --> a "done"
    time "{t..t+3}" at sent
    duration "{0..13}" from sent to got
    sent before got
  }
}

view login of login {
  include a b              // optional: the lifelines' order; the others follow from the steps
  autonumber
}
```

The scenario's name is an element name: `include login` or `a -> login` is an error. A scenario
no view draws gets a view of its own. A view of a scenario with a box layout
(`layout layered direction right`) draws it on the boxes, as a C4 dynamic diagram: each message is
a numbered line (`1.`, `2.`, `3.1` inside a frame) between the elements' boxes.

## Styles

Keys, written `key value` in a block: element keys `fill stroke strokeWidth
dashed dashPattern rounded opacity fontColor fontSize fontFamily fontStyle` (bold 1, italic 2,
underline 4, strike-through 8) `lineFontStyles fontRuns align verticalAlign`, and `bodyFill` for a
swimlane's or frame's body. Relationship keys: `stroke strokeWidth dashed dashPattern double curved rounded
startArrow endArrow startFill endFill`. Line ends: `classic block open async diamond oval box
cross none ERone ERmandOne ERzeroToOne ERmany ERoneToMany ERzeroToMany` and more; `endFill false`
makes an end hollow.

Blocks (keep the theme's look, change only what they set):

```
style * { fontSize 13 }
style container { fill "#438dd5" stroke "#3c7fc0" }
style tag "legacy" { fill "#999999" dashed true }
style container tag "legacy" { … }
style relationship { endArrow open }
style relationship uml:inherits { stroke "#999999" }   // every line of that kind
style shop.db { shape cylinder }          // one element, by its id
style calls { dashed true }               // one line, by its name
```

Own theme: `theme brand extends dark { background "#101418" style person { fill "#08427b" } }`
then `theme brand`.

## Libraries

`use "c4@^1" as c4` then `style db { shape c4:database }`; `use "bpmn@^1" as bpmn` then
`check = bpmn:usertask "Check"`, with BPMN's markers as facts
(`late = bpmn:boundary "2 days" on check trigger timer`, `a -> b condition "ok"`);
`use "aws@^1" as aws` then `fn = aws:lambda "Orders"`. Built in: `c4`, `uml`, `bpmn`, `er`,
`flowchart`, `aws` (AWS's services, resources and groups), `gcp` (Google Cloud's products and
boundaries), and the PlantUML icon sets (`plantuml-azure`, `plantuml-kubernetes`, …) as shapes.
`plantuml-aws` and `plantuml-gcp` are retired for `aws` and `gcp`. Each built-in library is read
only when a document uses it. draw.io's stencil sets (`drawio-<set>`) are not shipped: point
`$DIADRAW_DRAWIO` (or `setFileSystem(fs, { drawio })` in WebAssembly) at a folder of converted sets
(`index.json.gz` and `sets/`, such as a repository clone's `assets/drawio/`) to use them. See `docs/libraries.md`.
