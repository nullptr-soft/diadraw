# A component lists its interfaces from its lines

UML draws the interfaces a component provides and requires as balls and sockets or as two lists in
its box. A model that says them with `uml:provides` and `uml:requires` lines should be able to show
either, so a view with `notation uml:interfacelists` draws the lines as rows.

- **A notation, not a new clause**: which of the two a view shows is how the library's kinds are
  drawn, which `notation` already picks (principle 2). The model does not change, so one model can
  have a view of each.
- **Said by the library, not the core** (principle 8): two manifest keys. A notation says which kind
  is `listed` (the interface), and a relationship kind has a `row`, the compartment
  of its source its lines are rows of. The core knows no UML name for it. `listed` is apart from
  `row` because a line may end at anything: a component that requires another component must not
  make that one vanish into a row.
- **Nothing shown is lost** (principle 4): a row says a name and nothing else. An interface with
  operations, a classifier, a tag, a style block of its own or a note, or a line that a port or a
  class draws, or that has a label or a look of its own, stays a ball or a socket with all its
  lines. So does one in a package or a group that no component listing it is in, where
  nothing would show it any more. It is all or none for each
  interface: half its lines as rows would show an interface nobody provides.
- **Rejected: listing by component**, all of a component's interfaces or none. One label on one
  line would turn every list on the page back into balls.
- **Written rows first, a name once.** A name written with `provided "…"` and joined by a line is
  the same interface, and so are two interfaces of one name.
- **Hints stay.** A `pin` on a listed interface has nothing to place. It stays in the text,
  as when a view's layout is changed, and works again once the notation is
  taken off. A gesture does not write one: an interface added in such a view gets no pin.
- **draw.io gets the balls and sockets**, as for the other notations that move elements: they carry
  who is connected to whom, which a list does not. The note that says so now comes from the draw.io
  export itself, so the apps show it as `diadraw render` does.
