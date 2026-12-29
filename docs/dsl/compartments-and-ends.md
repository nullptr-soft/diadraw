# Compartments, ends and `on`

The lines in an element's compartments, what a line says about its ends and the element a
boundary event is attached to are clauses of the language, so the editor checks them, completes
them and renames what they name:

| Clause              | On           | What it says                                                                    |
| ------------------- | ------------ | ------------------------------------------------------------------------------- |
| `<compartment> "…"` | element      | one line of the compartment that word names; repeats                            |
| `source …`          | relationship | its source end: a role and the end's facts (see [a line's ends](#a-lines-ends)) |
| `target …`          | relationship | its target end, the same way                                                    |
| `on <element>`      | element      | the element or line this one is attached to, such as a boundary event's task    |
| `in <group> …`      | both         | the groups this one belongs to without being drawn inside them                  |

```
import "uml"

model {
  order = uml:class "Order" classifier "entity"
    attribute "id: UUID"
    attribute "total: Money"
    method "place()"
    method "cancel()"
  first = uml:object "first: Order"
    slot "id = 42"
  paid = uml:state "Paid"
    behavior "entry / notify()"
  line = uml:class "OrderLine"
  order -[uml:associates]-> line
    source "order" multiplicity "1" composite qualifier "id: UUID"
    target "lines" multiplicity "1..*" navigable
}
```

## Compartments

A kind declares the compartments its elements draw, in order, and the word that adds a line to
each is the compartment's name. The `uml` library's kinds declare these:

| Kind              | Compartments, in drawing order                                                                    |
| ----------------- | ------------------------------------------------------------------------------------------------- |
| `uml:class`       | `parameter` (template parameters, in a dashed box in the top right corner), `attribute`, `method` |
| `uml:object`      | `slot`                                                                                            |
| `uml:interface`   | `attribute`, `method`                                                                             |
| `uml:datatype`    | `attribute`, `method`                                                                             |
| `uml:enumeration` | `literal`, `attribute`, `method`                                                                  |
| `uml:signal`      | `attribute`                                                                                       |
| `uml:stereotype`  | `attribute`                                                                                       |
| `uml:state`       | `behavior` (entry, do, exit and internal transitions)                                             |
| `uml:usecase`     | `extension`, headed "extension points"                                                            |

A document's kind declares its own with `compartment name` (see [your own kinds](styles-and-themes.md#your-own-kinds)),
after those of the kind it is built on, and a library's kind with `compartments` in its manifest
(see [libraries.md](../libraries.md#element-kinds)):

```
kind requirement = process {
  compartment risk
  compartment verify
}

model {
  login = requirement "Log in" risk "high" verify "by test"
}
```

- A compartment's lines are free text, which DiaDraw draws and does not read. A line is not
  something another relationship can point at: a part or a nested state that other things connect
  to is a child element.
- Clauses may go on lines of their own indented under the declaration's head, as above. Each
  compartment's lines keep the order they are written in, and the kind's order is the drawing's.
- An element is drawn as a box of compartments when it has a line in one, or when its kind draws
  one even empty: a `uml:class`, a `uml:datatype`, a `uml:signal` and a `uml:stereotype` always
  show their attribute compartment, a `uml:enumeration` its literals and a `uml:object` its
  slots. A `uml:state` keeps its rounded corners; a `uml:interface` with operations is a box, and
  without them a lollipop.
- A word its kind has no compartment for is an error that says which it has, or which clause was
  meant (`tech "Go"` on a container: did you mean classifier?), and the line is dropped. The core
  knows the built-in kinds, the kinds a document declares and the built-in libraries' kinds; a
  library on disk is checked by the apps and `diadraw check`, which report its kinds' lines as
  errors too. The lines of a kind nobody knows are kept, after the unknown kind's warning.
- A compartment cannot be named after another clause (`classifier`, `shape`, `tag`,
  `description`, `style`, `prop`, `multiplicity`, `on`, `source`, `target`) or an end's fact
  (`navigable`, `not`, `composite`, `shared`, `owned`, `qualifier`), a word that starts a
  statement (`group`, `use`, `import`, `model`, `view`, `theme`, `kind`), `compartment`, or an element style
  key (`fill`, …, the keys [freeform diagrams](freeform.md) list, and `abstract`,
  `interface`, `aspect`, `horizontal`, `whiteSpace`, `iconBackground`, `side`), since each reads
  as itself on a line of its own. A kind that redeclares a compartment of its base gets a warning.
- A line has no compartments: a compartment's word on a line is an error.

## `on`

- `on` names an element as a line's end does, from the innermost scope out, declared before or
  after, on the same line as `on`. It says what the element belongs to, not where it is drawn: a
  view still places it. It cannot name the element itself, what it contains, or an element
  attached to it in turn. Removing the element removes what is attached to it, and renaming it
  rewrites the `on`.
  Compartment lines and `on` belong to elements, and `source` and `target` to lines; written on
  the other, each is an error.
- The PlantUML importer writes class members as `attribute` and `method` lines (an object's as
  `slot`, an enumeration's values as `literal`), multiplicities as ends, and stereotypes as
  classifiers. The draw.io importer writes a class box's rows (draw.io's stacked list with a UML
  member, a divider or a «keyword» header) the same way, and its exporter writes them back as
  rows. Members of a kind without compartments (`class Dev <<device>> { … }`) are dropped with a
  note. draw.io's class box has two sections, so the export leaves out a kind's other
  compartments (a class's `parameter`, an enumeration's `attribute`, a state's `behavior`). The
  BPMN importer writes a boundary event's `attachedToRef` as `on`, and the BPMN export writes `on`
  back as `attachedToRef`. The CMMN importer writes an entry or exit criterion as `on` its plan
  item.
- `in` is described under [Belonging to groups: `in`](ports-and-groups.md#belonging-to-groups-in).
- The property keys these replace, `uml.attributes`, `uml.methods`, `uml.sourceMultiplicity`,
  `uml.targetMultiplicity`, `bpmn.attachedTo` and `bpmn.attachedToRef`, are errors that show the
  clause to write.
- So are the BPMN keys that the bpmn library's kinds and facts replaced, each showing what to
  write: `bpmn.type` (the kind), `bpmn.loop` and `bpmn.loopType` (`loop parallel`),
  `bpmn.eventDefinitions` (`trigger timer`), `bpmn.parallelMultiple`, `bpmn.isInterrupting` and
  `bpmn.cancelActivity` (`interrupting false`), `bpmn.isForCompensation`, `bpmn.triggeredByEvent`
  (`bpmn:eventsubprocess`), `bpmn.instantiate`, `bpmn.eventGatewayType` (`parallel true`),
  `bpmn.isCollection`, `bpmn.initiatingParticipantRef` (`initiator`), `bpmn.default`, and on a
  line `bpmn.isDefault` (`default true`), `bpmn.condition` (`condition "approved"`) and
  `bpmn.associationDirection` (`towards target`). A conditional event's `bpmn.condition` stays a
  property: it is what the event's trigger names. On a bpmn kind that has no such fact the
  error says to remove the key, except an ad-hoc sub-process's or a transaction's
  `bpmn.triggeredByEvent "true"`, a BPMN attribute no fact holds, which is kept as
  `prop "bpmn.attr.triggeredByEvent"`, as the BPMN import keeps it. A kept `bpmn.attr.<name>`
  is the same error where a fact of the item's kind says that attribute on its BPMN type (a
  start's `isInterrupting`, a gateway's `default`, an association's `associationDirection`), so a
  fact has one spelling. It is also an error where the export writes the attribute itself: from
  the property the error shows (`id` on any item, a pool's `processRef`, a call activity's
  `calledElement`, a data object reference's `dataObjectRef`, a message flow's `messageRef`
  unless its `message` fact says it), or from the item (`name`, which the error shows as the
  name or the line's label, a line's `sourceRef` and `targetRef`, a group's `categoryValueRef`,
  also as `prop "bpmn.<name>"`). A message flow's `prop "bpmn.messageRef"` beside its
  `message` fact is an error too. An attribute of the BPMN schema (`implementation`,
  `messageRef`, `startQuantity`…) that the export writes back out from `prop "bpmn.<name>"` has
  that one spelling, as the import writes it (a send task's `prop "bpmn.messageRef"`), and its
  `bpmn.attr.<name>` is an error that shows it. A vendor's attribute, one whose key is retired,
  and one the export reads for something else (an event's `messageRef`, its message
  definition's; `isExecutable`, a pool's process's) stay `bpmn.attr.<name>`, as the import
  keeps them. A data association has no name in BPMN, so its label is not written. These rules
  hold on elements of kinds from no library too, by the BPMN type the export gives them (a
  `group` and a kind declared on it are a group), without the fact rules. A plain line's type
  comes from its ends at export, so its `name`, in either spelling, is only removed. The
  unprefixed `prop "bpmn.isExecutable"` off a pool, and an event's `prop "bpmn.messageRef"`
  without a message trigger (a `trigger message`, or a `trigger multiple` or
  `parallelmultiple` whose comma-separated `bpmn.triggers` lists message or lists nothing), are
  errors that show the kept spelling, or `trigger message` for an event of a bpmn kind that
  writes no trigger.

## Lines on lines

A line that has a name can be named where an element is: in an element's `on`, and as another line's
end. A UML association class and a note about a line sit `on` it, and a dependency can end on it:

```
import "uml"

model {
  student = uml:class "Student"
  course = uml:class "Course"
  enrol = student -[uml:associates]-> course "enrols in"
  enrolment = uml:class "Enrolment" on enrol
    attribute "grade: Grade"
  rule = uml:comment "Closes at week 3" on enrol
  audit = uml:class "Audit"
  audit -[uml:depends]-> enrol
}
```

- Only a line declared with a name (`enrol = …`) can be named, and by that name alone: a line
  declared in an element's block is still `enrol`, not the block's path. A line without a name has
  none to write, so give it one first. An element's name wins over a line's of the same name. The
  line may be declared before or after what names it.
- What is `on` a line is drawn with a dashed link from its edge to the middle of the line, as UML
  draws an association class and a note's anchor. A line that ends on a line is drawn to the middle
  of it as a line of its own, with its arrowhead. So a note about a line is written `on` it.
- A line cannot end on itself, or on a line that ends on it in turn.
- A view draws the link, or the line on a line, when it shows both the line and the other end.
- Removing a line removes the lines that end on it, as removing an element removes the lines that
  touch it. An element on it stays, on nothing. An element `on` an element (a boundary event)
  belongs to it and goes with it, but a class or a note on a line has members and text of its own,
  which removing a line should not take. Renaming the line rewrites what names it, and a line that
  something names keeps a name.
- The draw.io importer reads the first dashed, arrowless, unlabelled edge from a shape to an edge
  as `on`, and any other edge whose end is an edge as a line on that line. The export writes both
  back as edges.

## A line's ends

`source` and `target` say what a line says about each of its ends, as UML says it of an
association's ends. The keyword takes an optional role, then the end's facts, in any order, all on
the keyword's line:

| Fact               | Says                                                                | Drawn                                                          |
| ------------------ | ------------------------------------------------------------------- | -------------------------------------------------------------- |
| `"role"`           | the role the end's element plays, right after the keyword           | beside the end                                                 |
| `multiplicity "…"` | how many there are at the end: `1`, `0..1`, `1..*`                  | beside the end, across the line; a crow's foot on an `er` line |
| `navigable`        | the other end reaches this one                                      | an open arrowhead                                              |
| `not navigable`    | it does not                                                         | a cross                                                        |
| `composite`        | the end's element is the whole, and owns the parts at the other end | a filled diamond                                               |
| `shared`           | the end's element holds the other, which lives on its own           | a hollow diamond                                               |
| `owned`            | the end is owned by the element at the other end                    | a dot                                                          |
| `qualifier "…"`    | a key that picks the other end's element; repeats                   | a box against the end's element                                |

- `composite` and `shared` go on the whole's end, where the diamond is drawn, and a qualifier on
  the end whose box it is drawn against. The text says what the reader sees; an importer or
  exporter for a UML tool, whose metamodel keeps aggregation on the other end, translates.
- An end's diamond, arrowhead or cross is part of the line's look, as its kind's drawing is: it
  goes over the kind's look and the theme, and under the style blocks that name the line, so
  `style pay { startArrow none }` still takes it off. An end that says nothing of navigability
  or aggregation keeps the arrowhead the line's look gives it.
- An end is written once, with all its facts. A fact said twice is a warning, and so is an end
  that says nothing or an empty text (`multiplicity ""`); `composite` with `shared`, or `navigable`
  with `not navigable`, is an error. In each case the last one wins.
- A fact cut short (`multiplicity` without its text, `not` without `navigable`), a misspelt one, a
  role written after the facts, or a fact without its end (`a -> b composite`) is an error that
  shows what to write.
- `navigable` has two spellings because an end has three states: it says nothing (the line's look
  decides), it is navigable (an arrowhead), or it is not (a cross). `not navigable` is UML's own
  word for the third, and `not` takes nothing else.
- The facts end with the keyword's line, so the next line always starts a clause or a statement of
  its own. `source` and `target` are names elsewhere: a line that starts with either and is not
  indented under a line starts a declaration or a line of its own (`source = queue "In"`,
  `target -> db`).
- The uml library's `uml:associates` is an association, drawn as a plain line. `uml:composes` and
  `uml:aggregates` are associations whose source end is preset to `composite` or `shared`: what
  `a -[uml:composes]-> b` says is what `a -[uml:associates]-> b source composite` says. A line's own
  facts go over its kind's, with a warning when one contradicts a built-in library's kind
  (`-[uml:composes]-> … source shared`), and a library declares the ends its kinds preset in
  their manifest's `ends` (see [libraries](../libraries.md#the-manifest)).
- `<->` draws an arrowhead at each end and says nothing about the ends; on an association, say
  which end the other reaches with `navigable`.
- `print` writes each end that says something on a line of its own under the line's head, its
  facts in the order of the table.
- The old `multiplicity "src" "tgt"` on a line is an error that shows the ends to write
  (`source multiplicity "1" target multiplicity "*"`); its values are still read, so the drawing
  stays while the file is fixed. Changing an end in the inspector writes both ends in its place.
- The draw.io importer reads a line as a `uml:associates` with ends when it has a diamond or a
  cross at an end, or a multiplicity in a label at one of its ends and no arrowhead but an open
  one (numbered steps on a flowchart's arrows stay labels). A filled diamond is `composite`, a
  hollow one `shared`, a cross `not navigable`, an open arrowhead `navigable`, and a label at the
  end, the line's own label among them as draw.io's UML templates place it, is the end's
  multiplicity, or else its role. The arrowheads the ends read are then the ends' to say, so the
  line's style blocks keep only those no end reads (a classic one, say, written out where draw.io
  draws it by default). An end later made to say its navigability or aggregation where those blocks
  still set another arrowhead, or a diamond's fill, is warned, since the line's blocks win.
  The draw.io export writes the ends back as arrowheads, over an imported line's draw.io style,
  and as labels at the ends.
- The PlantUML importer reads a class diagram's associations the same way: `*--`, `o--`, `x--`
  and `-->` and `--` between class boxes (classes, objects, data types, enumerations, signals
  and stereotypes), or with a multiplicity, are `uml:associates` with ends.
- On a page of draw.io's Entity Relation palette, the importer reads crow's feet
  (`ERmandOne`, `ERone`, `ERzeroToOne`, `ERoneToMany`, `ERzeroToMany`, `ERmany`) and Chen's end
  labels (`1`, `N`, `M`, `(1,1)`) as the multiplicities of `er:relates` and `er:participates`
  lines instead (see [libraries](../libraries.md#built-in-libraries)); the export writes no label for
  a multiplicity its crow's foot already draws, and redraws the crow's foot of an end edited since.
