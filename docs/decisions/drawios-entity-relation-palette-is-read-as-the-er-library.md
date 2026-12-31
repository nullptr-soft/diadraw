# draw.io's Entity Relation palette is read as the er library

The draw.io importer reads what draw.io's Entity Relation palette draws as the `er` library's
kinds and facts, and keeps each cell's draw.io look (`drawio.style`, pins, under the `drawio` theme) and its id (`drawio.id`).

- **Only on an entity relation page** (principle 3): a box, an ellipse, a diamond, a stacked list
  and a table are drawn in flowcharts, class diagrams and kanban boards too, so they are read as
  ER only on a page with something only ER draws: a crow's foot, a weak or associative entity, an
  identifying relationship, the stacked Entity, a table row whose key column says `PK`, `FK` or
  `AK`, or a key or multivalued attribute (an underlined or double ellipse) tied as one: by plain
  lines, one to a labelled box or a diamond. A flowchart's double-ellipse end is not one.
- **One order for pages with marks of two kinds** (principle 3): a page is read by the first of
  UML, entity relation and flowchart whose marks it has. UML's marks are certain (its shapes, a
  class box with members, a «keyword»), so a crow's foot does not turn a class diagram into ER;
  the import says how many such pages it read as UML. ER's marks are certain too, so a Chen
  diagram with a parallelogram stays ER and its double diamond is a relationship, not a decision.
  A double diamond is the one ER mark flowcharts may draw too (a decision drawn double): beside a
  symbol only flowcharts draw (a terminator, a manual input), it makes a page ER only with another
  mark only ER draws.
- **What it is goes in the model, how it looked stays draw.io's** (principle 1, with draw.io's
  exception): an attribute's facts are kind facts, its owner its parent; the look stays on the
  declaration. A crow's foot that says its end's multiplicity is left to the kind, so editing the
  multiplicity redraws the foot; draw.io's own arrowheads stay in `drawio.style`, and the draw.io
  export redraws there a crow's foot whose end was edited since (or writes `none` and a label
  when no foot draws the new multiplicity), so an edit survives both paths.
- **Facts print, and the kind draws them** (principles 4 and 7): an imported row or attribute prints
  its facts (`key true`, `foreign true`, `alternate "AK1"`), and the kind gives them their marks and
  the looks its `factStyles` say: a key's underline (fontStyle 4), a partial key's dotted one (20)
  and a derived attribute's dashes. The canvas draws a key or partial key underlined and neither the
  dotted underline nor the dashes. The draw.io export writes them back only on cells imported from
  draw.io, and the import reads them back as the same facts: on a Chen ellipse and on a text cell (a
  List item, a one-line Entity cell, a cell nested in a table) the underline, dotted underline and
  dashes, on a table row the underlines (no dashes); the lines of a multi-line Entity cell become
  attributes without kept looks, and an attribute written by hand exports as a plain text cell,
  without them. A text cell with no stroke keeps its dashes for the fact, though draw.io does not
  show them. An element's own style beats a fact's look, so where it sets that key the look no
  longer shows the fact (a `dashed=0` attribute that is derived is drawn solid). On the canvas a
  style rule beats a fact's look too, but the export of an imported cell keeps its own
  `drawio.style` and does not apply style rules. A style key that only restates a holding fact's
  look is not kept; on a table row that look is draw.io's ER palette's key row, bold and underlined
  (5, or 21 for a partial key), which the export writes back, so a row's plain underline (4) stays
  its own. What draw.io drew beyond the facts stays: bold on a row that is no key, the key and name
  cell widths (`drawio.keyWidth`, `drawio.nameWidth`), and the key column's text where it says more
  than the facts' marks (`drawio.key` `FK1`). The export writes that text while it says the same
  key, partial, foreign and alternate facts as the row (`FK1,FK2`, `pk, fk1`), and the facts' marks
  once they are edited, keeping its numbered foreign keys while the row is still one, so a removed
  fact does not come back. A Chen shape keeps draw.io's style, but each part of it that restates a
  fact is made to say the element on export, as a crow's foot follows its multiplicity: its
  underline, dotted underline and dashes say its own style's fontStyle and `dashed` where it states
  them and its facts otherwise (key, partial key, derived), its double ellipse multivalued, a double
  rhombus identifying. A weak entity's double box is no fact (an entity is weak by its identifying
  relationship) and stays as drawn. Chen's labels go to the end they count, by the library's
  definition (an end's multiplicity is how many of its element take part for one of the other end):
  a ratio (`1`, `N`, `M`) is the entity's end, a `(min,max)` pair and a double line's total
  participation the relationship's, and a written range (`1..N`) stays at the end it is written at,
  as written in [ER diagrams and draw.io](../libraries/er-drawio.md); a label that is neither a
  multiplicity nor a role joins the line's label, and one at a relationship's end that is no
  multiplicity is noted. The export writes the end the line kind's `participationEnd` names (er.participates'
  relationship end) back as a pair (`1` as `(1,1)`), by the same grammar the import reads, so it
  comes back at that end, in its normal spelling (`1..N` as `1..*`, `1..1` as `1`); a many alone
  (`*`, `N`, `M`) has no pair of its own and goes as `(0,N)`, so it comes back as `0..*` and draws
  the zero-or-many foot. Text that is no multiplicity goes as written and comes back as the entity
  end's role, which the import notes; the note covers a role at the relationship's end too, which
  comes back as the entity end's. A double line whose relationship end no longer has a lower bound
  of 1 or more goes back single.
- **A diamond stays an element** (principle 2, and the ER design's decision 5): a binary Chen
  relationship could be a line, but the importer does not guess which diamonds are only a line;
  one construct, `er.relationship`, says what the drawing says.
- **Attributes are nested, not tied**: a tree of Chen ellipses tied by one plain line to its owner
  becomes the owner's children, and the tie lines are dropped; a tie whose attribute could not be
  nested stays a line. A table row's cells and an Entity's text cell become no elements; a line on
  one ends on its attribute, and draw.io's route for a line on a row is not kept, as its table
  places it.
- **Nothing is guessed that draw.io does not store**: a solid crow's foot line is not
  `identifying` (draw.io's are solid by default), so the line keeps `dashed=0` as its own look. A
  `participates` line runs from the entity, as the library says; one drawn the other way is
  turned round with its draw.io style's ends.
- **Not done**: IDEF1X's composed dots and P/Z labels, categories and arcs; a Chen attribute's
  tie line in the draw.io export. EER's specialization circles and Barker's nested subtypes are
  read since: see
  [A draw.io ER page is imported in its notation](a-drawio-er-page-is-imported-in-its-notation.md).
