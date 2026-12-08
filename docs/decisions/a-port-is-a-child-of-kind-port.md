# A port is a child of kind `port`

A port was a clause of its own, `port http north` in an element's body, stored beside the
element's children in `Element::ports` with an `Endpoint::port` to reach it. It is a child element
now, of the built-in kind `port`: `http = port` in the body, `a.http` as a line's end as before, and
its side a style key, `style a.http { side north }`.

- **Why** (principles 2, 3 and 6): a port is something a diagram has, with a name, a label, tags,
  a style and its own lines, which is what an element is. As a clause it could carry none of that,
  needed a second path through every reference, rename, patch and importer, and a UML port could
  not be a kind built on it. A child is declared, renamed, styled and removed as every other.
- **Its side is presentation**, so it is a style key rather than a word in the declaration. Without
  one a port goes to the side its first line arrives from. A `pin … at` (a drag on the canvas)
  slides it along its `side`, or without one moves it to the nearest side, so the two never
  disagree. A `side` on something that is not a port is a warning.
- **A port sits on its owner's edge and holds nothing.** A top-level port and a port with
  children are errors, in the language and in the model's operations. An owner with ports is not
  drawn as a container because of them, and a view that draws the owner draws its ports, unless
  it excludes them. A port is never drawn without its owner: a view that names one, or reaches
  one as a neighbour, draws the owner with it, and one whose owner is excluded is left out. A
  sequence has a lifeline only for a port a step names.
- **The old clause is an error** that shows the child and the style rule to write, as the member
  keys were (principle 2 rules out two spellings, and principle 9 allows an error before 1.0.0, which
  is honest here since the port and its lines are gone). The file still opens, without the port.
- **Layout** places ports after the engines (`place_ports`): it spreads them on each side, ends
  their lines at the port's outer edge, and reroutes a line that would cross the owner to get
  there. The port's name is drawn outside, beside it, away from where its line turns. These
  names are not yet checked against line labels.
- **Importers**: PlantUML's `port`, `portin` and `portout` in a component become children of kind
  `port`. `port`, `north`, `south`, `east` and `west` are no longer keywords.
