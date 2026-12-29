# A kind says whether its elements can contain others

Any element could have others declared in its body, so `alice = person { shop = system }` was
accepted, a box dropped on an actor went into it, and Open Inside offered a view of what a decision
holds. A kind now says whether its elements can contain others: a library's kind with
`canContain: false` in its manifest, and `person`, `decision`, `start`, `end` and `port` among the
built-in ones.

- **The kind says it, not the shape** (principle 1): what an element can contain is what it is, and
  a `shape` changes only how it is drawn. The nearest kind of the lineage that says it decides, so
  a kind built on an actor can't either, and a library can write `canContain: true` for a kind whose
  base can't (`bpmn:subconversation` on `bpmn:conversation`). Containing is the default: a new
  or an unknown kind works as before.
- **A port is not contained.** It sits on its owner's edge, so an action keeps its pins and a person
  can have ports. This is why UML's pins and its entry and exit points are kinds of port.
- **Breaking it is an error**, as for a port with children, rather than a warning (principle 9 allows
  it before 1.0.0). The file still opens, without the elements inside; the message names the
  element to move and the one to put it beside (principle 4). `in` follows the same rule for
  elements, or it would be a way round it; lines may still be `in` any element but a port, as they
  are in a category set or an exclusive arc.
- **Importers move, they do not fail.** A shape drawn inside such an element is written beside it, in
  the same container and group and at the same place on the page, with a note that names them.
  draw.io's child placed relative to such a shape (a badge on its corner) is pinned there and no
  longer follows it.
- **The app follows it**: the canvas drops nothing into such an element (an interface drawn as a ball
  or a socket is one case of it), Open Inside is greyed out unless a view of it exists, adding to
  one and turning a container with something in it into one are refused, and completion offers only
  ports in its body.
- **AWS and Google Cloud services can contain others.** A VPC or a cluster with children is drawn as
  a boundary, and a Structurizr deployment puts its instances in the service that runs them.
- **A document's own kind cannot say it yet**; it takes it from its base. `closed` is the same.
