# A view picks a library's notation

An ER model can be drawn with crow's feet, the Chen way, in IDEF1X or the Barker way, and the
same model should be drawable all four ways (the Semantic ER model, decision 2). A library now
declares `notations` beside its kinds, each a set of drawings for its own kinds and relationship
kinds, and a view picks one with `notation alias.name`.

- **In the view** (principle 1): the notation changes how a kind is drawn, never what the model
  says, so it belongs with the presentation. Its own statement rather than a theme's key, because
  a theme sets colours and fonts, not shapes, and the two are chosen independently: a dark Chen
  view and a light IDEF1X view of one model should not need a theme for each pair. One library per notation
  (`er-chen`, `er-idef1x`) was turned down: it would put the drawing into the model.
- **Qualified** (principles 3 and 8): `notation er.chen`, as a library's kinds and themes are
  written, so two libraries' notations never clash and the core knows no notation by name. The
  design sketch wrote `notation chen`; a bare name is an error that shows the qualified spelling.
- **Without one, the library's own drawing**: a library's `kinds` are its default notation, so
  there is no second name for it (`notation er.crowsfoot` would be a second spelling of nothing,
  principle 2).
- **Data, laid over the kind** (principle 7): a notation lists only what it draws differently,
  with the keys a kind's drawing takes; the kind's label, stereotype, what it is built on
  (`kind`), its facts, compartments and `closed` stay its own, as do a relationship kind's ends
  and facts. A relationship kind's drawing includes what its line notation draws (`endArrows`,
  `factStyles`), so a notation can write multiplicities as text where the library draws crow's
  feet. A kind built on one the notation draws takes that drawing. The renderer, the layout's
  sizes, the editor's canvas and the draw.io export take a view's art through `notation_art`.
- **Not done here**: the `er` library has landed with crow's feet as its own drawing; its other
  notations (Chen's ovals and diamonds, IDEF1X's dots, Barker's nested subtypes) are a follow-up,
  since they need layout work beyond shapes.
