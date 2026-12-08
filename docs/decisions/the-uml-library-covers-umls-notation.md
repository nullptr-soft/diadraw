# The uml library covers UML's notation

The uml library grew from classes, use cases and a few state and activity nodes to 55 element
kinds and 25 relationship kinds: classifiers (data type, enumeration, signal, component, part,
collaboration), packages, models and profiles, comments and constraints, deployment (node,
device, execution environment, artifact, deployment specification), every state machine
pseudostate, and the activity nodes, pins and regions. Each draws its UML notation in the shared
renderer, so every platform draws it.

- **No new syntax** (principle 2): a kind is `uml.<kind>`, as before. What UML spells as a
  keyword is a kind when UML gives it a notation or a meaning of its own (`uml.enumeration`,
  `-[uml.includes]->`), and a classifier otherwise.
- **One spelling** (principles 2 and 9): `uml.class … classifier "enumeration"` and
  `-[uml.depends]-> … classifier "include"` still draw, but warn and show the kind to write, as
  does any classifier that is a uml kind's keyword (`uml.node … classifier "device"`) or repeats
  its own, and a kind declared on a uml kind is checked as that kind (the warning says to declare
  it on the other one). The corpus and the PlantUML importer write the kinds (`enum`,
  `<<dataType>>` on a plain class, `..> : <<include>>` and the plural `<<includes>>`).
- **A keyword is the kind's `stereotype`** in the library manifest (`«device»`), drawn over the
  name with the element's classifiers after it (`«device, iOS»`); a line's keyword comes from
  its notation (`«include»`) with its classifiers after it as well.
- **The ids keep the spellings of the approved vocabulary** (`shallowhistory`,
  `executionenvironment`), which the draw.io importer maps to.
- **A person's label position from a style block** still does not change it from a stick figure
  with its name underneath, as on `main`: layout measures the figure without the style blocks,
  so render decides it the same way. Other shapes now take a label position from style blocks
  and kinds too. Giving layout the style blocks' look is a change of its own.
- **An activity partition** is a swimlane whose kind sets `verticalAlign top`, so an empty one
  has its name in its header (a classifier line goes over the name, so with one the name sits lower);
  lanes and pools draw as before.
- **Left out**: an edge connector, which is how a view draws a line across pages rather than a
  model element; named compartments, which are their own change. Relationship ends and ports
  have their own entries below. Pins, entry and exit points and expansion nodes are free-standing
  shapes for now, not kinds built on `port`: the port check follows a built-in library's kind to
  its base only through the library's shapes, which `uml` has none of, so a pin built on `port`
  would still not be a port. Making them ports, and giving a port the circle and strip outlines
  the points and nodes need, is the next step.
- **By name in the core** (principle 8): the marks, outlines and containers are drawn by the
  kind's notation name, since a manifest cannot say them yet. They are listed with the other
  exceptions.
