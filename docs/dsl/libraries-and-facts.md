# Properties, library kinds and kind facts

## Properties DiaDraw reads

`prop "key" "value"` stores any key. `drawio.id` is the id of the draw.io cell an element was
imported from, which the draw.io export gives back to it; it does not change how the element is
drawn (the `drawio` theme does, see [freeform](freeform.md)). Keys that start with `bpmn.` keep BPMN details for the
BPMN import and export round trip. Among them, until a trigger's details are facts: `bpmn.triggers`
lists what a `trigger multiple` event combines (`"message,timer"`), `bpmn.definitionIds` the ids
of its event definitions, and `bpmn.timer`, `bpmn.messageRef` and the like what each names. A
message flow names the message it carries with its `message` fact when the diagram draws the
message, and keeps `bpmn.messageRef` when it does not. `bpmn.element` says which BPMN type an
element was when its kind stands for several (`"implicitThrowEvent"` for a `bpmn:throw`,
`"dataStore"` for a `bpmn:datastore`, `"property"` for a process's property, a `bpmn:dataobject` BPMN
does not draw); a type the kind cannot be, or the key on a kind not from
the bpmn library, is a warning, and the kind's own type is written. `bpmn.multiplicity` keeps a
`multiple true` pool's bounds as `"min..max"` when they
are not 2..2 (`"0..10"`, `".."` for none), and `bpmn.attr.<name>` any other attribute, written back
as it was.
On a row imported from a draw.io Entity Relation table,
`drawio.key` is its key column's text where it says more than the row's facts (a numbered `FK1`;
the export writes it while it says the same facts as the row, and the marks of the row's facts,
`PK,FK`, otherwise), and `drawio.keyWidth` and `drawio.nameWidth`
the widths of its key and name cells; the draw.io export writes the row's cells back from them,
giving a type added since the import half of the row beside the key when the kept name width
leaves it no room, and at least a quarter of it otherwise.
They keep draw.io's look of the row; what the row is (`key true`, `alternate "AK1"`) prints as its
facts. On an imported er shape, a kept `drawio.style` follows the element on export: its
underline, dashes, double ellipse and double rhombus say what the element states.
`drawio.derived "1"` marks an element the draw.io import made
up for something draw.io draws as part of another shape (an event sub-process's start event, its
corner marker): the draw.io export leaves it out, unless a line is drawn to it.

## Models in several files

A model can be split over files. `import` reads another `.draw` file and adds what it declares to
this one, so one model can be drawn by many files and kept in one place:

```
// people.draw
model {
  customer = person "Customer"
  bank = system "Bank" tag "external"
}
```

```
// checkout.draw
import "people.draw"

model {
  shop = system "Shop"
  customer -> shop "buys from"
  shop -> bank "takes payments"
}

view checkout { include * }
```

- `import` also imports a library (`import "uml"`, see [libraries.md](../libraries.md)). A
  string that ends in `.draw` names a file, and any other string a library, so a file's path
  always ends in `.draw`. A file takes no `as`: its names are used as they are written there.
- The string is the file's path from the folder of the file that writes it, with `/` between
  folders on every system: `"people.draw"`, `"shared/people.draw"`, `"../model/people.draw"`. An
  absolute path, a URL or a `\` is an error, so a folder of files opens wherever it is checked out.
- An import brings the file's library imports, its kinds, themes and style blocks, and its model
  (elements, lines, groups and scenarios), and what the file itself imports. It does not bring
  the file's views or the `theme` it picks: each file draws its own views.
- Imported ids are used as they are written there (`customer`, not `people.customer`): the files
  share one name space. An element, a named line, a scenario, a kind or a theme declared in two
  files is an error that names the other file. Unnamed lines between the same two elements in
  two files are numbered, as in one file. Style blocks an import brings come before the file's own,
  so the file's own win where both set a key.
- Groups are not names: a `group "Backend"` in two files is two boxes labelled Backend, as two
  in one file are. An element is put into a group in the file that declares the group.
- Two files may use the same library under the same alias; one alias for two different libraries
  is an error at the `import`, and two ranges of one library a warning that says which one is read.
- A name an import brings may not be a kind of this file or of another import, nor the other way
  round: the error says which file declares which.
- Each file checks its own style blocks, against what it declares and imports. To share looks in a
  file of their own, write blocks for tags and kinds (`style tag "external" { … }`): a block there
  for an element that only its importers declare warns when that file is opened, not in the
  files that import it.
- A file imported by several of the files a document imports is read once. One that imports a
  file that imports it back, however far round, is an error that names the chain, and one
  imported twice by the same file is a warning.
- A file that cannot be read is an error at its path, and so is an error in an imported file,
  with that file's name, line and column (`people.draw:3:5: …`). Its warnings show when that file
  is opened.
- A new document has no folder yet: its imports are errors until it is saved.
- On the canvas, an imported element can be included in a view, pinned, sized, turned, routed and
  connected: those statements are written in this file. Changing what the import declares
  (renaming or deleting an imported element, editing it in the inspector, adding a child to it,
  putting an element into an imported group, editing a style block it brought) is refused with a message that names the file to open, and
  the printer never writes an imported item into this file.
- The apps read the imported files again when one changes on disk. The web app reads them from
  where the diagram was opened: the folder of a file in the desktop app, or other diagrams of the
  same name in this browser, Google Drive or OneDrive (`import "people.draw"` finds the diagram
  `people` there). A file opened in a browser on its own has no folder the page may read, so its
  imports cannot be read there. The language server reads them at every edit. A tool given a text
  with no file to read imports from (formatting a string through the C ABI, the Python bindings or
  the WebAssembly module's `parse`) reports its imports as errors and writes the `import` lines
  back as they are.
- `import` here reads a `.draw` file. Bringing a file of another format into DiaDraw (draw.io,
  PlantUML, Mermaid, …) is converting it, with the importers (see [Round-trip rules](references-and-diagnostics.md#round-trip-rules)),
  which an `import` line does not run.

## Element kinds from libraries

A library can add element kinds (its manifest's `kinds`, see [libraries.md](../libraries.md#element-kinds)).
A document names them through the library's alias, as it names its shapes:

```
import "acme-platform@^1" as acme

model {
  orders = acme:service "Orders" classifier "Go"
  events = acme:topic "Order events"
  jobs = acme:queue "Jobs" {
    worker = component "Worker"
  }
  orders -> events "publishes"
}
```

- An element of a library kind draws as the kind's shape (a library drawing or a base shape) in
  the kind's colours, unless it sets its own `shape` or `style`. With children it draws as a
  boundary labelled with its classifiers, or without any with the kind's stereotype
  (`Jobs [queue]`), as C4 kinds are, with the kind's drawing, if it has one, in the corner; a kind drawn as a `looplimit` draws as a loop round them,
  and a closed kind's children are its definition, drawn only in a view of it (see `*` under
  [Views and selectors](views-and-scenarios.md#views-and-selectors)).
- The kind is stored as written, `acme:topic`, so the model and the printed text keep it.
- A kind whose alias no `import` declares is a parse warning. A kind the library does not have is
  a warning at the kind as written, with the library's closest kind (`er:attribute2`: did you
  mean `er:attribute`?), and the element draws as a box in the default colours. The library's
  relationship kind on an element is a warning that says to write it in an arrow, and one of its
  shapes is a warning that shows how to draw it as a shape. The built-in libraries' kinds are
  checked as the text is read, in every editor; a library on disk is checked where libraries are
  resolved (by `diadraw check`, `diadraw render` and the language server). Either way the
  document still lowers.
- Library kinds are always qualified, so they never collide with built-in kinds or with each
  other.
- A view can draw a library's kinds another way with `notation`, when the library offers one
  (see [Notations](#notations)).
- A library shape that says which kind of element it draws (its `kind` in the manifest) is a kind
  too, so `db = team:store "Orders"` draws the shape, as `db = database "Orders"` with
  `style db { shape team:store }` does. The c4 library's shapes say none: they are looks
  (`style db { shape c4:database }`), and C4's elements are the built-in kinds and the library's
  own.
- A library kind the library has renamed is an error that shows the new spelling, and one that
  is only built on (`bpmn:event`) is an error that lists the kinds built on it.

### Notations

Some diagrams have more than one drawing for the same thing: an ER model can be drawn with crow's
feet, the Chen way or in IDEF1X. A library that offers several declares them (its manifest's
`notations`, see [libraries.md](../libraries.md#notations)), draws its kinds its own way by
default, and a view picks another with `notation alias:name`:

```
import "er"

view lecture {
  include *
  notation er:chen
}
```

- The notation changes how the library's kinds and relationship kinds are drawn in that view
  (shape, size, style keys, and whether a line's multiplicities draw as crow's feet or text),
  never what the model says, so two views of one model can use two
  notations. Kinds of other libraries and built-in kinds are drawn as usual.
- Some notations also draw the model's elements in other places: the `er` library's `er:chen`
  draws attributes as ovals round their entity, joined to it, and a line between two entities as
  a diamond between them; `er:idef1x` draws an entity's key attributes first, above a line; and
  `er:barker` draws a subtype inside a supertype that has no attributes, with no category set. A
  supertype with attributes keeps its table, and a subtype line that shows something of its own
  (a label, a classifier, a tag, its own style, an end clause, a style block naming it, a note
  `on` it or a line to it), cannot go inside its supertype (its subtype sits in a container the
  supertype is not in, already contains the supertype, has more than one line to a supertype,
  or is in a cycle of subtype lines) or is in a set something else needs (a note `on` it, or another
  of its lines kept drawn) stays a line; its set is then drawn with all its lines. The
  document, the outline and the inspector keep the model as written, and the canvas does not move
  a box only the notation draws (a Chen diamond). The draw.io export writes these views in the
  library's own drawing, since its cells are the model's elements and lines, and `diadraw render`
  says so in a note ([libraries.md](../libraries.md#notations)).
- A notation is always qualified by the library's alias, as its kinds and themes are. A bare
  name (`notation chen`) is an error that shows the spelling to write; an alias no `import`
  declares is a warning, and so is a notation the library does not have (from `diadraw check`,
  `diadraw render`, the language server and the editor). The view then draws the library's own
  way.
- The [notation check](../guide/notation-check.md) reads a view's `notation` only to break a tie
  between the libraries the view draws the most boxes of.
- One `notation` per view; a second is a warning and the last one wins. Without one, a view
  draws the library's own way. The editors offer the notations of the document's libraries in
  a picker for the current view.
- The draw.io importer writes `notation er:chen` on a page drawn with Chen's diamonds and ovals or
  EER's specialization circles, and `notation er:barker` on one with Barker's nested subtypes,
  when nothing on the page belongs to another notation (see
  [libraries](../libraries.md#built-in-libraries)); a Chen oval keeps its draw.io place as a `pin`,
  and an EER circle is a category set (see
  [Category sets and exclusive arcs](ports-and-groups.md#category-sets-and-exclusive-arcs)).

## Kind facts

A library kind can declare facts: clauses its elements (or lines) state about themselves, such as
what starts an event or whether a flow is the default one. A fact is written as its name and one
value after the declaration, as the other clauses are:

```
import "team-flows@^1" as flow

model {
  buyer = person
  seller = person
  paid = flow:event "Paid" trigger message
  review = flow:task "Review" loop standard
  late = flow:event "2 days" on review trigger timer interrupting false
  done = flow:end "Done"
  deal = flow:exchange "Deal" party buyer party seller initiator buyer
  review -> paid "rework" condition "missing items"
  review -> done default true
}
```

`team-flows` is the manifest example in [libraries.md](../libraries.md#facts).

| A fact's type | Written as                                 | Example                     |
| ------------- | ------------------------------------------ | --------------------------- |
| values        | one of the words the kind lists            | `trigger message`           |
| `bool`        | `true` or `false`                          | `interrupting false`        |
| `text`        | a text in quotes                           | `condition "missing items"` |
| `element`     | an element, named as a line's end names it | `initiator buyer`           |
| `elements`    | one element per clause; the clause repeats | `party buyer party seller`  |

- The kind's manifest says which facts it has, and of which type
  ([libraries.md](../libraries.md#facts)). An element of a kind built on a library kind (a declared
  kind, or a library shape that draws a kind) has that kind's facts too.
- A line with no kind (`->` or `<->`) takes the line facts of the library its source element's
  kind comes from (the manifest's `plainRelationship`), so `review -> done default true` says the
  flow is the default one. A line of a library kind (`-[flow:message]->`) has that kind's.
- A fact the kind does not declare, a value it does not take, a word where it takes a text (or
  the other way round) are warnings that list what the kind takes; the element still lowers. A
  fact that takes one value written twice is a warning, and the last value the kind takes counts
  (see [A clause written twice](semantics.md#a-clause-written-twice)). An element a fact names
  that is not in the model is an error, and so is a fact's name at the end of its line without
  a value. The facts of a library on disk are checked by the editor, `diadraw check` and
  `render`, as its kinds are.
- A fact that is not set has the kind's default, if the manifest gives one.
- Clauses may go on lines of their own indented under the declaration's head, several to a line
  (`party buyer party seller`). A line that is not indented is a statement of its own: `b person`
  there is a declaration missing its `=`, and the error says so. Indented, `b person` is a fact;
  when the kind's facts are known and none is close to `b`, it too is reported as a declaration
  missing its `=`. A fact keeps
  its place when it is edited, and the printer writes facts after `on` and before tags and `in`.
- A fact whose value is a word or a name goes before an `in` on the same line, whose list of
  groups would take its words as groups: `a = er:attribute "a" key true in g`. A text fact ends
  the list, as a compartment's line does. Written after it, it is an error that says so:
  `` `key` is a fact of er:attribute: write it before `in` ``. On a line, a fact goes on the head
  or on a line indented under it, not after `source` or `target`, whose facts run to the end of
  their line:
  `` `identifying` is a fact of the line: write it before `source`, or on a line indented under
the line's head ``.
  An edit that adds a fact puts it before the `in`, and completion offers no fact after `in`.
- A text fact reads like a compartment's line (`alternate "AK1"`). On an element it is the fact
  when the kind declares a fact of that name; otherwise the compartment's line when the kind has
  that compartment, its own or one of a library's the host passed; otherwise a fact when the kind
  declares facts, so a misspelt `alternat "AK1"` is a warning that asks `did you mean alternate?`
  and lists the kind's compartments too. A kind of a library the parser was not given (a binding
  that parses without its host's libraries) keeps the compartment's line.
  A line has no compartments, so there it is a fact, unless the word is a compartment's and not
  a fact of the line, which is the error that says compartments belong to elements. A library
  never gives a kind a fact and a compartment of one name, counting the kinds it is built on, and
  a document's kind that declares a compartment named as a fact of its base is a warning.
- Facts are not looks: no fact may have a style key's name, an element's or a line's, and a
  style key written as a clause (`fill "#fde68a"`, or `fill` alone) is the error that says to
  write a style rule.
- A fact is written as a clause, not as a property: `prop "trigger" "timer"` on a kind of a
  built-in library that declares `trigger` is a warning that shows the clause.
- An element fact names an element from the innermost scope out, as `on` does. Renaming the
  element rewrites the fact, and removing it removes it from the fact. This holds for a library
  on disk too where the host passes its libraries to the parser, as the editors, the language
  server, MCP and the CLI do.
- The inspector shows the facts in a Facts field, one `name value` clause per line, with what the
  kind declares under it, and under an element's Facts field a pop-up for each fact of its kind
  that names one element, which sets that fact's line: the other elements, or for a
  `c4:instance`'s `of` the systems, containers, databases and queues (the kinds it can be an
  instance of). Completion after `of` (or another such fact's name) offers the same elements.
- In model JSON, an element's or a line's `facts` is a list of `{ "name", "values", "valueKind" }`,
  `valueKind` being `text` or `element` and absent for a word.
