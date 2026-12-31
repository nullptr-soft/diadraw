# A component lists its interfaces as text too

UML draws a component's interfaces as balls and sockets, or as two lists in its box, "provided
interfaces" and "required interfaces" (UML 2.5.1, section 11.6.4). The model says them with
`uml:provides` and `uml:requires` lines to a `uml:interface`. A `uml:component` now also takes
`provided "IOrders"` and `required "IPayment"`, one name a line.

- **Two ways to say one thing, on purpose.** This is an exception to principle 2, one construct for
  each purpose, which the owner confirmed on December 29, 2026. Text is the short way to sketch a
  component: five interfaces are five clauses, where lines take ten. Lines say who is connected to
  whom, and follow a rename.
- **Rejected: only the lines**, with a notation that draws them as lists. It fits the principles,
  but a component on its own needs an element and a line per name. **Rejected: only the text**, as
  existing diagrams would have to be retyped to show the lists.
- **The headings are UML's**, in the plain words of section 9.2.4, without guillemets. They are the
  compartments' `title`s in the library's manifest, so the renderer knows no names for them. The
  draw.io import and export do, as they know a class box by its rows; a test holds their names to
  the manifest's.
- **An importer puts no members in a titled compartment.** PlantUML's `component` body and a class
  box's attributes are not interface names. A title says what the lines are, so
  `builtin_member_compartments` passes over a compartment that has one. That goes for a use case's
  extension points too: PlantUML members on a use case (`U1 : text`), once read as extension
  points, are dropped with a note.
- **draw.io: a class box headed «component»**, each list under a row with its heading. draw.io's own
  «component» boxes hold attributes, and stay classes when imported; the heading tells the two
  apart. A component imported from another draw.io shape, which has no room for the lists, is
  written as this box once it has some. A port goes beside the box, on its edge, as draw.io would
  stack it as a row; the import reads a named square as a port only on a component's edge.
- **A component that holds others is exported without its lists**, as a class box holds only rows. The
  export says so, in the apps, the command line and the VS Code extension.

The lines are drawn as the same lists in a view with `notation uml:interfacelists`
([why it is a notation](a-component-lists-its-interfaces-from-its-lines.md)).

## When a name is written and a line says it

- **One name is one interface, drawn once.** In a view that draws the ball, the row goes, since the
  ball says more: who else is connected. The text is not changed, so a view without the ball still
  has the row.
- **A warning, not an error, for a name with no line**, and only when an interface of that name is
  in the model. Then the two likely mean the same, and nothing in the drawing would say why the
  box has a row beside a ball. A name no interface has is a sketch, and gives no warning.
- **A rename in the app follows.** The two are tied by the name alone, so an interface's new name
  goes to the components whose lines join them, in the same edit. A component with the name and no
  line keeps it: nothing says it means this one. Dropping an interface on another does the same.
- **Said by the library** (principle 8): the `row` of a relationship kind in the manifest is the
  compartment its lines go with. It was a notation's key at first, and is now the kind's, since it
  holds in every view.
