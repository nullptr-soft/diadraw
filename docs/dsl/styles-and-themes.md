# Styles and themes

`theme` picks the colours a document is drawn with, and `style` blocks give every element of a
kind, every item with a tag, every relationship, or one element a look:

```
theme dark

style container {
  fill "#438dd5"
  stroke "#3c7fc0"
}
style tag "external" { fill "#999999" dashed true }
style relationship async { endArrow open }   // every asynchronous flow
style component { shape hexagon }   // every component, as a hexagon
style shop.db { fill "#fee2e2" }    // one element, by its id

model { … }

view checkout of shop {
  include *
  theme default        // this view only
}
```

- Themes: `default`, `dark` (dark background) and `mono` (black on white, grey fills, for print);
  the light `ocean`, `forest`, `sunset`, `lavender`, `sand`, `graphite`, `pastel`, `vivid` and
  `contrast` (black on white with larger text, for accessibility and projectors); and the dark
  `blueprint`, `midnight`, `aurora`, `ember` and `terminal`; and `drawio`, draw.io's own defaults,
  which a draw.io import picks and under which an item's blocks are its own draw.io style (see
  [freeform](freeform.md)). The
  [styles and themes guide](../guide/styles-and-themes.md#built-in-themes) describes each one.
  A view's `theme` overrides the document's; an unknown name is a warning and draws with
  `default`. Without a `theme` statement every view uses `default`, exactly as before.
- Selectors: `*` (every element), a kind (`container`), an element's id (`shop.db`), a line's name
  (`calls` for `calls = a -> b`), `tag "…"`, a kind or an element and a tag
  (`container tag "legacy"`), `relationship`, a relationship kind after it (`relationship async`,
  `relationship uml:inherits`), and `relationship` or a relationship kind with a tag
  (`relationship async tag "legacy"`). In a selector, `relationship` and `tag` are keywords, so
  no kind, element, line, scenario or library alias may take either name, and `include` and `exclude` read `tag` the same way. A word means one thing, because a kind's name is
  not an id (see [Semantics](semantics.md)): a kind's name picks that kind and every kind built on it
  (`style container` reaches `kind store = container`, `style bpmn:task` the user tasks, `style bpmn:event` every event), and any
  other name picks the one element, line or scenario that has it. Renaming the element renames the
  selector, and deleting the element deletes the block. A line's name works the same way. A rename
  that undo could not reverse is refused: onto a block's name that no element uses as a kind, or
  onto a kind in use while a block names the element. A view's `include` and `exclude` take the same
  element selectors (see [Views](views-and-scenarios.md#views-and-selectors)). A kind that is not built in, not a used
  library's and on no element is a warning, since the block applies to nothing.
- Each line in a block is `key value`. Keys are the ones [freeform](freeform.md) lists (unknown keys are kept). A value is a string, a number, a word, a dotted name, or for a key of several numbers, numbers joined by commas (`labelOffset 0, 10`); `true` and
  `false` are stored as `1` and `0`, as draw.io writes them.
- A colour (`fill`, `stroke`, `fontColor`, `bodyFill`, `iconBackground`, and a theme's
  `background`, `boundary`, `boundaryText`, `surface`, `dividerFill` and `labelText`) is hex
  (`"#dae8fc"`, `"#abc"`, or with alpha `"#dae8fc80"`, `"#abcd"`) or one of the 148 named colours
  of the web, in lower case (`fill aliceblue`, `stroke forestgreen`); `none` draws none.
  Completion offers the names with their hex. A name in another case draws all the same, with a
  warning that shows it in lower case, and `print` and the importers write it so. A word that
  names no colour is a warning, with the name it most likely misspells (`fill forrestgreen` warns: did you mean forestgreen?), and so are hex
  without its `#` (`fill "438dd5"`) and a name after one (`"#Orange"`, as PlantUML writes it).
  `rgb(…)`, `transparent`, `currentColor` and `inherit` pass, as do the words draw.io writes in
  an import (`default`, `swimlane`, `fillColor`, `strokeColor`, `light-dark(…)`). A colour
  that names an address, such as `url(…)`, is a warning and is not drawn. SVG, PNG and PDF
  draw every name, and the colour buttons show it. A colour name is not a colour tag: `fill red`
  is `#ff0000`, while `tag "red"` takes the theme's red look (see
  [Predefined styles](#predefined-styles)).
- `shape` in an element block gives the outline: a base shape or `alias:shape`
  (`style container { shape cylinder }`, `style review { shape c4:database }`). The block that
  names the element wins over the others, and all of them win over the kind's. It is ignored, with a warning, in a `relationship` block.
- Precedence, lowest first: the theme, a declared kind's look, `*` blocks, kind blocks (a base
  kind's under the kind's), the theme's tag rules but `external`'s (its [predefined styles](#predefined-styles) among them, in the theme's own order), tag blocks, kind-and-tag blocks, blocks that name the element, those with a tag too (later blocks
  win within one step). A view's `notation` changes a
  library kind's look in that view, at the step of a kind's own look: over the theme, under every
  style block. A `c4:instance` drawn as another element is styled as that element, then by its own
  blocks from the kind step on (a kind declared on it first, so over the `*` blocks). For a relationship: the theme,
  `relationship` blocks, its kind's drawing, in the view's notation when it has one (so a block
  for every line leaves an inheritance's triangle alone), the look of the interface it ends at
  (see [Provided and required interfaces](ports-and-groups.md#provided-and-required-interfaces)), a declared kind's
  own keys, kind blocks, the theme's tag rules, tag blocks, kind-and-tag blocks, blocks that name the line. For
  an item of a document with the `drawio` theme, the steps from tag blocks on are its own draw.io
  style.
- A `style` block only changes what it sets: the element keeps the theme's other colours and its
  bold label. Under the `drawio` theme an item with a tag or kind-and-tag block is drawn
  the draw.io way (white fill, black stroke) for what those and the blocks that name it leave out;
  an item without one keeps the theme's look, whatever a block that names it changes. This is the
  document's theme: `theme drawio` in a view changes the view's colours and fonts alone. Blocks for a kind that has children restyle its boundary
  (`fill`, `stroke`, `strokeWidth`, `dashed`, `rounded`, `fontColor`); a frame's corners are
  rounded unless `rounded` is `false`, or the kind draws an icon in the corner and `rounded` is
  not set.
- `style` and `theme` are top-level statements; `theme` may also appear in a view. Inside
  `model { … }` they stay ordinary names.
- `print` writes theme declarations first, then the chosen theme, then the blocks in order, one
  `key value` per line.

## Predefined styles

Every built-in theme gives a look to the colour tags `grey`, `red`, `orange`, `yellow`, `green`,
`teal`, `blue`, `purple` and `pink`, so a tag is all an element or a line needs to take one:

```
model {
  api = container "API" tag "blue"
  db  = database "Orders DB" tag "green"
  api -> db "writes" tag "red"
}
```

- An element takes the colour's fill, line and text colour, a line its line and label colour. A
  built-in theme on a light background gives light fills with dark text, one on a dark background
  dark fills with light text; a theme you declare takes the shades of the theme it extends.
- They are the theme's tag rules without a kind (`style tag "blue" { … }` and
  `style relationship tag "blue" { … }` in it). These take the tag step of the document's order:
  over a kind's look (a library kind's own colours too) and the document's `*` and kind blocks,
  under its tag blocks and the blocks that name the item. So `style container { fill … }` does
  not hide a blue container, and a document's own `style tag "blue"` restyles it. Every tag rule
  of the theme but `external`'s (its kind-and-tag rules too, `style process tag "blue"`) comes at
  that step, in the theme's own order among themselves, so within the theme the more specific
  still wins, and all of them come before the document's tag blocks. The theme's other rules,
  `external`'s among them, stay in the theme's layer, under every block of the document.
  `external` says what an element is (an external system), so it is not offered as a style.
- A style's text colour is for text on its fill. A label drawn on the canvas (a person's name
  under the figure, an icon's) takes the `fontColor` the document gives the item without the
  predefined style (a `*`, kind or tag block's), or else the theme's `labelText`.
- Your own theme adds predefined styles of its own, with any keys, and changes a built-in one by
  restating it: `style tag "critical" { fill "#fee2e2" strokeWidth 3 }`.
- The properties panel shows the predefined styles of the view's theme as swatches above the
  fields, those for elements when an element is selected and those for lines when a line is. A
  click tags the selection with that style, in place of the other styles that only set colours
  and set one of the same keys (a colour replaces a colour; a style that only dashes the line
  stays); a click on the one it has takes it off. Other tags stay. A style that says more than a
  colour (`critical` with its wide outline) is never taken off: when it sets the same colours,
  the click is refused and says to take it off first. An item drawn with a draw.io import's own
  look (the blocks the importer wrote for it) shows no swatches. Completion
  after `tag "` offers the styles too, on a declaration and in a `style … tag`, those for lines on
  a line.

## Your own themes

A document declares a theme with a body, and picks it like a built-in one:

```
theme brand extends dark {
  background "#101418"
  fontFamily "IBM Plex Sans, sans-serif"
  style * { fill "#1e293b" }
  style person { fill "#08427b" stroke "#052e56" fontColor "#ffffff" }
  style tag "external" { fill "#444444" }
  style relationship { stroke "#9aa5b1" fontColor "#cbd5e1" }
}

theme brand
```

- `extends` names a built-in, another declared theme or a library theme; without it the theme
  starts from `default`. Each theme changes only what it sets.
- Theme keys: `background`, `fontFamily`, `fontSize`, `smallFontSize`, `boundary` and
  `boundaryText` (container and group frames), `surface` (activations, hollow arrowheads),
  `dividerFill`, `labelText` (labels outside a shape). `fontSize` is the size where no rule sets one;
  a rule's `fontSize` wins for what it reaches.
- Everything else is `style` rules, written as the document's are: `style *` for every element,
  `style person` for a kind (a library's too, `style uml:class`), `style tag "external"`,
  `style relationship` for every line and `style relationship uml:inherits` for a relationship
  kind, with a tag after any of them. `style note` also colours the note decorations. A theme
  serves any document, so its rules name kinds and tags, never an element or a line (an error),
  and set no `shape` (an error: a theme colours what the document draws) and no `labelAt`, nor a line's
  `align` and `verticalAlign` (a warning: where labels go is the document's). A kind no element,
  declaration, library or built-in has is a warning, as in the document. A theme's rules are
  indented: a `style` at the start of a line ends a theme whose `}` is missing, as the document's.
- A theme is the lowest layer of a drawing's look: under a kind's look (a declared kind's, or a
  library kind's colours) and the document's own `style` blocks; only its tag rules (but
  `external`'s) go higher, at the tag step (see the precedence above). Within the theme, the rules apply
  by the same order as the document's (`*`, kind, tag, kind and tag; the nearer kind first), and a
  theme's rules go after those of the theme it extends, so of two as specific its own win. A
  theme's `fill`, `stroke` and `fontColor` are the element's colours, which any `style` block or
  kind's look overrides (but for its tag rules, as above); a label drawn outside its shape, on the canvas (a stick figure's, an
  actor's, one under an icon), is in `labelText` unless the document sets `fontColor`.
- `node kind { … }`, `edge` and `edgeText` were the spelling before rules and are errors that say
  which rule to write: `node default` is `style *`, `node external` is `style tag "external"`,
  `edge` is `style relationship { stroke … }` and `edgeText` its `fontColor`.
- Libraries ship themes too (see [libraries](../libraries.md#the-manifest)): with
  `import "acme-brand@^1" as acme`, `theme acme:corporate` picks one and
  `theme mine extends acme:corporate { … }` builds on it.
- Unknown keys, unknown `extends` targets, duplicate names, built-in names and `extends` cycles
  are reported; a theme that cannot be resolved draws as `default`.

## Your own kinds

A document declares a kind with a base, a shape and a look, and declares elements of it as of any
kind:

```
kind phase = process {
  shape ellipse
  fill "#fef3c7"
  strokeWidth 2
}

model {
  draft = phase "Draft"
  review = phase "In review"
}
```

- `= base` names the kind it is a kind of: built in, a library's (`acme:service`) or another
  declared kind. Its elements draw as the base's do, in the base's theme colours, until the
  declaration says otherwise. Without a base, a kind draws as a box in the default colours.
- `shape` is what its elements draw as when they set no `shape` of their own: a base shape or a
  library's `alias:shape`.
- `compartment name` declares a compartment its elements draw, in the order written, after those
  of its base (see [compartments](compartments-and-ends.md#compartments)). Its elements add lines to
  it with its name: `compartment risk` lets `req = requirement "Login" risk "high"` be written.
  An element with compartment lines says its classifiers above its name, as a class does, so on
  a library kind that draws its label under the name ([`kindLabel`](../libraries.md#element-kinds))
  it no longer draws that label.
  A kind drawn as a `table` or a `row` takes no compartment lines (its rows are elements inside
  it): a compartment on one is a warning, and a line in one an error.
- The other keys are a style block's. They draw over the theme (a theme's `style phase { … }`
  included), and the document's style blocks draw over them. A kind's keys win over its base's.
- A kind is built on its base, so a style block or a selector for a kind picks the kinds built on
  it too: `style process { … }` and `include process` reach the phases. Of two blocks for
  kinds in one chain, the one for the nearer kind wins: `style phase` over `style process`.
- `print` writes declarations after the themes and before the style blocks. Built-in names,
  duplicate names, bases that are not kinds and kinds that are kinds of themselves are reported.

## Relationship kinds

A relationship's kind says what the line means, and the kind draws it. It is
written in the `-[kind]->`:

```
import "uml"

kind weak = relationship { dashed true dashPattern "2 3" }
kind ping = async { stroke "#7c3aed" }

model {
  book -[uml:inherits]-> item
  library -[uml:composes]-> item "catalogue"
  orders ->> billing "order placed"      // -[async]->
  cache -[weak]-> store
  a <-[ping]-> b                         // both ends
}

style relationship uml:inherits { stroke "#999999" }
```

- `->>` is the built-in kind `async`, drawn dashed. `-[kind]->` names any kind: `async`, a
  declared one or a library's `alias:kind`; `<-[kind]->` has arrowheads at both ends, except for a
  kind whose direction is a fact: an association to both ends is `-[bpmn:association]-> …
towards both`, and `<-[bpmn:association]->` warns.
- The uml library has `associates`, `connects`, `inherits`, `realizes`, `substitutes`, `binds`,
  `composes`, `aggregates`, `depends`, `requires`, `provides`, `imports`, `merges`, `applies`,
  `deploys`, `manifests`, `flows`, `extension`, `extends`, `includes`, `annotates`, `transition`,
  `controlflow`, `objectflow` and `interrupts`; the bpmn library has `messageflow`, `association`, `dataassociation` and
  `conversationlink`; the flowchart library has `transport`, `link`, `deferred`, `jump` and
  `annotates`.
- The uml library's keyword dependencies write their keyword on the line: `-[uml:imports]->`
  draws «import», as `-[uml:includes]->` draws «include» and `-[uml:deploys]->` «deploy». A
  `classifier` on the line follows the keyword (`-[uml:merges]-> classifier "deep"` draws
  «merge, deep»); a keyword of another kind is written as a `uml:depends` with that classifier,
  so a private import is `-[uml:depends]-> classifier "access"`.
  An interrupting edge (`uml:interrupts`) has a lightning bolt across its middle. Libraries
  declare their own in their manifest's `relationships` (see [libraries](../libraries.md#the-manifest)).
- `kind name = relationship { … }` declares a relationship kind of its own; `kind name = async`,
  `= uml:depends` or `= weak` builds on another. The keys are a relationship style block's, drawn
  over the base's drawing. A relationship kind has no `shape`.
- A style block for a relationship kind starts with `relationship`
  (`style relationship uml:inherits { … }`), and a kind's block reaches the kinds built on it:
  `style relationship async` restyles `ping` too, under `ping`'s own block. The bare `style async`
  is an error that shows that spelling, and a library's relationship kind that its library does
  not have is a warning that names the closest one. A line's name stays a bare selector
  (`style calls { … }`).
- An unknown kind is a warning, and so is an element kind in an arrow or a relationship kind on an
  element. A library's kind that its library does not have is a warning where it is written,
  with the closest kind the library has (see [Element kinds from libraries](libraries-and-facts.md#element-kinds-from-libraries)).
- Tags stay free labels: they no longer stand in for what a line means.
- `print` writes `->>` for `async`, `-[kind]->` for other kinds and `->` without one.
