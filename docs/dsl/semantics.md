# Semantics

| Syntax                                | Model                                                                                                    |
| ------------------------------------- | -------------------------------------------------------------------------------------------------------- |
| `model "Shop" description "…"`        | `model.title` and `model.description`: what the model is called and what it is about                     |
| `web = container "Web app"` in `shop` | element `shop.web`, kind `container`, label `Web app` (the `name` field), parent `shop`                  |
| no label                              | the label is the element's name, `web`                                                                   |
| `description`                         | the element or relationship field of the same name                                                       |
| `classifier`, `tag`                   | the lists `classifiers` and `tags`, in the order written                                                 |
| `prop "k" "v"`                        | the element's or relationship's properties                                                               |
| `a -> b "label"`                      | relationship with id `a->b` (`a->b#2`, `#3`, … for repeats)                                              |
| `pay = a -> b`                        | relationship with the explicit id `pay`                                                                  |
| `a.http -> b`                         | `http = port` in `a`: the line ends at that port, on `a`'s edge (see [Ports](ports-and-groups.md#ports)) |
| `group "Build" { … }`                 | a group; elements inside get `group` set                                                                 |
| `view v of shop`                      | view scoped to the children of `shop`                                                                    |
| `include *`                           | every element in scope; no `include` is `*`, or in a scenario's view every participant                   |
| `include **`                          | in `view … of x`: `*`, `x` as an outline, and the elements with a line into `x`                          |
| `include container tag "x"`           | the elements in scope of that kind with that tag (`kind:container tag:x`)                                |
| `layout …`                            | the view's algorithm, direction and spacing (default `layered`)                                          |
| `layout of api direction right`       | `DirectionHint`: `api`'s children, and theirs, flow right (layered views)                                |
| `pin a below b`                       | `PinHint` with placement `Below`                                                                         |
| `pin a at 10, 20 size 120, 60`        | `PinAtHint` with position and optional size (freeform opt-in)                                            |
| `route a -> b via 1, 2 from … to …`   | `RouteHint`: bend points, exit and entry (0–1 of the box)                                                |
| `size a 200, 80`                      | `SizeHint`: the element's size in this view, kept by every layout; the least a container takes (below)   |
| `rotate a 30`                         | `RotateHint`: turned 30° clockwise about its centre (leaves only)                                        |
| `connector "A" a -> b`                | `ConnectorHint`: the line drawn as a pair of connectors, or off-page at one end                          |
| `align a b horizontally`              | `AlignHint` (axis defaults to horizontal)                                                                |
| `order a b c`                         | `OrderHint`; in a sequence, the lifelines' order                                                         |
| `login = scenario "Log in" { … }`     | `model.scenarios[]`: `{ id, name, steps }`; in an element, the id is `shop.login`                        |
| `view v of login`                     | `view.scenario`: the view draws the scenario as a sequence diagram, or on the boxes                      |
| `theme dark`                          | `model.theme` (in a view: `view.theme`)                                                                  |
| `notation er:chen`                    | `view.notation`                                                                                          |
| `theme brand extends dark { … }`      | `model.themes[]`: `{ name, extends?, …keys, nodes? }`                                                    |
| `kind phase = process { … }`          | `model.kinds[]`: `{ name, base?, shape?, style?, compartments? }`                                        |
| `attribute "x"` under an element      | a line of the element's compartment `attribute`: `compartments[]`: `{ name, lines }`                     |
| `style container { fill "#438dd5" }`  | `model.styles[]`: `{ target: 'elements', kind, tag?, style }`                                            |
| `note n "x" right of a`               | decoration `{ kind: 'note', name: 'n', placement: 'right-of' }`                                          |
| `box "x" around a b`                  | decoration `{ kind: 'box', around: [a, b] }`                                                             |
| `legend below a`                      | decoration `{ kind: 'legend', placement: 'below', reference: a }`                                        |
| `memo -> a`                           | decoration `{ kind: 'arrow', from: { id: 'memo', decoration: true }, to: { id: a } }`                    |

A kind's name is not an id. No element, line or scenario may be named after a kind, at any level
of nesting: a built-in kind (`queue`, `decision`, …), `relationship`, `async`, `tag` (which starts a tag in a selector), a kind the file
declares, a kind an element or a line is written with, or the alias of a library the file uses
(`uml`). Each clash is an error at the name, and so is a line named after an element. Then a
word in a selector means one thing. The importers give such an element another id (`queue1`).

Element kinds are open identifiers. Any kind that is not built in or declared is accepted with a
warning; libraries add more (see below), and a document declares its own (see
[your own kinds](styles-and-themes.md#your-own-kinds)). The kind says what an element is: style blocks and themes
select by it, and the BPMN export reads it. Twelve kinds are built in, the words no library
owns (the [notation check](../guide/notation-check.md) counts `person`, `system`, `container` and
`component` as C4's). Each draws a shape of its own, which a style block's `shape` overrides:

| Kind                               | Shape      | Kind           | Shape     |
| ---------------------------------- | ---------- | -------------- | --------- |
| `person`                           | `person`   | `start`, `end` | `stadium` |
| `system`, `container`, `component` | `rounded`  | `group`        | `rect`    |
| `database`                         | `cylinder` | `port`         | `port`    |
| `queue`                            | `queue`    |                |           |
| `process`                          | `rounded`  |                |           |
| `decision`                         | `rhombus`  |                |           |

`person`, `decision`, `start` and `end` can't contain other elements, nor can a kind built on
one of them, unless its library says it can. A port, of any kind, never can ([what can contain
other elements](ports-and-groups.md#what-can-contain-other-elements)).

A note is no element's kind: it explains one picture, so it is the view's (`note "…" right of a`,
see [decorations](decorations-and-connectors.md)), and `x = note` is an error that shows that
line. A remark that is part of the model is a kind drawn as a note: a library's, `uml:comment`
or `bpmn:annotation`, or one of your own built on the base `note` (`kind remark = note { }`).
A theme's `style note` colours the view's notes and the elements of kinds declared on note.

C4's further kinds, UML's, BPMN's, DMN's, CMMN's, ER's, the flowchart's, AWS's and Google Cloud's are their libraries', written with the alias of an `import`
line, as any library kind is:

| Library                    | Element kinds                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                |
| -------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `import "uml"`             | classifiers: `uml:class`, `uml:interface`, `uml:datatype`, `uml:enumeration`, `uml:signal`, `uml:component`, `uml:object`, `uml:part`, `uml:association`, `uml:collaboration`, `uml:collaborationuse`; packages: `uml:package`, `uml:model`, `uml:profile`, `uml:stereotype`; annotation: `uml:comment`, `uml:constraint`, `uml:generalizationset`; deployment: `uml:node`, `uml:device`, `uml:executionenvironment`, `uml:artifact`, `uml:deploymentspec`; state machines: `uml:state`, `uml:region`, `uml:initial`, `uml:final`, `uml:shallowhistory`, `uml:deephistory`, `uml:entrypoint`, `uml:exitpoint`, `uml:junction`, `uml:decision`, `uml:terminate`, `uml:fork`, `uml:join`; activities: `uml:activity`, `uml:action`, `uml:callbehavior`, `uml:sendsignal`, `uml:acceptevent`, `uml:accepttime`, `uml:objectnode`, `uml:parameternode`, `uml:inputpin`, `uml:outputpin`, `uml:flowfinal`, `uml:merge`, `uml:partition`, `uml:interruptible`, `uml:structured`, `uml:expansionregion`, `uml:expansionnode`; use cases: `uml:usecase`, `uml:actor` |
| `import "aws"`             | AWS's 302 services by category (`aws:lambda`, `aws:s3`, `aws:dynamodb`, `aws:sqs`, `aws:eks`, …, built on `database`, `queue`, `container` or `component`) and 445 resources (`aws:ec2instance`, `aws:s3bucket`, `aws:iamrole`, …, built on their service's kind); other looks as shapes (`aws:users`, `aws:internetalt1`, …); `aws:service` (fact `category`); groups `aws:cloud`, `aws:region`, `aws:availabilityzone`, `aws:account`, `aws:publicsubnet`, `aws:privatesubnet`, `aws:securitygroup`, `aws:autoscalinggroup`, … (built on `group`)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                          |
| `import "bpmn"`            | activities `bpmn:task`, `bpmn:usertask`, `bpmn:servicetask`, `bpmn:sendtask`, `bpmn:receivetask`, `bpmn:manualtask`, `bpmn:businessruletask`, `bpmn:scripttask`, `bpmn:subprocess`, `bpmn:transaction`, `bpmn:adhocsubprocess`, `bpmn:eventsubprocess`, `bpmn:callactivity`; events `bpmn:start`, `bpmn:catch`, `bpmn:throw`, `bpmn:boundary`, `bpmn:end`; gateways `bpmn:exclusive`, `bpmn:inclusive`, `bpmn:parallel`, `bpmn:complex`, `bpmn:eventbased`; data `bpmn:dataobject`, `bpmn:datainput`, `bpmn:dataoutput`, `bpmn:datastore`, `bpmn:message`; `bpmn:annotation`, `bpmn:group`, `bpmn:pool`, `bpmn:lane`; choreographies `bpmn:choreographytask`, `bpmn:subchoreography`, `bpmn:callchoreography`; conversations `bpmn:conversation`, `bpmn:subconversation`, `bpmn:callconversation`                                                                                                                                                                                                                                                            |
| `import "cmmn"`            | the case plan `cmmn:caseplan`, `cmmn:stage`, `cmmn:planfragment`; tasks `cmmn:task`, `cmmn:humantask`, `cmmn:processtask`, `cmmn:casetask`, `cmmn:decisiontask`; `cmmn:milestone`; event listeners `cmmn:eventlistener`, `cmmn:timereventlistener`, `cmmn:usereventlistener`; `cmmn:casefileitem`; sentries' `cmmn:entrycriterion`, `cmmn:exitcriterion` (`on` a plan item); `cmmn:annotation`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                               |
| `import "c4"`              | containers `c4:browserapp`, `c4:mobileapp` (built on `container`); deployment `c4:environment`, `c4:node` (fact `instances`), `c4:infrastructure`, `c4:instance` (fact `of`)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 |
| `import "dmn"`             | `dmn:decision`, `dmn:businessknowledgemodel`, `dmn:decisionservice`, `dmn:inputdata`, `dmn:knowledgesource`, `dmn:annotation`, `dmn:group`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   |
| `import "er"`              | `er:entity`, `er:attribute`, `er:relationship`, `er:associative`, `er:category`, `er:arc`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    |
| `import "gcp"`             | Google Cloud's 205 products by category (`gcp:cloudrun`, `gcp:cloudsql`, `gcp:bigquery`, `gcp:pubsub`, `gcp:gke`, …, built on `database`, `queue`, `container` or `component`); `gcp:product` (fact `category`); boundaries `gcp:cloud`, `gcp:project`, `gcp:region`, `gcp:zone`, `gcp:subnet`, `gcp:instancegroup`, `gcp:pod` (built on `group`)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                            |
| `import "flowchart" as fc` | `fc:predefined`, `fc:preparation`, `fc:manual`, `fc:auxiliary`, `fc:merge`, `fc:extract`, `fc:collate`, `fc:sort`, `fc:delay` (built on `process`); `fc:data` and, built on it, `fc:document`, `fc:documents`, `fc:manualinput`, `fc:card`, `fc:carddeck`, `fc:cardfile`, `fc:papertape`, `fc:tape`, `fc:drum`, `fc:disk`, `fc:internal`, `fc:stored`, `fc:offline`, `fc:display`; `fc:parallel`, `fc:loop`, `fc:comment`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    |

A library's kind, relationship kind, shape, theme or notation is written `alias:name`, with no
space around the colon (`uml:class`, `-[uml:inherits]->`, `shape c4:database`,
`theme acme:corporate`, `notation er:chen`). A dot joins an element's id (`shop.web`), so a name
says which it is. The old spelling with a dot, `uml.class`, is an error that shows the new one,
and so is a colon where an element goes (`a -> shop:web`), which names the dot.

They carry their drawing: a class or an object is a box with the compartments its kind declares
(see [Compartments](compartments-and-ends.md#compartments); an object's name underlined), and so are a data type, an
enumeration, a signal and a stereotype, headed by their keyword («dataType»); `uml:initial` and
`uml:junction` are dots and `uml:fork` and `uml:join` are bars, solid in the theme's text colour;
`uml:final` is a ring; a `uml:interface` is a ball, a socket or a ball in a socket with its plain
name (see [Provided and required interfaces](ports-and-groups.md#provided-and-required-interfaces)); history
states are circles with H or H*, an exit point and a flow final are crossed circles and
`uml:terminate` is a cross; a send signal action has a point and an accept event action a notch, a
time event is an hourglass and a call behavior action has a rake; a component and an artifact have
their icons, devices, execution environments and deployment specifications their keywords; input
and output pins and entry and exit points are [ports](ports-and-groups.md#ports) of the action or
the state they belong to; an n-ary association has its name underneath; pools and lanes are
swimlanes with their name down the left side, and an activity partition is a swimlane with its name
at the top. A `uml:comment` is a note that is part of the model, joined to what it explains by
`-[uml:annotates]->`; a view's `note` is a remark about one picture. An element of a UML kind that
holds others is drawn in its kind's drawing: a package as a folder with its name in the tab, a node
as a box in three dimensions, a state as a rounded box with a line under its name, an activity as a
rounded box and an interruptible or expansion region as a dashed one. Such a drawing (of any UML
kind that holds others) is unfilled so that what it holds shows: a package's tab alone takes the
`fill`, and its `bodyFill` colours the rest, under the tab, as it colours a frame's body; a
drawing without a tab (a node's box, a state's rounded box, name and all) is all body, so its
`bodyFill` colours the whole of it. One that holds nothing is drawn filled with its `fill`, and its `bodyFill` does nothing until it
holds something. Each flowchart kind draws its
symbol (`fc:tape` a tape reel, `fc:parallel` two bars without a name, `fc:comment` its text beside a
bracket, and a line drawn to it on the canvas is written `-[fc:annotates]->` from it; `fc:loop` is drawn round the steps it repeats with its begin and end limits, and
`fc:predefined`'s children are its definition, drawn only in a view of it), and a flowchart
line kind its mark (`-[fc:link]->` a zig-zag, `-[fc:transport]->` a double
arrowhead). The `er` library's entity is a table of its attributes, and its line kinds
(`-[er:relates]->`, `-[er:participates]->`, `-[er:subtype]->`) draw an end's multiplicity as a
crow's foot in place of its text (see [libraries.md](../libraries.md#built-in-libraries)).
Since the flowchart's operations are built on `process` and its media on `fc:data`,
`style process { … }` and `include fc:data` reach them all. The drawing goes by the library's name,
so `import "uml" as u` with `u:class` draws a class too. A short name such as `class` is an unknown
kind, with a warning that says which library has it.

BPMN's kinds are one per BPMN element; what BPMN draws as a marker on it is a fact the element
states (see the library's facts in [libraries.md](../libraries.md#built-in-libraries)), and its
notation is drawn from them: an event's ring by its kind and `interrupting`, its marker by
`trigger` (filled on a throw or end event), a task's icon by its kind, the markers along an
activity's bottom by `loop` and `compensation`, a choreography's bands from its `party` facts
and `initiator` (the first party's band at the top, the second's at the bottom, which is how the
BPMN import and export read and write them). `bpmn:event`, `bpmn:gateway` and `bpmn:data` are what the others are built on, so
`style bpmn:event { … }` and `include bpmn:gateway` reach every event or gateway; no element is
one of them, and declaring one is an error that lists the kinds to write. A plain `->` between
BPMN flow nodes is a sequence flow; `-[bpmn:messageflow]->`, `-[bpmn:association]->`,
`-[bpmn:dataassociation]->` and `-[bpmn:conversationlink]->` are the other lines; an
association's arrowheads are its `towards` fact (`none`, `target` or `both`). An association may
end on a named line (`note -[bpmn:association]-> pay`, a note on a sequence flow); another bpmn
line that ends on a line warns, since BPMN has none, and the export writes any line that ends on
a line as an association. An exclusive
gateway draws its X unless its style says `gatewayMarker false`.

```
import "bpmn"

model {
  review = bpmn:usertask "Review" loop parallel
  late = bpmn:boundary "2 days" on review trigger timer interrupting false
  ok = bpmn:exclusive "Approved?"
  review -> ok
}
```

The library's names before this version (`bpmn:user_task`, `bpmn:intermediate_catch_event_timer`,
`-[bpmn:message]->`, …) are errors that show what to write now: `bpmn:catch trigger timer, or
bpmn:boundary trigger timer on the activity it is on`. A style rule, a kind declaration and a
view selector take no facts, so there the error names the kind alone and says what its elements
are written as now; an old name as a `shape` says to write its elements as the kind.

Some kinds also have a size of their own, which a view's `size` line overrides: a lollipop is 24 ×
24, an actor 48 × 64 and a final node 32 × 32 (an initial node is a 28 × 28 dot, as any unnamed
circle); history states are 28 × 28, `uml:decision` and `uml:merge` 40 × 40, a pin 12 × 12 and an
entry or exit point 16 × 16. An initial node, a final node, a fork, a join, a junction, a
`uml:decision`, a `uml:merge`, a history state, a terminate, a flow final and an expansion node draw
no name unless they are given one: `begin = uml:initial` is a dot, and `begin = uml:initial "Start"`
a dot named Start.

An element with children draws as a boundary around them whatever its shape, unless it has a look of
its own under the `drawio` theme, its shape is `frame`, `lifeline` or `looplimit` (a loop, drawn
with its limits above and below them), it is of a UML kind that holds others in a drawing of its own
(above: a package, a node, a state), its shape is `octagon` or `folder` and one of its kinds gives
it (a library's, such as `cmmn:stage` and `cmmn:caseplan`, or the document's), which it keeps round
them (a folder with a square tab writes its name in the tab; another shape that a style block gives
draws the boundary), or it is a `table` whose children are all `row`s, or ports (an `er:entity` and
its `er:attribute`s), which draws them as rows under its name. Its table places and sizes a row: a
`pin`, `size` or `rotate` on one, and a `route` for a line to one, is reported as ignored, and
dragging one on the canvas does nothing. A port on a row makes the table an ordinary container, as a
row has no edge of its own for it.
A view's `size` on an element with children is the least its box takes: it is never smaller than
its children and their padding, or than its title (below), and the room it adds is on the right
and at the bottom, so they keep their place under its name. A `size` no larger than that both ways
does nothing and is reported as ignored. A container pinned in a fixed view takes its pinned box
exactly: the pin's size, or else its `size`, even one smaller than its children.
A library kind with a drawing of its own draws it in the boundary's top left corner, with the name
after it (an `aws:region`'s flag); see [libraries.md](../libraries.md#element-kinds). A boundary
without such a drawing shows the shape its element would have on its own in miniature, in its own
colours, in its top right corner: a `database`'s cylinder, a `queue`'s cylinder on its side, a style
block's `hexagon` or `cloud`, a UML class's box with its name compartment. A plain box (a `system`,
a `container`) shows none, as the boundary is one already, and nor does a shape that frames,
annotates or stands in for others (text, an image, a person, a table that holds more than rows). It
is left out where it does not fit: in a box too narrow or too short for it beside the title, or when
a child reaches into the header row. Such a boundary, and a UML kind's own drawing, is at least as
wide as its title (its name and keyword line, without the kind's text under `kindText false`) with
that miniature or its corner icon (a `uml:component`'s) beside it.

- A kind written as a shape (`a = cylinder "DB"`) or in another case (`Person`) gets a warning
  that names the kind that draws it (`database`) or the kind it misspells.
- For kinds whose outline is their meaning, a `shape` that gives them another such kind's outline
  is a warning: `style check { shape person }` for `check = decision "In stock?"`. The families
  are the person (`person`, `actor`), the decision (`rhombus`) and the start and end (`stadium`,
  `circle`, `ellipse`); within a family any shape is fine (a `start` with `shape circle`). A
  built-in library's kind draws its own look, so its outline is a family of its own unless it is
  one of these: `style paid { shape person }` for a `uml:state` is a warning too; a library read
  from disk is not checked yet. Any other kind takes any shape.

A `person` is drawn as a
stick figure with its label underneath in the theme's `labelText` colour, since the label sits on
the canvas (a style's `fontColor` overrides it, and a draw.io import's own `style` keeps draw.io's black); its fill colours the head, and the theme's
`style person { fontColor }` colours the label only when a `shape` draws the person as a filled box.

The layout algorithm is one of `layered` (the default), `tree`, `grid`, `radial`, `force`,
`fixed` and `sequence` (see the [user guide](../guide/layouts.md) for what each does). Any other name
is kept but runs the layered engine, with a warning on the `layout` line. Each part of `layout` is
optional as long as one is written: `layout direction right` and `layout spacing 60` keep the
view's default algorithm, `sequence` in a view of a scenario and `layered` in any other; the
direction's default is `down`, and without `spacing` the engine picks the room. The printer, and
so the canvas and the importers, leave the defaults out, and a view whose layout is all defaults
gets no `layout` line. A file that writes a default, `layout layered direction down`, means the
same. A `sequence` takes neither a direction nor a spacing, and either one, other than `direction down`, is a
warning there.

## A clause written twice

A clause that holds one value, written twice, gets a warning at the later one, and the last valid
value wins. The rule is the same everywhere:

- an element's or a line's `description`, `on`, `in` and `prop` of one key, and
  each fact a line's end says (a second `source` or `target` clause is a warning too, and adds
  its facts to the end's);
- a fact its library kind gives one value (all but `elements`);
- a key a `style` block, a kind's body, a theme or a decoration's look sets twice;
- the model's title and `description`, in one `model` head or across `model` blocks;
- the document's `theme`, and a view's `layout`, `theme`, `notation` and `autonumber`, and
  `direction` or `spacing` in one `layout`;
- in a view, a `pin … at`, `size`, `rotate` or `layout of` for one element, and a `route` or
  `connector` for one line.

A `size` and a `pin … at … size` for one element both size it, which is a warning too; there the
layout decides, not the order: a `fixed` layout draws the pin's size, the others the `size`.

A value its clause does not take, with its own message, does not replace a valid one written
before it: after `trigger timer` and `trigger timr` (a word the kind does not list), the event is
a timer; after `layout tree` and `layout treee` the view is laid out as a tree. The same goes for
an unknown `theme` and a library's theme or notation it does not have, a `notation` whose alias
no `import` declares, a style value its key does not take (`fontSize big`), an `on` or `in` that
names no element it can take, and a fact's value written in quotes where the kind takes a word,
or the other way round. The warning at the later clause then says to remove one. When
no value is valid, the last one is kept, as it would be on its own.

Clauses that add, rather than set, repeat freely: `tag`, `classifier`, a compartment's lines,
`qualifier`, an `elements` fact, `include` and `exclude`, and the hints that place relative to
other elements (`pin … below`, `align`, `order`).
