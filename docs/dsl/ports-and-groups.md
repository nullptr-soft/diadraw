# Ports and groups

## Ports

A port is a point on an element's edge where lines end. It is a child of the built-in kind
`port`, declared in the body of the element it sits on:

```
model {
  api = component "API" {
    http = port
    admin = port "Admin"
  }
  client = container
  client -> api.http "calls"
}
style api.http { side north }
```

- `api.http` names the port as it names any child: as a line's end, in a selector, a style block
  or a hint. Being an element, a port has the clauses an element has (a `classifier` for its type,
  tags, a description). A port outside an element, or with children of its own, is an error.
- It is drawn as a small square across its owner's edge, with its name outside, beside it, or
  inside its owner next to the port with `labelAt inside` in a style block
  (`style api.http { labelAt inside }`; `outside` is the default), where an owner whose size is
  not written grows to make room for the name (measured in the theme's default type size). A port
  labelled `""` draws no text beside it, as UML allows an unnamed port. Its
  owner stays a box: ports do not make it a [container](containers.md). A view that draws the
  owner draws its ports too, unless it excludes them (`exclude api.http`, or `exclude port` for
  all of them); a view that names a port (`include api.http`, `include port`) draws its owner with it. A port
  whose owner the view excludes, or draws only as a neighbour's outline, is left out, and a line
  to it goes to an element the view does draw, as for any child. In a sequence a port is a
  lifeline only when a step names it; named in the view alone, it stands for its owner's.
- Where it sits is presentation, so it is a style key: `side` (`north`, `south`, `east` or `west`)
  puts the port on that side, and lines to it leave and enter there; another word is a warning.
  Without `side` a port sits on the side where its first line meets its owner, or on the west side
  when it has no line. Ports on one side keep the order they are declared in, the first leftmost on
  the top and bottom sides and topmost on the left and right ones. For a line that leaves its port
  on the side the flow leaves by, or enters it on the side the flow enters by, the layered layout
  puts the elements the lines lead to in the same order where it can (the flow is the `direction` of
  the view, or of the container the port's owner is laid out in); a line at a port on another side
  is routed afterwards and does not order them. In a fixed view the order holds even where two lines
  then cross, and a `pin` on a port is how to change it. `pin api.http at X, Y` (a drag on the
  canvas writes one) moves it along its `side` to the point nearest there, or, without a `side`, to
  the nearest point of its owner's edge; the other ports keep their order around it. `order` lists
  boxes, not ports. Ports on one side are kept apart. A port with more lines than it holds 2 px
  apart grows along its side, unless its size is written (`size`, or `pin … at … size`) (see
  [Freeform diagrams](freeform.md)).
- A kind built on `port` makes ports too: `kind socket = port { … }` (whose look may say
  `labelAt inside` for all its ports), or a library's kind built
  on it. The `uml` library's pins (`uml:inputpin`, `uml:outputpin`) and `uml:entrypoint` and
  `uml:exitpoint` are such kinds, so an action with pins stays the box it is:

  ```
  import "uml"

  model {
    ship = uml:action "Ship order" {
      order = uml:inputpin "order"
      parcel = uml:outputpin "parcel"
    }
  }
  ```

  Each keeps the symbol its kind gives it (a pin's box, an entry point's circle), with its name
  where a port's goes. A port the document gives another `shape` (in a style block, or in a kind
  built on `port`) is drawn as that shape at the port's size, or its kind's, with its name where a
  port's goes too: the shape changes how the port looks, not how large it is, and a view's
  `size api.http 20, 20` is how to make it larger. (A library's kind built on `port` without a
  size holds its name, as [libraries](../libraries.md) say.) The keys that place a shape's label
  (`labelPosition`, `verticalAlign`, `spacingLeft`, …) move no port's name, so in a look that names
  a port or a kind of port they are a warning.

- The `port http north` clause it replaces is an error that shows the child to write,
  `http = port`, and the style block for its side.
- The PlantUML importer writes `port`, `portin` and `portout` inside a component as its ports.
  The draw.io importer writes a pin or an entry or exit point as a port of the shape whose edge it
  is drawn on; on no shape's edge, or holding a shape, it is a plain shape, with a note in the
  import report.

### Provided and required interfaces

UML draws an interface that an element or a port provides as a ball (a lollipop) on a line from
it, one that it requires as a socket (a half circle), and a ball in a socket where one element
gets the interface from another. DiaDraw draws them from the lines to a `uml:interface`:

```
import "uml"

model {
  shop = component "Shop" {
    pay = port
  }
  billing = component "Billing" {
    api = port
  }
  ipayment = uml:interface "IPayment"
  billing.api -[uml:provides]-> ipayment   // a ball on Billing's port
  shop.pay -[uml:requires]-> ipayment      // a socket on Shop's port, round that ball
}
```

- An interface that only `uml:provides` lines end at is a ball, one that only `uml:requires`
  lines end at is a socket, and one that both end at is a ball in a socket: the interface is one
  symbol in a view, so its providers and its requirers meet at it, as UML's channeled
  ball-and-socket draws them. Both lines are plain; a requiring line ends on the socket.
- A socket opens away from the line that requires the interface. Lines that end from one side
  share one socket; lines from another side get a socket of their own there.
- The name stays plain, under the symbol, or above it or beside it when a line ends from below.
- An interface with attributes or operations is a box of them instead, and the lines are drawn as
  UML draws them to a box: a providing line as a realization (dashed, with a hollow triangle) and
  a requiring line as a dependency (dashed, with an open arrowhead). So is one given another
  `shape`, which it is drawn as.
- These looks go over the uml library's line kinds and under a declared kind's own keys and the
  style blocks, so `kind uses = uml:requires { dashed true }`,
  `style relationship uml:requires { … }` and a line's own block still change them.
- The automatic layouts lay a requiring line out from the interface, so that a ball in a socket
  comes between the element that provides it and the one that requires it.
- A `uml:provides` or `uml:requires` line that ends at anything but an interface (the library's
  kind, or a kind declared on it), a line among them, is a warning: it has no ball or socket to
  end at.
- The draw.io importer reads draw.io's ball (`lollipop`), socket (`requiredInterface`) and ball in
  a socket (`providedRequiredInterface`) as a `uml:interface`. A plain line between one and an
  element is `uml:provides` to a ball and `uml:requires` to a socket; to a ball in a socket it
  provides from the ball's side and requires from the socket's or straight across, as the shape's
  `direction` and flips turn them. A line with arrowheads, dashed or with a «keyword» says what
  it is by those instead. Either way the line runs from the element. A socket alone, drawn in
  half the box round the ball it is for, is pinned as that whole box. It reads a line with a
  socket (`halfCircle`) or a hollow ball (`oval`) at its end as `uml:requires` or
  `uml:provides` only when it ends at an interface; at a ball or socket shape the mark says only
  that, and is not kept as the line's look; to anything else, such as a plain ellipse, the mark
  stays the line's look.
- The draw.io export writes an interface drawn as a ball back as those shapes: a ball as
  `lollipop` (with no stick), a socket as `requiredInterface` and a ball in a socket as
  `providedRequiredInterface`, turned to the side most of its lines say, since draw.io's sockets
  open one way only. Its lines are plain, except a line that the shape alone would not read back
  as its kind: one with a «keyword», or one to a ball in a socket from a side that reads as the
  other kind. It ends in draw.io's socket (`halfCircle`) or hollow ball (`oval`), which says it.
- The Mermaid and PlantUML importers read a class's lollipop, `Pay ()-- Shop` or
  `Shop --() Pay`, as an interface that the class provides, and PlantUML's half circle,
  `Pay ))-- Shop` or `Shop --(( Pay`, as one that it requires. PlantUML draws each lollipop as a
  symbol of its own; here one name is one interface, and a class declared `interface` that a
  lollipop names is that interface. In a PlantUML component diagram a line between an element
  and an interface (`() Pay`, or `interface Pay`, which it draws the same) provides it when it is
  plain, and requires it when it ends in a socket at the interface (`[Shop] -( Pay`) or is a
  dashed use towards it (`[Shop] ..> Pay`); the line runs from the element, and a `[Shop]`
  component is a `uml:component` then. A socket on any other line, or on one with
  multiplicities, is reported and left out.
- On the canvas, a line drawn between an interface and a port, or a uml class, component, part,
  node, device, execution environment or artifact, is written `-[uml:provides]->` from that
  element; between an interface and anything else it stays a plain line; the editor's Add Provided Interface and Add Required Interface write an interface
  and its line, and Provided ⇄ Required switches the line between the two kinds.
- On the canvas, an interface drawn as a ball or a socket dragged onto another joins them, in one
  change: the lines that provide or require the dragged interface (also through a declared kind such as `kind uses = uml:requires`) move to the other one, except a line
  that repeats one already there word for word, with no name and nothing on it, which goes; then
  the dragged interface goes too, unless something else still names it or it says more than its
  name (for example a description, tags, a style block, a note or hint by it, a line of another kind, or another view that includes it by name).
  Nothing drags them apart again. Two that the view draws as balls (both only provided) or as
  sockets (both only required) do not join, since that connects nothing: the drop moves the
  interface instead. Several elements may still provide or require one interface, written in the
  text or by dragging a line's end.
- In the SVG the ball is the interface's, and so is a socket on its own; a socket round a ball is
  the requiring line's (class `dd-socket`, in the line's group), so clicking it picks the line.

## What can contain other elements

An element's body declares what the element contains, but not every element can contain others: a
person, a decision or a task is one thing. Its kind says so, and declaring an element in the body
of one that can't is an error, which leaves out that element and what is in its own braces:

```
model {
  alice = person "Alice" {
    phone = component "Phone"   // error: "alice" (person) can't contain other elements
  }
}
```

- `person`, `decision`, `start` and `end` can't contain other elements, nor can a library kind whose
  manifest says so with `canContain: false` ([Kinds](../libraries.md#element-kinds) lists the ones in
  the libraries that come with DiaDraw), nor a kind built on one of these, unless its
  own manifest says it can. `kind buyer = person { }`
  makes a kind that can't either.
- A port is not contained: it sits on its owner's edge, so any element but a port can have ports,
  a person too.
- What goes for the body goes for `in`: an element can't be `in` one that can't contain others.
- A line or a scenario written in the body is not an element, so it can stay there.
- The importers write a shape drawn inside such an element beside it, in the same container and
  at the same place on the page, and name them in a note.

## Belonging to groups: `in`

Some groups cut across the tree of elements: an activity's partitions (swimlanes) or an
interruptible region. A generalization set groups lines only. An element or a line names the
groups it belongs to with `in`, and stays where it is declared:

```
kind partition = group { shape swimlane }
kind region = group { dashed true }

model {
  finance = partition "Finance"
  logistics = partition "Logistics"
  europe = partition "Europe"
  cancellable = region "Cancellable"

  bill = process "Bill" in finance europe cancellable
  pack = process "Pack" in logistics europe
  bill -> pack in cancellable          // a line is in a group too
}
```

- `in` names one group or more, each from the innermost scope out, declared before or after, on
  the same line as `in`. An element and a line can both have it; it is one clause, written once.
  On a line it goes on the head, before the `source` and `target` lines (written on an end's
  line, it ends that end's facts). After the first group, another clause's word or an end's fact
  (`tag`, `source`, `shared` …) or a compartment's line (or a text fact) ends the list; a fact
  with a word or a name does not, so facts go before `in` ([Kind facts](libraries-and-facts.md#kind-facts)). A group with such a name is
  written there by a path with a `.` (`p.source`), or from the top level (`.source`; see
  [References](references-and-diagnostics.md#references)) when it is top-level or an element there
  takes every such path.
- An element's group is any element that can contain others
  ([above](#what-can-contain-other-elements)), and a line's any element but a port; a line is never
  a group. It cannot be the element itself,
  what contains it, or what it contains; naming one twice is a warning. A port is in no group
  either: it sits on its owner's edge, so `in` goes on its owner. Removing a group takes it off
  its members, and renaming it rewrites their `in`.
- How a view draws a group comes from its shape. In a `layered` view a group drawn as `swimlane`
  is a lane: its members are laid out in its band, and lanes sit side by side across the flow. When
  two lanes share a member they cross, and the lanes make a grid: one set runs across the flow,
  the other along it, as an activity's partitions in two dimensions do. When three lanes each
  share a member with the other two, they cannot make a grid: of two crossing lanes that would
  run the same way, the one declared later is drawn as a box around its members. A group of another shape
  is drawn as a box around its members, as an interruptible region is, except a category set or
  an exclusive arc, which hold lines (below). In the `tree`, `grid`, `radial` and `force`
  layouts every group is drawn as a box around its members, and in a `fixed` view so is a group
  that is not pinned; a line to a group ends on its box. A group in a container stays inside it.
- `in` is not `group "Build" { … }`, which groups the declarations written inside it.

BPMN's lanes and groups are groups of this kind. A flow node belongs to its pool and says which
lane lists it, so moving it to another lane changes one clause, not its id:

```
import "bpmn"

model {
  shop = bpmn:pool "Shop" {
    sales = bpmn:lane "Sales"
    billing = bpmn:lane "Billing"
    review = bpmn:usertask "Review order" loop parallel in sales
    charge = bpmn:servicetask "Charge card" in billing audited
    review -> charge
  }
  audited = bpmn:group "Audited"    // a group (a category value) gathers across lanes and pools
}
```

- A `bpmn:lane` owns only its child lanes (a nested lane is declared inside its lane). Anything
  else declared inside a lane is an error that shows the `in` to write.
- BPMN import and export read and write a lane's members as its `flowNodeRef`s, and a group's as
  the `categoryValueRef` of each flow element in it.
- The DMN import writes a decision service's decisions `in` it, as DMN's decisions belong to the
  model and a service only lists them, and `encapsulated true` on each that is not one of its
  outputs.
- A membership BPMN cannot say gets a warning: a lane of another process than the one the element
  is declared directly in (another pool, the pool around its sub-process, or a lane at the top of
  the model), two lanes of one lane set (`in sales billing`), or a lane and the lane that holds it.
- An automatic layout does not lay out nested lanes yet: the outer lane is not drawn as a band
  of its child lanes. A fixed view, and every imported file, draws them where they are pinned.

### Category sets and exclusive arcs

Two shapes are drawn from the lines `in` them rather than round elements: a category set and an
exclusive arc. The er library's `er:category` and `er:arc` are drawn this way, and a document's
own kinds can be too:

```
kind specialization = group { shape category }
kind exclusive = group { shape arc }

model {
  customer = system "Customer"
  individual = system "Person"
  company = system "Company"
  byKind = specialization "kind"
  individual -> customer "P" in byKind
  company -> customer "C" in byKind

  account = system "Account"
  owner = exclusive "owner"
  account -> individual "held by" in owner
  account -> company "held by" in owner
}
```

- A **category set** (`category`) is a circle between the element its lines share and their other
  ends. When the lines share their target (a specialization: `individual -> customer`), that is the
  supertype, drawn above the circle, with the subtypes below. When they share their source (a union,
  EER's category: `vehicleOwner -> individual` and `vehicleOwner -> company`), the supertypes are
  drawn above the circle, the one subtype below, and the circle shows `∪`. Each line runs between
  the circle and its other end, and one line, the stem, joins the circle to the shared element. The
  shared element is the one most of the set's lines end on, a target before a source; a line in the
  set that does not end on it is drawn on its own, with a warning, and a set with no lines is drawn
  alone, with a warning. In a view that leaves the shared element out, the set has no stem and its
  lines run as written.
- The circle shows `d` for a disjoint set and `o` for an overlapping one, and the stem is double
  when the set is complete: the facts `overlap` and `complete` that the set's kind declares, as
  `er:category` does (`byKind = er:category "kind" complete true overlap overlapping` draws `o` and
  a double stem). A fact not written takes the kind's default, disjoint and partial for
  `er:category`. A kind that declares neither, as a document's kind on `group` with `shape category`
  does, draws `d` and a single stem whatever the set states (with a warning that it has no such
  fact); for the marks, build the document's kind on `er:category`. The set's name, its
  discriminator, is written beside the circle, and a line's label is the discriminator's value for
  its subtype.
- An **exclusive arc** (`arc`) is drawn across its lines near the element they all end on, with
  a dot on each: for each instance, one of the lines holds. It takes no room in the layout, and
  its name is not drawn. An arc whose lines share no element, or that has one line, is not drawn,
  with a warning.
- Both hold lines: a line that ends on an arc and a line `in` the set it ends on get a warning.
  An element inside or `in` an `er:category` or `er:arc`, which can't contain other elements, is
  an error. For a kind of your own on another base that has one of these shapes, it is a warning,
  and one with elements inside it is drawn as their container.
- A line in a set can end on a row or a port: the stem then ends at that row's side of its table,
  or at the port. A line in a set drawn with `connector` reaches the circle by its connector at
  the end the set's lines share.
- In a `fixed` view, a line in a set is routed to or from the circle, so the `to NX, NY` of a
  `route` on it (its `from EX, EY` in a union, whose lines start at the circle) is relative to the
  circle's box, and the stem is drawn straight.
