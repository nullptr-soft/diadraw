# A line says what it means at each end

A line's ends had one fact each, the text of `multiplicity "src" "tgt"`. UML gives an association
end more: a role, a multiplicity, navigability, aggregation, the ownership dot and qualifiers
(the "Semantic UML model" design, construct 7). They are clauses now, one per end:
`source "order" multiplicity "1" composite qualifier "id: UUID"` and
`target "lines" multiplicity "1..*" navigable`, each fact a word, on the keyword's line.

- **Why** (principles 1 and 2): composition, aggregation and navigability are facts of the end,
  not of the line's look. As `startArrow diamond` in a kind's style they could not be read by an
  exporter or set from the inspector, and nothing told a composition from a line someone drew a
  diamond on. One clause for an end replaces `multiplicity`, which said one of its facts.
- **The end's words are the reader's** (principle 6): `composite` and `shared` go on the whole's
  end, where the diamond is drawn, though UML's metamodel keeps aggregation on the other end's
  property. An importer or exporter for a UML tool translates.
- **`uml.composes` and `uml.aggregates` stay** (principle 7) as associations with a preset
  source end. The library's manifest says so (`ends`), the model keeps only what the line writes,
  and the renderer and the draw.io export read the kind's ends under the line's. The new
  `uml.associates` is the plain association.
- **An end's symbol is drawn as a kind's notation is** (principle 1): the diamond, arrowhead or
  cross goes over the kind's look and the theme, under the style blocks that name the line. The
  fact says what the end means; how it is drawn stays a style's to change, so
  `style pay { startArrow none }` still works.
- **`not navigable`** (principle 2): an end's navigability has three states, unsaid (the line's
  look decides), navigable and not, and UML draws the third with a cross of its own.
  `navigable true|false` would need a third spelling for unsaid; `not` is UML's own word and takes
  nothing else, so it does not open a negation for every fact.
- **An end ends with its line** (principle 5): a fact on the next line is not swallowed by the end
  above; it is a clause or a statement of its own. `source` and `target` stay names where a name
  is written (`source = queue`), as `attribute` and `on` do.
- **The old `multiplicity "src" "tgt"` is an error** that shows the ends to write (principle 9,
  before 1.0.0). Its values are still read, so the drawing stays until the file is fixed.
- **The draw.io importer** reads a diamond, a cross, or a multiplicity in a label at an end of a
  line with no arrowhead but an open one, as a `uml.associates` with those ends, and its role from
  the other label there. A line with none of them keeps its end labels in its label, as before,
  so a flowchart's "yes", or its numbered steps, stay labels. An association's arrowheads are its
  ends, so it is never made two-way. The arrowheads its ends read leave the line's own style; one
  no end reads stays there, draw.io's default classic end written out, so it is still drawn. The
  draw.io export writes the arrowheads of a line with a kind or ends from its kind, ends and rules
  over an imported line's draw.io style (principle 4): an end edited after an import draws, and
  exports, as it reads, and where the line's own style still sets an arrowhead or fill over the
  end, lowering warns. The PlantUML importer reads `*--`, `o--`, `x--`, and `-->` or `--` between
  class boxes (classes, objects, data types, enumerations, signals and stereotypes), the same way,
  so both write one form.
- **A line that contradicts its kind's preset** gets a warning when the kind is a built-in
  library's, which lowering can read. A library on disk is resolved by the host, so its kinds'
  presets still apply when drawing but get no such warning yet.
- **Not done**: a declared kind presets no ends of its own (`kind owns = uml.associates
{ source composite }`); only a library's kind can. The inspector has fields for an end's role
  and multiplicity; its other facts are edited in the text. A library relationship kind has no
  base, so `style relationship uml.associates` does not reach `uml.composes`.
