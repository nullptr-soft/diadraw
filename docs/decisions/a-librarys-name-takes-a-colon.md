# A library's name takes a colon

A library's kinds, relationship kinds, shapes, themes and notations were written with a dot after
the library's alias (`uml.class`), the same dot that joins an element's id (`web.shop.frontend`).
A reader could not tell `c4.container` from an element `container` inside an element `c4` without
knowing which words were aliases, and a selector (`style x.y`, `include x.y`) waited for the model
to say which it named. Principle 3 asks one meaning for each symbol.

- **A colon joins a library's alias to its name: `uml:class`**, for every name a library gives:
  `a = uml:class "A"`, `-[uml:inherits]->`, `shape c4:database`, `theme acme:corporate`,
  `notation er:chen`, `style uml:class { … }`, `include c4:container`. It is written with no
  space around it, so `a: "x"` (a habit from other languages) still reads as a stray colon.
- **A dot only joins an element's id.** `shop.web` is always a path, so the parser tells the two
  apart by their spelling.
- **The model holds the colon too.** An element's `kind`, a relationship's, a style rule's, a
  view's selector (`kind:c4:container`), a theme or notation reference and a library manifest's
  reference to a dependency (`"shape": "c4:database"`) are all `alias:name`, so the DSL, model
  JSON, the apps and the bindings have one spelling and nothing translates between two.
- **The old spelling is an error that shows the new one**, as for any renamed word before 1.0
  (see "A renamed word's old spelling is an error"): `"uml.class" is written uml:class now`. A
  manifest's dotted reference to a dependency says the same.

Revisit if a library's name ever needs a path of its own (`aws:compute:ec2`): the colon would
then still mark where the library starts.
