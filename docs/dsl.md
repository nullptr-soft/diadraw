# DiaDraw DSL

One grammar for every diagram type: a Structurizr-style `model` block that defines things once,
and `view` blocks that pick, arrange and constrain them. Files use the `.draw` extension and are
the source of truth, so diagrams diff and review cleanly in git.

The grammar is specified in [`diadraw.grammar`](diadraw.grammar), written in Lezer notation as a
reference; nothing compiles it. The core's parser (`src/dsl/src/syntax.cpp`) is a hand-written,
error-tolerant recursive-descent parser that builds the tree that grammar describes, with the
same node names. `parse(source)` (`src/dsl/src/lower.cpp`) lowers the syntax tree into model
operations and returns the model, diagnostics with line and column, and a source map.
`print(model)` writes canonical text; every corpus file survives print → parse unchanged.

This is the reference. For what the features are for and when to use them, see the
[user guide](guide/README.md). The principles the language is designed by are in
[dsl-principles.md](dsl-principles.md).

## Example

```
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
    db  = database "Orders DB" classifier "Postgres"
  }
  customer -> shop.web "places order"
  shop.web -> shop.db "writes"
}

view checkout of shop {
  include *
  layout layered direction right
  pin shop.db below shop.web    // written by a canvas drag
}
```

`->` draws a plain line and `<->` one with arrowheads at both ends. A relationship can also say
what kind it is, and the kind brings its drawing: `->>` is an **asynchronous** flow (short for
`-[async]->`, drawn dashed), and `book -[uml:inherits]-> item` an inheritance, drawn with the uml
library's hollow triangle (see [Relationship kinds](#relationship-kinds)). In the model `-->` is
an error that names `->>` and `->`; inside a scenario, `-->` is a reply (see
[Scenarios](#scenarios)).

The words this reference uses:

- An **element** is a thing in the model (`web = container …`); the canvas draws it as a **box**.
- A **relationship** connects two elements (`web -> db`); the canvas draws it as a **line**.
- An element's **name** is the identifier before `=` (`web`); its **label** is the quoted text
  after the kind (`"Web app"`), which the canvas shows. Without a label, the name is shown, or
  the kind's own label for a library kind that draws it ([`kindLabel`](libraries.md#element-kinds)). Its
  **id** is the dotted path of names (`shop.web`), which the inspector shows as Id. The model and
  JSON keep the label in the field `name`.
- A relationship's **label** is its quoted text (`"writes"`); its **name** is the optional
  identifier before `=` (`writes = web -> db`), which becomes its id.
- A **classifier** is a short line beside an element's label that says what the element is
  (`entity`) or what it is built with (`Postgres`): `classifier "…"`, as often as needed. This
  is not UML's classifier, which is the element type itself (a class, an interface); here it is
  the line UML calls a stereotype and C4 a technology. The kind's drawing shows it: a class or
  an object puts `«entity, Java»` above its name, every other kind `[React, TypeScript]` under
  it, a boundary `Shop [Kubernetes]` beside it, and a relationship `[HTTPS]` under its label, or
  in its place when it has none. C4's kinds (`person`, `system`, `container`, `component`,
  `database`, `queue` and the [c4 library](libraries.md#built-in-libraries)'s) write their type
  first, as C4 does: `[Container: React, TypeScript]`, `Shop [Software System: Kubernetes]`, and
  `[Software System]` without a classifier. A library kind can write its label first in the same
  way (`kindLabel`): `gcp:cloudsql "Orders" classifier "PostgreSQL 15"` shows
  `[Cloud SQL: PostgreSQL 15]`. Every UML kind draws it in angle quotes, after the kind's own
  keyword when it has one: `uml:device "Phone" classifier "iOS"` shows `«device, iOS»` over its
  name, and `a -[uml:merges]-> b classifier "deep"` is a dashed arrow marked `«merge, deep»`. A
  keyword that UML gives a kind of its own is written as that kind, not as a classifier:
  `uml:enumeration`, not `uml:class … classifier "enumeration"`, and `-[uml:includes]->`, not
  `-[uml:depends]-> … classifier "include"`. A classifier that is any UML kind's keyword, in
  any case, gets a warning that shows the kind to write (`uml:node … classifier "device"` is a
  `uml:device`), and one that repeats its own kind's keyword (`uml:device … classifier "device"`)
  a warning that the kind draws it already. A kind declared on a UML kind is checked as that
  kind.

## Freeform diagrams

Diagrams drawn by hand (or imported from draw.io) keep their geometry in the text, and each
item's look is a `style` block that names it:

```
style a { fill "#dae8fc" stroke "#6c8ebf" rounded true }
style b { shape rhombus }
style check { endArrow open dashed true edgeStyle orthogonalEdgeStyle }

model {
  a = process "Billing" prop "owner" "Ann"
  b = decision "Paid?"
  check = a -> b "check"
}

view page1 {
  include *
  layout fixed
  pin a at 40, 40 size 120, 60
  pin b at 240, 30 size 100, 80
  route check via 200, 70 200, 70 from 1, 0.5 to 0, 0.5
}
```

- A look goes in a style block, never on the declaration: `shape …` or `style "…"` on an element
  or a line is an error that shows the block to write, from the string's `key=value` or
  `key: value` parts (draw.io's `fillColor` as `fill`, and keys DiaDraw does not draw left out).
  A block names an element by its id (`style shop.db { shape cylinder }`) and a line by its
  name, so a line needs one (`check = a -> b`) before it can have a look of its own. The canvas
  and the inspector write these blocks, and renaming or deleting the item takes its block
  along. The one exception is a diagram imported from draw.io: its items carry
  `prop "drawio.id" "…"`, and the importer writes each look it meets once, as a block for a tag
  named by the look's colour and shape, and tags the items that have it:

  ```
  model {
    a = process "Billing" shape ellipse tag "blue ellipse" prop "drawio.id" "2" prop "drawio.style" "ellipse;fillColor=#dae8fc;strokeColor=#6c8ebf;"
  }

  style tag "blue ellipse" {
    fill "#dae8fc"
    stroke "#6c8ebf"
  }
  ```

  An import writes its style blocks last, after the model and its views, so the diagram comes
  first. Format Document leaves them there; a whole-file reprint in canonical order
  (`diadraw format`, or a canvas edit that reformats the file) moves them back to the top.

  For an imported item those blocks, its kind-and-tag blocks and the blocks that name it are its
  own draw.io style: it is drawn the draw.io way (white fill and black line where they say
  nothing), as an inline `style "…"` is. A look on two shapes is two blocks, so a tag's name says
  the shape, and two looks of one name are numbered (`"blue ellipse 2"`). Only what belongs to the item alone
  (`labelAt`, `labelOffset`, `anchor`, `anchorOffset`, `fontRuns`, `lineFontStyles`), and what was
  changed on the item since, stays on the declaration in `style "…"`, which goes over its blocks.
  `drawio.style` keeps draw.io's string as it was, for the export; importing without draw.io
  properties (`--drawio-properties drop`, or the apps' Import Without draw.io Properties) leaves it
  and the other `drawio.*` properties out, and keeps only `drawio.id`, so the item still looks as
  it did in draw.io but the export writes a style made from its look. A tag block that no item has
  is a warning. Files imported before tag blocks keep their inline strings; importing again
  writes the blocks. On an item without `prop "drawio.id"` a tag block restyles the theme's look,
  as every block does.

- A block's keys set the look (`key value` in a block, `k=v;k=v` in an imported item's
  `style "…"`). Element keys: `fill`, `stroke`,
  `strokeWidth`, `dashed`, `dashPattern` (with `dashed=1`), `rounded`, `double` (a second outline inside the first), `opacity` (0–100), `fontColor`, `fontSize`, `fontStyle`
  (bold 1, italic 2, underline 4, strike-through 8), `lineFontStyles` (one `fontStyle` per line of
  the label, such as `0,1` for a plain first line and a bold second), `fontRuns` (runs of the
  label's code points, line breaks included, each `count:fontStyle`, such as `5:0,4:8,5:0` for
  "Text " plain, "Text" struck through and " Text" plain; ignored when the counts do not add up to
  the label, as after an edit; while they apply, `fontStyle` and `lineFontStyles` do not), `align`, `verticalAlign`, `labelPosition`,
  `verticalLabelPosition`, `spacingTop`, `spacingLeft`, `spacingRight`, `spacingBottom` (room kept
  clear around the label), `boundedLbl=1` (the label stays off a cube's depth, a note's fold and a
  folder's tab), and draw.io's shape keys: `size` (a cube's depth, a note's folded corner, how far an octagon's
  corners are cut),
  `direction` of a cube (`east` puts the depth at the top left, `south` top right, `west` bottom
  right, `north` bottom left), `tabWidth`, `tabHeight` and `tabPosition` (`left` or `right`) of a
  folder's square tab (a folder with a square tab that holds elements writes its name in the tab), and `jettyWidth` and `jettyHeight` of a module's two jetties. A port's `side` (`north`, `south`,
  `east` or `west`) is the side of its owner it sits on (see [Ports](#ports)). A `frame`'s
  name tab is `tabWidth` × `tabHeight` too (at least 10 × 15; without them it fits the name),
  `fill` colours the tab, and `bodyFill` the rest of the frame, which is otherwise unfilled; a
  filled body is drawn under the lifelines, containers, boxes, groups and smaller frames it
  encloses and over those that enclose it (a frame with an imported `style "…"` keeps its place,
  as in draw.io). A tab set by `tabWidth` or `tabHeight` is never larger than the frame: a
  `size f W, H` line in the view makes room for a wider one on a frame without children, and a
  frame with children is as wide as they make it and gets the usual room above them, whatever its
  tab's height. A
  `lifeline` draws its label in a head `size` deep (40 by default) and a dashed line down its
  middle; `participant=umlActor` makes the head a stick figure and
  `lifelineDashed=0` the line solid. A `swimlane`'s header is `size` deep (26 without one) and
  takes the `fill`; its body takes `bodyFill`, or the `fill` too without one (`bodyFill none`
  leaves it unfilled; a frame's body, by contrast, is unfilled without one). They are draw.io's
  startSize and swimlaneFillColor, whose unfilled default an import writes as `bodyFill none`.
  With a `size` its name sits in the header where `verticalAlign` and the spacing keys put it;
  `horizontal false` puts the
  header down the left side, `size` wide, with the name turned up in its middle. A UML kind drawn as a container takes `bodyFill` too (see the UML kinds under
  [Semantics](#semantics)). An automatic
  layout keeps its usual room above a container's children, so a deeper header is for a
  `layout fixed` view, where the children are pinned. `fontFamily` names a label's font, on an
  element or a line (`"Courier New"`, or a list such as `"Permanent Marker, cursive"`); a viewer
  without it falls back on the theme's font, or on Helvetica and Arial for an imported item.
  `gatewayMarker false` draws a `bpmn:exclusive` gateway
  without its X, as BPMN's `isMarkerVisible="false"` does.
  `anchor=X,Y` makes an element in a container (and in no `group`) an adornment of it, as draw.io's
  relative geometry does: in a `layout fixed` view it sits at that fraction of its parent's box
  (`1,0` is the top right corner), moved by `anchorOffset=DX,DY` pixels, and stays there when the
  parent is moved or resized. Its size comes from `size`; a `pin … at` does not move it. Dragging
  it changes its `anchorOffset`. An adornment is a leaf: it neither sizes its parent nor wraps
  children of its own. Relationship keys: `stroke`, `strokeWidth`, `dashed`, `dashPattern`
  (with `dashed=1`: `1 3` dotted, `8 3 1 3` dash and dot, …), `double` (two lines), `curved`,
  `rounded` (rounded corners), `edgeStyle`, `startArrow`, `endArrow`, `startFill`, `endFill`, and
  where a `layout fixed` view puts the label, as draw.io does: `labelAt=ALONG[,AWAY]` (`-1` the
  start, `0` halfway along the line, `1` its end; `AWAY` pixels off it), `labelOffset=DX,DY`, and
  `align` (`left` puts the label to the right of that point) and `verticalAlign` (`bottom` puts it
  above). These four, like `anchor`, are read only from an imported item's own `style "…"`. The
  ends take draw.io's names: `classic`, `block`, `open`, `async`, `openAsync`, `doubleBlock`,
  `diamond`, `oval`, `box`, `circlePlus`, `halfCircle`, `baseDash`, `dash`, `cross`, `none`, and the
  crow's foot ends `ERone`, `ERmandOne`, `ERzeroToOne`, `ERmany`, `ERoneToMany`, `ERzeroToMany`;
  `startFill=0`/`endFill=0` makes a shape hollow. A draw.io import with a style of its own is drawn the draw.io way (white fill, black stroke by default) and
  such a container is drawn as its own shape instead of a dashed boundary. `true` and `false`
  are read as `1` and `0`, as in a style block (`dashed=true`). Unknown keys are kept, so draw.io's
  styles pass through; a key one letter or two from a known one (`fontcolor`, `colour`) gets a
  warning, and so does a word where a key takes a number (`fontStyle=bold`, `dashed=yes`). In a
  block an on-off key is written `true` or `false`, and `1` or `0` there is a warning that shows
  which (`dashed 1` warns: write `dashed true`).
- `prop "key" "value"` stores any property (repeatable). Compartment lines and a line's ends are
  clauses of their own (see [Compartments, ends and `on`](#compartments-ends-and-on)).
- `shape`, in a style block, takes a base shape: `rect rounded ellipse circle rhombus triangle hexagon octagon cylinder
parallelogram trapezoid document cloud actor person note card step arrow process stadium cube
swimlane folder queue interface text image invisible bar frame module lifeline port delay display
stored internal tape drum documents papertape manualinput manual merge extract collate sort
offline parallel bracket cardfile looplimit table row category arc`. `bar` is a
  filled bar, a fork or join in activity diagrams; `category` (a category set's circle) and
  `arc` (Barker's exclusive arc) are drawn from the lines `in` them (see
  [Category sets and exclusive arcs](#category-sets-and-exclusive-arcs)). A `table` draws its
  name in a header and its children as rows under it, and a `row` is such a row (an ER entity
  and its attributes; see [libraries.md](libraries.md#element-kinds)). `delay` to `cardfile`
  are the flowchart outlines the flowchart library's kinds draw, each named as the kind that draws
  it (`tape` is `fc:tape`'s reel, `papertape` `fc:papertape`'s strip), except `bracket`, the
  bracket `fc:comment` draws beside its text. `merge` is `fc:merge`'s triangle; UML's merge node
  (`uml:merge`) is a diamond, `rhombus`. `looplimit` is a flowchart's loop limit, a box
  with its top corners cut; with children it is drawn round them as a loop, the begin limit above
  them and the end limit, its bottom corners cut, below, with a flow line from the begin limit to
  each child no line inside the loop enters and from each child no line inside it leaves to the
  end limit. Lines into the loop end at its begin limit and lines out of it start at its end
  limit; a line between an `fc:loop` and a step inside it is a warning, since that flow is drawn
  already.
- `layout fixed` keeps every `pin … at X, Y size W, H` exactly (unpinned elements line up below;
  a container's name moves off a child pinned over it, along its header or below its children);
  `route a -> b via X, Y … from EX, EY to NX, NY` fixes a line's bend points and where
  it leaves its source and enters its target (relative to the box, 0–1). A right-angled line
  whose `from` or `to` is on a side of an unturned box meets that side square: when its last
  bend would bring it in along the side, it turns 20 pixels out from the side first. An imported
  draw.io line (`prop "drawio.id"`) with no `via` whose `to` is on the side facing its source
  bends halfway between the two boxes instead, as draw.io does. The line is named as
  other hints name elements: by its ends, resolved in the view's scope, when no other line joins
  them (`route a -> b`; every line from `a` to `b` counts, named or not, and a `<->` line in both
  directions), or by the relationship's name (`route pay`). Ends that more than one line joins are
  an error that asks for the line's name, and so is a number after them (`route a -> b #2`): which
  line it picks would change when a line before it goes. `print`, importers and canvas edits write
  the name when the line has one, else its ends; when the ends do not single the line out, they
  name it first (see [References](#references)). The id in quotes (`route "a->b#2"`) was the
  spelling before and is an error that shows the route to write. In a list, as in `include api route db`, `route`
  is still the name of an element, unless an arrow, `via`, `from` or `to` follows the next name.
  Without `from`/`to` the line leaves towards its first bend point. On the canvas of a fixed
  view, moving or resizing a box rewrites its `pin … at … size`, and dragging bend points rewrites
  its `route` (see [Drawing by hand in fixed views](guide/fixed-views.md)).

## Styles and themes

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
  `blueprint`, `midnight`, `aurora`, `ember` and `terminal`. The
  [styles and themes guide](guide/styles-and-themes.md#built-in-themes) describes each one.
  A view's `theme` overrides the document's; an unknown name is a warning and draws with
  `default`. Without a `theme` statement every view uses `default`, exactly as before.
- Selectors: `*` (every element), a kind (`container`), an element's id (`shop.db`), a line's name
  (`calls` for `calls = a -> b`), `tag "…"`, a kind or an element and a tag
  (`container tag "legacy"`), `relationship`, a relationship kind after it (`relationship async`,
  `relationship uml:inherits`), and `relationship` or a relationship kind with a tag
  (`relationship async tag "legacy"`). In a selector, `relationship` and `tag` are keywords, so
  no kind, element, line, scenario or library alias may take either name, and `include` and `exclude` read `tag` the same way. A word means one thing, because a kind's name is
  not an id (see [Semantics](#semantics)): a kind's name picks that kind and every kind built on it
  (`style container` reaches `kind store = container`, `style bpmn:task` the user tasks, `style bpmn:event` every event), and any
  other name picks the one element, line or scenario that has it. Renaming the element renames the
  selector, and deleting the element deletes the block. A line's name works the same way. A rename
  that undo could not reverse is refused: onto a block's name that no element uses as a kind, or
  onto a kind in use while a block names the element. A view's `include` and `exclude` take the same
  element selectors (see [Views](#views-and-selectors)). A kind that is not built in, not a used
  library's and on no element is a warning, since the block applies to nothing.
- Each line in a block is `key value`. Keys are the ones inline `style "…"` takes (listed above,
  unknown keys are kept). A value is a string, a number, a word or a dotted name; `true` and
  `false` are stored as `1` and `0`, as draw.io writes them.
- `shape` in an element block gives the outline: a base shape or `alias:shape`
  (`style container { shape cylinder }`, `style review { shape c4:database }`). The block that
  names the element wins over the others, a draw.io import's own `shape` wins over every block,
  and all of them win over the kind's. It is ignored, with a warning, in a `relationship` block.
- Precedence, lowest first: the theme, a declared kind's look, `*` blocks, kind blocks (a base
  kind's under the kind's), the theme's tag rules but `external`'s (its [predefined styles](#predefined-styles) among them, in the theme's own order), tag blocks, kind-and-tag blocks, blocks that name the element, those with a tag too (later blocks
  win within one step), then a draw.io import's own `style "…"`. A view's `notation` changes a
  library kind's look in that view, at the step of a kind's own look: over the theme, under every
  style block. A `c4:instance` drawn as another element is styled as that element, then by its own
  blocks from the kind step on (a kind declared on it first, so over the `*` blocks). For a relationship: the theme,
  `relationship` blocks, its kind's drawing, in the view's notation when it has one (so a block
  for every line leaves an inheritance's triangle alone), kind blocks, the theme's tag rules, tag blocks, kind-and-tag blocks, blocks that name the line, then
  a draw.io import's own `style "…"`. For an item imported from draw.io, the steps from tag blocks
  on are its own draw.io style.
- A `style` block only changes what it sets: the element keeps the theme's other colours and its
  bold label. A draw.io import's own style (its tag blocks, kind-and-tag blocks, the blocks
  that name it and its `style "…"`) switches it to draw.io's look (white fill, black stroke) for
  what it leaves out. Blocks for a kind that has children restyle its boundary
  (`fill`, `stroke`, `strokeWidth`, `dashed`, `rounded`, `fontColor`); a frame's corners are
  rounded unless `rounded` is `false`, or the kind draws an icon in the corner and `rounded` is
  not set.
- `style` and `theme` are top-level statements; `theme` may also appear in a view. Inside
  `model { … }` they stay ordinary names, and `style "…"` on a draw.io import is its own style.
- `print` writes theme declarations first, then the chosen theme, then the blocks in order, one
  `key value` per line.

### Predefined styles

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
  look (its `style "…"` or the tag blocks the importer wrote) shows no swatches. Completion
  after `tag "` offers the styles too, on a declaration and in a `style … tag`, those for lines on
  a line.

### Your own themes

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
  and set no `shape` (an error: a theme colours what the document draws). A kind no element,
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
- Libraries ship themes too (see [libraries](libraries.md#the-manifest)): with
  `use "acme-brand@^1" as acme`, `theme acme:corporate` picks one and
  `theme mine extends acme:corporate { … }` builds on it.
- Unknown keys, unknown `extends` targets, duplicate names, built-in names and `extends` cycles
  are reported; a theme that cannot be resolved draws as `default`.

### Your own kinds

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
  of its base (see [compartments](#compartments)). Its elements add lines to
  it with its name: `compartment risk` lets `req = requirement "Login" risk "high"` be written.
  An element with compartment lines says its classifiers above its name, as a class does, so on
  a library kind that draws its label under the name ([`kindLabel`](libraries.md#element-kinds))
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

### Relationship kinds

A relationship's kind says what the line means, and the kind draws it. It is
written in the arrow:

```
use "uml@^1" as uml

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
  declare their own in their manifest's `relationships` (see [libraries](libraries.md#the-manifest)).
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
  with the closest kind the library has (see [Element kinds from libraries](#element-kinds-from-libraries)).
- Tags stay free labels: they no longer stand in for what a line means.
- `print` writes `->>` for `async`, `-[kind]->` for other kinds and `->` without one.

## Views and selectors

`include` and `exclude` pick what a view shows, with the selectors style blocks use:

```
view services {
  include container component      // every container and component
  exclude tag "legacy"             // …but none tagged legacy
}
view people {
  include person tag "customer" shop.web
}
```

- `*` is every element in the view's scope: the scope's children in a `view … of x` (not its
  ports, which are on its edge), every element otherwise, except what is inside a closed element
  (a library kind marked `closed`, as `fc:predefined` is): its children are its definition, which
  a `view … of` it shows, so a view of everything draws it closed. A view that names one of them
  shows it, and only the steps it names. A kind (`container`, `c4:browserapp`), a tag (`tag "legacy"`) or both
  (`container tag "legacy"`) pick from the same elements. A kind picks the kinds built on it
  too: `include bpmn:task` picks the user tasks and the service tasks, and `include process`
  the elements of `kind phase = process`. A `c4:instance` is picked as written, by `c4:instance`,
  a kind declared on it and its own tags, though it is drawn as the element its `of` names.
- A name is an element when one resolves from the view's scope (`shop.web`, or `web` inside
  `view … of shop`); otherwise it is a kind, when it is built in, a used library's or some
  element's. No element is named after a kind, so the two never meet. Anything else is an
  `Unknown element` error.
- `**` in a `view … of x` adds to `*` the scope itself, drawn as an outline round its children,
  and its neighbours: the elements outside it with a line to or from anything inside it, at any
  depth and in either direction. Each neighbour is drawn as itself (a port as its owner, whole and
  with its ports), inside an outline of its parent (one level up, and no further); a top-level neighbour is a plain box. Lines that reach
  only such an outline are not drawn. Without a scope `**` is `*`. The second star means the
  neighbours, not a deeper level: what is inside the scope's children is still lifted to them.
- `exclude` removes from whatever the view holds, the neighbours and their parents too, and a
  parent it removes is not added for its neighbour: `include **` with `exclude person` leaves
  out the people around a system. `exclude **` is `exclude *`, with a warning.
- A kind or a tag in `include` or `exclude` that picks nothing in the view is a warning.
- A view without `include` includes `*`. A scoped view whose element has nothing inside it (or
  only ports), and that names no element of its own, is a warning: it shows nothing.
- A view draws a line between two `c4:instance`s in one `c4:environment` for each line between
  what they are `of`, with that line's label, classifiers, kind, tags and look (the blocks that
  name the line too). Like a line lifted to a visible ancestor, it is drawn, not written: renaming
  or removing the container's line changes every deployment diagram, and a line written between
  the two boxes is drawn instead. A line between elements inside what they are `of`, or a view
  that draws only the nodes, gives one line between two boxes, the first, as any lifted line does.
  A drawn line cannot be named by `route` or `connector` yet.

```
view containers of shop {
  include **          // the shop's containers, in an outline of the shop, and who they talk to
}
```

## Scenarios

A scenario is the steps of one interaction, such as logging in: who sends which message to whom,
in order. It lives in the model beside the elements, as `name = scenario "Label" { … }`, and a view
`of` it draws the steps as a sequence diagram, or as numbered lines between boxes (a C4
dynamic diagram). The same participants can take part in many
scenarios, and the model's relationships stay a summary of who talks to whom.

```
model {
  user = person "User"
  web = container "Web"
  api = container "API"

  login = scenario "Log in" {
    user -> web "Log in"          // ->  call, ->> async, --> reply
    activate web
    alt "valid" {
      web --> user "Welcome"
      note "token issued" over web api
    } else "invalid" {
      web --> user "Error"
      note "logged" right of web
    }
    deactivate web
    divider "Later"
    delay "5 minutes"
    ref "Logout" over user web
    loop "every 30 s" { web ->> api "heartbeat" }
  }
}

view login of login {
  autonumber
}
```

- The steps are messages, activations, notes, refs, dividers, delays and frames. Frames are `alt`,
  `opt`, `loop`, `par`, `critical`, `break`, `group`, and UML's `seq`, `strict`, `neg`, `assert`,
  `ignore` and `consider`, each with optional `else "label" { … }` sections. Notes and refs put their text first: `note "text" over a b`, `note "text" left of a`,
  `ref "text" over a b`. A note or a ref in the old order, `note over a b "text"` or
  `ref over a b "text"`, is an error that shows the step to write.
- More steps, for UML's sequence diagrams:

  ```
  sent = user -> web "Log in"          // a named message, for the constraints below
  web -> new session "open"            // creates session: its head is drawn at the message
  destroy session                      // ends session's lifeline with a cross
  web -> lost "ping"                   // a lost message; found -> web "tick" is a found one
  [ -> web "call"                      // a gate: in through the frame's left side
  web -> ] "reply"                     // and out through its right side
  coregion over web { … }              // steps on one lifeline, in any order
  continuation "Logged in" over user web
  invariant "{balance >= 0}" over web  // a state invariant, on one lifeline
  time "{t..t+3}" at sent              // a time constraint on a named message
  duration "{0..13}" from sent to got  // a duration constraint between two messages
  sent before got                      // a general ordering
  ```

  A message has a participant at one end at least. `[` starts a message and `]` ends one; `found`
  is only a source and `lost` only a target, and where an element is named `lost` or `found` the
  word still means the end, with a warning. `new` is read as the keyword only when a name follows
  it on the same line. Message names are unique in their scenario, and `time`, `duration` and
  `before` name messages of it; another name, or an element's, is an error. A message does not
  take the name of an element or a scenario in its scope, which a constraint would read as that. Removing a
  participant removes its messages and the constraints that name them.

  The steps are read in the order they are written, a frame's branches too, `par`'s included: a
  participant that `new` creates takes no part before that message, and one that `destroy` ends
  takes no part after it, so two branches cannot each create the same participant. A coregion's
  messages start or end on its lifeline. `neg`, `assert`, `ignore` and `consider` have one
  section, without `else`. Each of these is an error that says what to move.

  A message is not named after a word that starts a step: `activate`, `deactivate`, `destroy`,
  `note`, `divider`, `delay`, `ref`, `coregion`, `continuation`, `invariant`, `time`, `duration`,
  `autonumber`, a frame's operator, `else` or `before`. A step that ends in a name (`activate`,
  `deactivate`, `destroy`, `time … at`, `duration … from … to`, `before`) has it on the same line.

- A scenario is declared in the model block or in an element. In an element its id is the
  element's id and its name (`shop.checkout`), and its steps name elements from there, as the
  element's relationships do.
- The scenario's name is one of the element names: no element may have it, and naming it where an
  element is expected (`include login`, `a -> login`) is an error that says to draw it with
  `view … of login`.
- The view decides how the steps are drawn. Which participants it draws: without `include`, every
  element the steps name; with `include`, exactly what it lists, as in any view
  (`include user web api`); `exclude` leaves one out. In a sequence the steps of a participant the
  view does not draw are not drawn, with a warning. The order of the lifelines: they come in the
  order the steps first name them, and `order api web user` puts those in that order, each pulled
  forward to just before the first one that must follow it, the others keeping their order. As in
  a layered view, it orders each two names next to each other in it: a name the view does not
  draw breaks the chain there, and the `order` is reported as not followed. With no `order`, an
  `include` whose names would have put the lifelines in another order (as `include` used to,
  names beside a wildcard or a selector too) gets a warning that shows the `order` to write.
  `autonumber` numbers the messages.

  ```
  view authentication of login {
    include user web              // these two, and no other participant
    order web user
  }
  ```

- A view of a scenario is drawn with `layout sequence`; without a `layout` statement it gets it.
  The printer writes the layout of every view of a scenario, `layout layered` included.
- With a box layout (`layered`, `fixed`, `grid`, …) the view draws the scenario on the boxes, as
  C4's dynamic diagrams do: each element the steps name is a box, drawn as in any view (with its
  ports, inside its parent when the view shows the parent), and each message is a line between
  two boxes, labelled with its number and text. The messages are numbered in order, `1.`, `2.`; a
  frame or a coregion takes one number and numbers the messages in it under that one, on through
  all its sections, `3.1`, `3.2`, and a frame in it `3.2.1`. The view draws only these lines, not
  the model's relationships, so a `connector` or `route` in it draws nothing, with a warning. An
  async message (`->>`) is drawn as an async line; a call and a reply as plain lines. A message
  to an element the view does not draw (`exclude bank.api.signin`) is drawn to its nearest drawn
  ancestor, as any line is: that is how a view zooms out. A message with no line keeps its
  number. One with an end the view does not draw at all gets a warning that names it and that
  end. One between a box and itself or a box inside it gets no line and no warning, as a written
  line there does not. A lost, found or gate message has no box at one end, so it is drawn only
  by the sequence, as the other steps are: notes, activations, refs, dividers, delays,
  constraints and frames' labels. The messages are always numbered on the boxes, so
  `autonumber` there gets a warning.
  (A sequence's `autonumber` counts the messages it draws, `1`, `2`, without an outline.)

  ```
  view signin of login {
    layout layered direction right
  }
  ```

- A scenario no view draws still gets a diagram: the host adds a view of it, named after it,
  before the default view of everything.

## Notes and decorations

Notes, free text, boxes and legends belong to one view, not to the model: they annotate a diagram
without adding elements to it, so other views of the same model stay clean.

```
view checkout of shop {
  include *
  layout layered direction right
  text "Checkout, container level" { fontSize 18 bold true }
  note consistency "Orders are eventually consistent" below db
  note "Owned by team Web" left of web
  box pci "PCI scope" around api db
  note "Check the cache TTL"
  note "Draft" at 40, -80 size 160, 60
  note legacy "Legacy: remove in Q3" below db {
    fill "#fee2e2"
    stroke "#dc2626"
  }
  legend below db
}
```

| Item                                                | Placed                                                                          |
| --------------------------------------------------- | ------------------------------------------------------------------------------- |
| `note [name] "text" [anchor] [{ look }]`            | a sticky note; attached to an element it gets a dashed line                     |
| `text [name] "text" [anchor] [{ look }]`            | free text, a title or caption                                                   |
| `box [name] ["label"] around a b … [{ look }]`      | a dashed, rounded frame around the boxes of the elements, label at the top left |
| `box [name] ["label"] at X, Y size W, H [{ look }]` | a frame at fixed coordinates                                                    |
| `legend [name] [anchor] [{ look }]`                 | a key to what the view draws (below)                                            |

An anchor is `below`, `above`, `left of` or `right of` an element of the view, or `at X, Y` with an
optional `size W, H`. Without one, text stacks above the diagram and notes and legends stack in a
column on its right. Decorations are placed after the layout, so they never move elements: one that would cover
a box, a relationship's label or another note steps further out from its element. A note wraps at 200 px.

- The name is optional and must be unique in the view; it lets edits and hosts address the item
  (the SVG carries it as `data-name`, and every decoration has `data-decoration="<index>"` and
  the class `dd-decoration dd-note|dd-text|dd-box|dd-legend`).
- The look is a block of `key value` entries, as a style block takes them, on the decoration's
  line or one to a line: `fill`, `stroke`, `strokeWidth`, `dashed` (boxes are dashed unless
  `dashed false`), `dashPattern`, `rounded`, `opacity`, `fontColor`, `fontSize`, `bold`, `italic`,
  `align`, `verticalAlign`. Any other key is a warning and is left out, since a decoration draws
  none. A `fontStyle` with bold or italic in it warns, since a decoration writes those as
  `bold true` and `italic true`; its bold and italic are read that way and any other bits stay
  `fontStyle`. The printer keeps a look on the decoration's line while that line stays within
  100 columns, and writes a longer one a key to a line. A decoration with no look of its own stays
  one line. The look of every note at once comes from the theme: its `style note` rule. The
  document's `style note` block styles elements of the kind `note`, not these notes.
- `style "…"` on a decoration is an error that shows the block to write instead
  (`text "Title" style "fontSize=18;fontStyle=1"` gives `{ fontSize 18 bold true }`), or, when the
  block is there too, says to delete the string. The block it shows holds only the keys a
  decoration draws, so a `shape=…` in the string does not carry over; a string with none of them
  (`style "shape=hexagon"`) says to delete it.
- Removing an element removes the decorations attached to it or framing it.
- On the canvas a decoration is selected by a click, as an element is (a box by a click inside it
  on nothing smaller), and Delete removes its line. Dragging a note, text or legend, or a box placed
  `at X, Y`, pins it where it is dropped: its anchor becomes `at X, Y`, its top-left corner in whole
  numbers, and its size and look stay. A note pinned so is no longer attached: it has no dashed
  line, and removing the element leaves it. A box `around` elements goes with them and is not
  dragged.
- `note`, `text`, `box`, `legend` and `around` are contextual keywords: elements can still have
  those names. In a list of names, `legend` is always a name (`include api legend db`), since a
  legend starts its own line.
  A decoration's name that is also an element's id is a warning: `note customer "VIP"` is a free
  note named `customer`, and the warning shows `note "VIP" below customer`, which attaches it.
  Inside a scenario, `note "…" over …` and `note "…" left of …` are steps, not decorations.

### Legend

A legend is a key to the view, made from what the view draws, so it never goes stale. It has no
text of its own: under the heading "Legend" it lists, each with a sample drawn as the view draws
it, in the view's theme and with the document's style rules (but without a C4 type line, which
the label beside it says):

- each element kind the view draws as a box (an element drawn as the boundary round its children
  is not one), by its library label (`User task`), C4's type for a built-in C4 kind
  (`Software System`), or its name (`Process`). A `c4:instance` is listed as what it is an instance
  of, unless its own kind's style rules, or a kind declared on it, give it a look or shape of its
  own: `Container instance`, or `Container replica` for a `kind replica = c4:instance`;
- each tag a style rule gives a look of its own, with the kind it is on:
  `Software System (external)`, `Container instance (hot)` (or `Container (hot) instance` when the
  tag is on what it is an instance of, and `Container (hot) instance (hot)` when on both). An
  element with such a tag is listed there and not under its plain kind, and a tag no rule draws
  differently is not listed;
- each line kind (`Inherits`, `Aggregates`), and each line tag with a look (`Relationship (async)`),
  with a plain line (`Relationship`) beside them when the view also draws one.

Within each of these groups, the rows come in the order the view's elements and lines are written.
In a view of a scenario it lists the participants' kinds; the messages are not listed yet.

Its look takes `fill` (the theme's background unless it says), `stroke`, `strokeWidth`, `dashed`,
`dashPattern`, `rounded` and `opacity` for its frame, and `fontColor`, `fontSize` and `italic` for
its text; any other key is a warning, and a `fontStyle` is read for its italic only. Its rows grow
with `fontSize`. A `size` smaller than its rows does not cut them: they run past the frame. A
legend placed by an element has no dashed line to it, and goes with the element when that is
removed, as a note does; a name that is also an element's id warns, and shows
`legend below <element>`. A word that starts an anchor (`below`, `above`, `left`, `right`, `at`)
or a look string (`style "…"`) is never a legend's name, so `legend left` is an anchor that lacks
its `of` and element.

```
view containers of shop {
  include **
  legend key below db { fontSize 12 }
}
```

## Connectors

A long line, or a line to a step another view draws, can be drawn as connectors instead: small
labelled symbols that say "carry on at the one with the same label". The line stays one line in the
model; only this view draws it in two parts.

```
view main {
  exclude archive
  connector "A" err -> read         // a pair of circles labelled A
  connector "P2" post -> archive    // archive is left out: an off-page connector at post
}
```

- `connector "label" line` names its line as `route` does: by its ends when no other line joins
  them (`connector "A" a -> b`), or by the relationship's name (`connector "A" retry`).
  The label is required; it is what the two connectors of a pair have in common.
- When the view shows both ends of the line, it draws a pair: a short line from the source into a
  circle, and from a second circle into the target. The line's label and classifiers go on the
  first part. Each part draws the end it touches, its role, multiplicity, qualifiers and marks (a
  diamond, an arrowhead or a cross, whether it comes from the end, a style or the line's kind), and
  none of the other end's. At its connector a part repeats the arrowhead the line has at the
  other end (a classic, open or filled block one), so the way the line goes shows there too: the
  source's part of `a -> b` runs into its circle with the line's arrowhead, and the target's part of
  `a <-> b` leaves its circle with one. No other mark is drawn at a connector: not a diamond, a
  crow's foot or UML's hollow triangle. The test is by shape, so a kind whose direction is
  drawn as some other mark (BPMN's `message`, with its hollow head, or an `async` half arrowhead)
  shows no direction at a connector yet.
- When the view shows one end and leaves the other out, it draws an off-page connector at the end it
  shows: a pentagon pointing down, with the line's label on its short line, which meets the
  pentagon as a pair's part meets its circle.
- A line between hidden descendants is drawn between their visible ancestors, as any line is, and
  so are its connectors.
- Each automatic layout places the connectors as it places nodes, each in its end's container and
  lanes. A fixed layout keeps its containers and lanes as drawn and puts each connector just off a
  side of its end, out of the source along the view's direction and into the target against it,
  and out of a port's side for a line at a port, so a connector there can fall outside its end's
  lane.
- The connectors are part of the line: clicking one selects the line, and SVG gives them the line's
  `data-id` and the class `dd-edge dd-connector`. The draw.io export writes them as draw.io's
  on-page and off-page references, each with its own short line.
- Removing the line removes its connectors, and renaming or reconnecting it rewrites the line
  the connector names, as it does a route's.
- A connector is sized for its label at the theme's size; a larger `fontSize` from the line's look
  is drawn in the connector only as large as fits it.
- One label stands for one place to carry on at: lines that share a label must end at the same
  element as the view draws it.
- Warnings: a second `connector` for the same line (the last one wins), a `route` for a line the
  view draws as connectors (it has no route of its own to bend), an empty label, one label for
  lines that end at different elements, and a connector the view cannot draw: neither end of the
  line is in the view, the view draws no line of its own between its ends (both are inside one
  element, one is inside the other, or another line already joins the same two elements), or the
  view is a scenario's, which draws steps.
- A line that ends on a line has no end of its own for a connector: the view draws it whole, with
  a warning. A line or a link (`on`) to a line drawn as connectors goes to the middle of its short
  line at the source, or at the target when only the target is drawn; the draw.io export ends it
  on that short line too.
- This is not UML's connector between parts or ports, which is a line of kind `uml:connects`.
- `connector` is a contextual keyword: in a list, as in `include api connector db`, it is the name
  of an element unless a label in quotes follows.

## Lexical rules

- Whitespace is insignificant; statements need no separators.
- Comments: `// to end of line` and `/* block */`. Both are kept in the syntax tree.
- Identifiers: `[A-Za-z_][A-Za-z0-9_]*`. Nested elements are referenced with dots: `shop.web`.
- Strings: double-quoted, with `\` escapes (`\n` is a line break), on one line. A **block
  string** spans lines: it opens with `"""` and ends at the next `"""`, with the same escapes.
  The rest of the line after the opening `"""` and the line of the closing one are dropped when
  they are blank, and so is the indentation the other lines share, so the text can be indented
  with the statement around it. Blank lines inside are kept, as empty lines:

  ```
  db = container "Orders DB" description """
    Orders and their lines.

    Archived after two years.
  """
  ```

  Block strings work wherever a string does. `format` prints a `description` that spans lines
  as a block string, and every other string with `\n`.

- Numbers: `-?digits(.digits)?`.
- Keywords are contextual: `use as model view of group classifier shape tag
description style prop include exclude layout direction spacing right left down up pin below
above at size rotate route via from to align horizontally vertically order scenario activate
deactivate note over divider delay ref autonumber alt opt loop par critical break else theme notation relationship extends node
kind text box around compartment multiplicity on source target navigable not composite shared owned
qualifier in new lost found destroy coregion continuation invariant time duration before seq
strict neg assert ignore consider connector` are
  keywords where the grammar expects one, and ordinary names elsewhere
  (`layout = container "Layout"` is fine). The old `port`
  clause and its `north south east west` are read only to report the child to write. A list of names (after `include`, `exclude`, `align`,
  `order` or `around`) ends with its line, so the next line always starts a statement of its own.
  Where both readings fit on the line, as in a selector list followed by `layout …`, the keyword
  reading wins, except for the first name after `include` or `exclude`, which is always a name:
  `include layout web` lists the elements `layout` and `web`.

## Grammar (informal)

```
Document     := (Use | ThemeDef | Theme | KindDef | StyleBlock | ModelBlock | ViewBlock)*

Use          := "use" String ("as" Name)?          // see docs/libraries.md

Theme        := "theme" QName
ThemeDef     := "theme" Name ("extends" QName)? "{" (Name Value | "node" Name "{" (Name Value)* "}")* "}"
KindDef      := "kind" Name ("=" Kind)? "{" ("shape" QName | "compartment" Name | Name Value)* "}"
StyleBlock   := "style" StyleSelector Look
Look         := "{" (Name (String | Number | Ident | QName))* "}"
StyleSelector:= ("*" | "relationship" | Kind | QName) ("tag" String)? | "tag" String   // QName: an element

ModelBlock   := "model" ModelBody
ModelBody    := "{" ModelItem* "}"
ModelItem    := ElementDecl | Relationship | Scenario | Group

ElementDecl  := Name "=" Kind Label? Property* ModelBody?
Kind         := Ident | Alias ":" Ident               // built in, declared, or a library's kind
Relationship := (Name "=")? QName Arrow QName Label? Property*
Arrow        := "->" | "<->" (both ends) | "->>" (async) | "-[" Kind "]->" | "<-[" Kind "]->"
Scenario     := Name "=" "scenario" Label? SeqBody?
Group        := "group" Label ModelBody
Property     := "classifier" String               // repeats, as tag does
              | "shape" QName                      // a base shape, or alias:shape from a library
              | "tag" String
              | "description" String
              | "style" String                     // "key=value;key=value"
              | "prop" String String               // repeatable
              | Name String                        // a line of the compartment Name, which the kind
                                                   // declares (attribute, method, slot …); repeats
              | "on" QName                         // the element this one is attached to
              | "in" QName+                        // the groups this one belongs to; after
                                                   // the facts, as it takes the names after it
              | End                                // on a line: what it says about one end
              | Name (String | QName)              // a fact its library kind declares; see below.
                                                   // Name String is the kind's fact of that
                                                   // name, else its compartment's line, else a
                                                   // fact (see Kind facts)
End          := ("source" | "target") String? EndFact*   // all on the keyword's line
EndFact      := "multiplicity" String | "navigable" | "not" "navigable" | "composite" | "shared"
              | "owned" | "qualifier" String          // qualifier repeats

ViewBlock    := "view" Name ("of" QName)? "{" ViewItem* "}"   // QName: an element or a scenario
ViewItem     := "include" Selector+
              | "exclude" Selector+
              | "layout" Algorithm ("direction" Dir | "spacing" Number)*
              | "layout" "of" QName "direction" Dir    // a container's children, in a layered view
              | "pin" QName (Placement QName | "at" Coord ("size" Coord)?)
              | "route" Line ("via" Coord+)? ("from" Coord)? ("to" Coord)?
              | "size" QName Coord                 // width, height in this view
              | "rotate" QName Number              // degrees, clockwise
              | "connector" String Line            // the line drawn as connectors labelled so
              | "align" QName QName+ ("horizontally" | "vertically")?
              | "order" QName QName+
              | "autonumber"                       // in a scenario's view: number the messages
              | "theme" QName
              | "notation" QName                   // a library's notation, alias:name
              | ("note" | "text") Name? String Anchor? Look?
              | "box" Name? String? ("around" QName+ | "at" Coord "size" Coord) Look?
              | "legend" Name? Anchor? Look?        // a key to what the view draws
Selector     := "*" | "**" | QName | QName? "tag" String  // an element, or a kind and a tag
Line         := QName | QName Arrow QName ("#" Number)?  // name, or ends
Algorithm    := Name                               // layered (default), tree, grid, radial, force, fixed, sequence
Dir          := "right" | "left" | "down" | "up"
Placement    := "below" | "above" | "left" "of" | "right" "of"
Coord        := Number "," Number
Anchor       := Placement QName | "at" Coord ("size" Coord)?

SeqBody      := "{" SeqItem* "}"
SeqItem      := (Name "=")? End MessageArrow "new"? End Label?
              | ("activate" | "deactivate" | "destroy") QName
              | "note" Label ("over" QName+ | ("left" | "right") "of" QName)
              | "divider" Label?
              | "delay" Label?
              | "ref" Label "over" QName+
              | "continuation" Label "over" QName+
              | "invariant" Label "over" QName
              | "coregion" "over" QName SeqBody
              | "time" Label "at" Name
              | "duration" Label "from" Name "to" Name
              | Name "before" Name
              | FrameKind Label? SeqBody ("else" Label? SeqBody)*
End          := QName | "lost" | "found" | "[" | "]"
MessageArrow := "->" (call) | "->>" (async) | "-->" (reply)
FrameKind    := "alt" | "opt" | "loop" | "par" | "critical" | "break" | "group"
              | "seq" | "strict" | "neg" | "assert" | "ignore" | "consider"

Label        := String
QName        := Name ("." Name)* | Alias ":" Name    // an element's id, or a library's name
```

## Semantics

| Syntax                                | Model                                                                                   |
| ------------------------------------- | --------------------------------------------------------------------------------------- |
| `web = container "Web app"` in `shop` | element `shop.web`, kind `container`, label `Web app` (the `name` field), parent `shop` |
| no label                              | the label is the element's name, `web`                                                  |
| `shape`, `description`                | element / relationship fields of the same name                                          |
| `classifier`, `tag`                   | the lists `classifiers` and `tags`, in the order written                                |
| `style "k=v;…"`, `prop "k" "v"`       | the element's or relationship's style and properties                                    |
| `a -> b "label"`                      | relationship with id `a->b` (`a->b#2`, `#3`, … for repeats)                             |
| `pay = a -> b`                        | relationship with the explicit id `pay`                                                 |
| `a.http -> b`                         | `http = port` in `a`: the line ends at that port, on `a`'s edge (see [Ports](#ports))   |
| `group "Build" { … }`                 | a group; elements inside get `group` set                                                |
| `view v of shop`                      | view scoped to the children of `shop`                                                   |
| `include *`                           | every element in scope; no `include` is `*`, or in a scenario's view every participant  |
| `include **`                          | in `view … of x`: `*`, `x` as an outline, and the elements with a line into `x`         |
| `include container tag "x"`           | the elements in scope of that kind with that tag (`kind:container tag:x`)               |
| `layout …`                            | the view's algorithm, direction and spacing (default `layered`)                         |
| `layout of api direction right`       | `DirectionHint`: `api`'s children, and theirs, flow right (layered views)               |
| `pin a below b`                       | `PinHint` with placement `Below`                                                        |
| `pin a at 10, 20 size 120, 60`        | `PinAtHint` with position and optional size (freeform opt-in)                           |
| `route a -> b via 1, 2 from … to …`   | `RouteHint`: bend points, exit and entry (0–1 of the box)                               |
| `size a 200, 80`                      | `SizeHint`: the element's size in this view, kept by every layout                       |
| `rotate a 30`                         | `RotateHint`: turned 30° clockwise about its centre (leaves only)                       |
| `connector "A" a -> b`                | `ConnectorHint`: the line drawn as a pair of connectors, or off-page at one end         |
| `align a b horizontally`              | `AlignHint` (axis defaults to horizontal)                                               |
| `order a b c`                         | `OrderHint`; in a sequence, the lifelines' order                                        |
| `login = scenario "Log in" { … }`     | `model.scenarios[]`: `{ id, name, steps }`; in an element, the id is `shop.login`       |
| `view v of login`                     | `view.scenario`: the view draws the scenario as a sequence diagram, or on the boxes     |
| `theme dark`                          | `model.theme` (in a view: `view.theme`)                                                 |
| `notation er:chen`                    | `view.notation`                                                                         |
| `theme brand extends dark { … }`      | `model.themes[]`: `{ name, extends?, …keys, nodes? }`                                   |
| `kind phase = process { … }`          | `model.kinds[]`: `{ name, base?, shape?, style?, compartments? }`                       |
| `attribute "x"` under an element      | a line of the element's compartment `attribute`: `compartments[]`: `{ name, lines }`    |
| `style container { fill "#438dd5" }`  | `model.styles[]`: `{ target: 'elements', kind, tag?, style }`                           |
| `note n "x" right of a`               | decoration `{ kind: 'note', name: 'n', placement: 'right-of' }`                         |
| `box "x" around a b`                  | decoration `{ kind: 'box', around: [a, b] }`                                            |
| `legend below a`                      | decoration `{ kind: 'legend', placement: 'below', reference: a }`                       |

A kind's name is not an id. No element, line or scenario may be named after a kind, at any level
of nesting: a built-in kind (`queue`, `decision`, …), `relationship`, `async`, `tag` (which starts a tag in a selector), a kind the file
declares, a kind an element or a line is written with, or the alias of a library the file uses
(`uml`). Each clash is an error at the name, and so is a line named after an element. Then a
word in a selector means one thing. The importers give such an element another id (`queue1`).

Element kinds are open identifiers. Any kind that is not built in or declared is accepted with a
warning; libraries add more (see below), and a document declares its own (see
[your own kinds](#your-own-kinds)). The kind says what an element is: style blocks and themes
select by it, and the BPMN export reads it. Thirteen kinds are built in, the words no notation
owns. Each draws a shape of its own, which a style block's `shape` overrides:

| Kind                               | Shape      | Kind           | Shape     |
| ---------------------------------- | ---------- | -------------- | --------- |
| `person`                           | `person`   | `start`, `end` | `stadium` |
| `system`, `container`, `component` | `rounded`  | `note`         | `note`    |
| `database`                         | `cylinder` | `group`        | `rect`    |
| `queue`                            | `queue`    | `port`         | `port`    |
| `process`                          | `rounded`  |                |           |
| `decision`                         | `rhombus`  |                |           |

C4's further kinds, UML's, BPMN's, DMN's, CMMN's, ER's, the flowchart's, AWS's and Google Cloud's are their libraries', written with the alias of a `use`
line, as any library kind is:

| Library                    | Element kinds                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                |
| -------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `use "uml@^1"`             | classifiers: `uml:class`, `uml:interface`, `uml:datatype`, `uml:enumeration`, `uml:signal`, `uml:component`, `uml:object`, `uml:part`, `uml:association`, `uml:collaboration`, `uml:collaborationuse`; packages: `uml:package`, `uml:model`, `uml:profile`, `uml:stereotype`; annotation: `uml:comment`, `uml:constraint`, `uml:generalizationset`; deployment: `uml:node`, `uml:device`, `uml:executionenvironment`, `uml:artifact`, `uml:deploymentspec`; state machines: `uml:state`, `uml:region`, `uml:initial`, `uml:final`, `uml:shallowhistory`, `uml:deephistory`, `uml:entrypoint`, `uml:exitpoint`, `uml:junction`, `uml:decision`, `uml:terminate`, `uml:fork`, `uml:join`; activities: `uml:activity`, `uml:action`, `uml:callbehavior`, `uml:sendsignal`, `uml:acceptevent`, `uml:accepttime`, `uml:objectnode`, `uml:parameternode`, `uml:inputpin`, `uml:outputpin`, `uml:flowfinal`, `uml:merge`, `uml:partition`, `uml:interruptible`, `uml:structured`, `uml:expansionregion`, `uml:expansionnode`; use cases: `uml:usecase`, `uml:actor` |
| `use "aws@^1"`             | AWS's 302 services by category (`aws:lambda`, `aws:s3`, `aws:dynamodb`, `aws:sqs`, `aws:eks`, …, built on `database`, `queue`, `container` or `component`) and 445 resources (`aws:ec2instance`, `aws:s3bucket`, `aws:iamrole`, …, built on their service's kind); other looks as shapes (`aws:users`, `aws:internetalt1`, …); `aws:service` (fact `category`); groups `aws:cloud`, `aws:region`, `aws:availabilityzone`, `aws:account`, `aws:publicsubnet`, `aws:privatesubnet`, `aws:securitygroup`, `aws:autoscalinggroup`, … (built on `group`)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                          |
| `use "bpmn@^1"`            | activities `bpmn:task`, `bpmn:usertask`, `bpmn:servicetask`, `bpmn:sendtask`, `bpmn:receivetask`, `bpmn:manualtask`, `bpmn:businessruletask`, `bpmn:scripttask`, `bpmn:subprocess`, `bpmn:transaction`, `bpmn:adhocsubprocess`, `bpmn:eventsubprocess`, `bpmn:callactivity`; events `bpmn:start`, `bpmn:catch`, `bpmn:throw`, `bpmn:boundary`, `bpmn:end`; gateways `bpmn:exclusive`, `bpmn:inclusive`, `bpmn:parallel`, `bpmn:complex`, `bpmn:eventbased`; data `bpmn:dataobject`, `bpmn:datainput`, `bpmn:dataoutput`, `bpmn:datastore`, `bpmn:message`; `bpmn:annotation`, `bpmn:group`, `bpmn:pool`, `bpmn:lane`; choreographies `bpmn:choreographytask`, `bpmn:subchoreography`, `bpmn:callchoreography`; conversations `bpmn:conversation`, `bpmn:subconversation`, `bpmn:callconversation`                                                                                                                                                                                                                                                            |
| `use "cmmn@^1"`            | the case plan `cmmn:caseplan`, `cmmn:stage`, `cmmn:planfragment`; tasks `cmmn:task`, `cmmn:humantask`, `cmmn:processtask`, `cmmn:casetask`, `cmmn:decisiontask`; `cmmn:milestone`; event listeners `cmmn:eventlistener`, `cmmn:timereventlistener`, `cmmn:usereventlistener`; `cmmn:casefileitem`; sentries' `cmmn:entrycriterion`, `cmmn:exitcriterion` (`on` a plan item); `cmmn:annotation`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                               |
| `use "c4@^1"`              | containers `c4:browserapp`, `c4:mobileapp` (built on `container`); deployment `c4:environment`, `c4:node` (fact `instances`), `c4:infrastructure`, `c4:instance` (fact `of`)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 |
| `use "dmn@^1"`             | `dmn:decision`, `dmn:businessknowledgemodel`, `dmn:decisionservice`, `dmn:inputdata`, `dmn:knowledgesource`, `dmn:annotation`, `dmn:group`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   |
| `use "er@^1"`              | `er:entity`, `er:attribute`, `er:relationship`, `er:associative`, `er:category`, `er:arc`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    |
| `use "gcp@^1"`             | Google Cloud's 205 products by category (`gcp:cloudrun`, `gcp:cloudsql`, `gcp:bigquery`, `gcp:pubsub`, `gcp:gke`, …, built on `database`, `queue`, `container` or `component`); `gcp:product` (fact `category`); boundaries `gcp:cloud`, `gcp:project`, `gcp:region`, `gcp:zone`, `gcp:subnet`, `gcp:instancegroup`, `gcp:pod` (built on `group`)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                            |
| `use "flowchart@^1" as fc` | `fc:predefined`, `fc:preparation`, `fc:manual`, `fc:auxiliary`, `fc:merge`, `fc:extract`, `fc:collate`, `fc:sort`, `fc:delay` (built on `process`); `fc:data` and, built on it, `fc:document`, `fc:documents`, `fc:manualinput`, `fc:card`, `fc:carddeck`, `fc:cardfile`, `fc:papertape`, `fc:tape`, `fc:drum`, `fc:disk`, `fc:internal`, `fc:stored`, `fc:offline`, `fc:display`; `fc:parallel`, `fc:loop`, `fc:comment`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    |

A library's kind, relationship kind, shape, theme or notation is written `alias:name`, with no
space around the colon (`uml:class`, `-[uml:inherits]->`, `shape c4:database`,
`theme acme:corporate`, `notation er:chen`). A dot joins an element's id (`shop.web`), so a name
says which it is. The old spelling with a dot, `uml.class`, is an error that shows the new one,
and so is a colon where an element goes (`a -> shop:web`), which names the dot.

They carry their drawing: a class or an object is a box with the compartments its kind declares
(see [Compartments](#compartments); an object's name underlined), and so are a data type, an
enumeration, a signal and a stereotype, headed by their keyword («dataType»); `uml:initial` and
`uml:junction` are dots and `uml:fork` and `uml:join` are bars, solid in the theme's text colour;
`uml:final` is a ring; a `uml:interface` is a lollipop with its plain name underneath; history
states are circles with H or H*, an exit point and a flow final are crossed circles and
`uml:terminate` is a cross; a send signal action has a point and an accept event action a notch, a
time event is an hourglass and a call behavior action has a rake; a component and an artifact have
their icons, devices, execution environments and deployment specifications their keywords; pins,
entry and exit points and an n-ary association have their names underneath; pools and lanes are
swimlanes with their name down the left side, and an activity partition is a swimlane with its name
at the top. A `uml:comment` is a note that is part of the model, joined to what it explains by
`-[uml:annotates]->`; a view's `note` is a remark about one picture. An element of a UML kind that
holds others is drawn in its kind's drawing: a package as a folder with its name in the tab, a node
as a box in three dimensions, a state as a rounded box with a line under its name, an activity as a
rounded box and an interruptible or expansion region as a dashed one. Such a drawing (of any UML
kind that holds others) is unfilled so that what it holds shows: a package's tab alone takes the
`fill`, and its `bodyFill` colours the rest, under the tab, as it colours a frame's body; a
drawing without a tab (a node's box, a state's rounded box, name and all) is all body, so its
`bodyFill` colours the whole of it. One that holds nothing is drawn filled with its `fill`, and its `bodyFill` does nothing until it
holds something. Each flowchart kind draws its
symbol (`fc:tape` a tape reel, `fc:parallel` two bars without a name, `fc:comment` its text beside a
bracket, and a line drawn to it on the canvas is written `-[fc:annotates]->` from it; `fc:loop` is drawn round the steps it repeats with its begin and end limits, and
`fc:predefined`'s children are its definition, drawn only in a view of it), and a flowchart
line kind its mark (`-[fc:link]->` a zig-zag, `-[fc:transport]->` a double
arrowhead). The `er` library's entity is a table of its attributes, and its line kinds
(`-[er:relates]->`, `-[er:participates]->`, `-[er:subtype]->`) draw an end's multiplicity as a
crow's foot in place of its text (see [libraries.md](libraries.md#built-in-libraries)).
Since the flowchart's operations are built on `process` and its media on `fc:data`,
`style process { … }` and `include fc:data` reach them all. The drawing goes by the library's name,
so `use "uml@^1" as u` with `u:class` draws a class too. A short name such as `class` is an unknown
kind, with a warning that says which library has it.

BPMN's kinds are one per BPMN element; what BPMN draws as a marker on it is a fact the element
states (see the library's facts in [libraries.md](libraries.md#built-in-libraries)), and its
notation is drawn from them: an event's ring by its kind and `interrupting`, its marker by
`trigger` (filled on a throw or end event), a task's icon by its kind, the markers along an
activity's bottom by `loop` and `compensation`, a choreography's bands from its `party` facts
and `initiator` (the first party's band at the top, the second's at the bottom, which is how the
BPMN import and export read and write them). `bpmn:event`, `bpmn:gateway` and `bpmn:data` are what the others are built on, so
`style bpmn:event { … }` and `include bpmn:gateway` reach every event or gateway; no element is
one of them, and declaring one is an error that lists the kinds to write. A plain `->` between
BPMN flow nodes is a sequence flow; `-[bpmn:messageflow]->`, `-[bpmn:association]->`,
`-[bpmn:dataassociation]->` and `-[bpmn:conversationlink]->` are the other lines; an
association's arrowheads are its `towards` fact (`none`, `target` or `both`). An association may
end on a named line (`note -[bpmn:association]-> pay`, a note on a sequence flow); another bpmn
line that ends on a line warns, since BPMN has none, and the export writes any line that ends on
a line as an association. An exclusive
gateway draws its X unless its style says `gatewayMarker false`.

```
use "bpmn@^1" as bpmn

model {
  review = bpmn:usertask "Review" loop parallel
  late = bpmn:boundary "2 days" on review trigger timer interrupting false
  ok = bpmn:exclusive "Approved?"
  review -> ok
}
```

The library's names before this version (`bpmn:user_task`, `bpmn:intermediate_catch_event_timer`,
`-[bpmn:message]->`, …) are errors that show what to write now: `bpmn:catch trigger timer, or
bpmn:boundary trigger timer on the activity it is on`. A style rule, a kind declaration and a
view selector take no facts, so there the error names the kind alone and says what its elements
are written as now; an old name as a `shape` says to write its elements as the kind.

Some kinds also have a size of their own, which a view's `size` line overrides: a lollipop is 24 ×
24, an actor 48 × 64 and a final node 32 × 32 (an initial node is a 28 × 28 dot, as any unnamed
circle); history states are 28 × 28, `uml:decision` and `uml:merge` 40 × 40, a pin 12 × 12 and an
entry or exit point 16 × 16. An initial node, a final node, a fork, a join, a junction, a
`uml:decision`, a `uml:merge`, a history state, a terminate, a flow final and an expansion node draw
no name unless they are given one: `begin = uml:initial` is a dot, and `begin = uml:initial "Start"`
a dot named Start.

An element with children draws as a boundary around them whatever its shape, unless it is a
draw.io import with a `style "…"` of its own, its shape is `frame`, `lifeline` or `looplimit` (a
loop, drawn with its limits above and below them), it is of a UML kind, which draws its own
drawing (above), its shape is `octagon` or `folder` and one of its kinds gives it (a library's,
such as `cmmn:stage` and `cmmn:caseplan`, or the document's), which it keeps round them (a folder
with a square tab writes its name in the tab; another shape that a style block gives draws the
boundary), or it is a `table` whose children are all `row`s, or ports (an `er:entity` and its
`er:attribute`s), which draws them as rows under its name. Its table places and sizes a row:
a `pin`, `size` or `rotate` on one, and a `route` for a line to one, is reported as ignored, and
dragging one on the canvas does nothing. A port on a row makes the table an ordinary container,
as a row has no edge of its own for it.
A library kind with a drawing of its own draws it in the boundary's top left corner, with the
name after it (an `aws:region`'s flag); see [libraries.md](libraries.md#element-kinds).

- A kind written as a shape (`a = cylinder "DB"`) or in another case (`Person`) gets a warning
  that names the kind that draws it (`database`) or the kind it misspells.
- For kinds whose outline is their meaning, a `shape` that gives them another such kind's outline
  is a warning: `style check { shape person }` for `check = decision "In stock?"`. The families
  are the person (`person`, `actor`), the decision (`rhombus`) and the start and end (`stadium`,
  `circle`, `ellipse`); within a family any shape is fine (a `start` with `shape circle`). A
  built-in library's kind draws its own look, so its outline is a family of its own unless it is
  one of these: `style paid { shape person }` for a `uml:state` is a warning too; a library read
  from disk is not checked yet. Any other kind takes any shape.

A `person` is drawn as a
stick figure with its label underneath in the theme's `labelText` colour, since the label sits on
the canvas (a style's `fontColor` overrides it, and a draw.io import's own `style` keeps draw.io's black); its fill colours the head, and the theme's
`style person { fontColor }` colours the label only when a `shape` draws the person as a filled box.

The layout algorithm is one of `layered` (the default), `tree`, `grid`, `radial`, `force`,
`fixed` and `sequence` (see the [user guide](guide/layouts.md) for what each does). Any other name
is kept but runs the layered engine, with a warning on the `layout` line.

### A clause written twice

A clause that holds one value, written twice, gets a warning at the later one, and the last valid
value wins. The rule is the same everywhere:

- an element's or a line's `description`, `shape`, `style`, `on`, `in` and `prop` of one key, and
  each fact a line's end says (a second `source` or `target` clause is a warning too, and adds
  its facts to the end's);
- a fact its library kind gives one value (all but `elements`);
- a key a `style` block, a kind's body, a theme or a decoration's look sets twice;
- the document's `theme`, and a view's `layout`, `theme`, `notation` and `autonumber`, and
  `direction` or `spacing` in one `layout`;
- in a view, a `pin … at`, `size`, `rotate` or `layout of` for one element, and a `route` or
  `connector` for one line.

A `size` and a `pin … at … size` for one element both size it, which is a warning too; there the
layout decides, not the order: a `fixed` layout draws the pin's size, the others the `size`.

A value its clause does not take, with its own message, does not replace a valid one written
before it: after `trigger timer` and `trigger timr` (a word the kind does not list), the event is
a timer; after `layout tree` and `layout treee` the view is laid out as a tree. The same goes for
an unknown `theme` and a library's theme or notation it does not have, a `notation` whose alias
no `use` declares, a style value its key does not take (`fontSize big`), an `on` or `in` that
names no element it can take, and a fact's value written in quotes where the kind takes a word,
or the other way round. The warning at the later clause then says to remove one. When
no value is valid, the last one is kept, as it would be on its own.

Clauses that add, rather than set, repeat freely: `tag`, `classifier`, a compartment's lines,
`qualifier`, an `elements` fact, `include` and `exclude`, and the hints that place relative to
other elements (`pin … below`, `align`, `order`).

## Compartments, ends and `on`

The lines in an element's compartments, what a line says about its ends and the element a
boundary event is attached to are clauses of the language, so the editor checks them, completes
them and renames what they name:

| Clause              | On           | What it says                                                                    |
| ------------------- | ------------ | ------------------------------------------------------------------------------- |
| `<compartment> "…"` | element      | one line of the compartment that word names; repeats                            |
| `source …`          | relationship | its source end: a role and the end's facts (see [a line's ends](#a-lines-ends)) |
| `target …`          | relationship | its target end, the same way                                                    |
| `on <element>`      | element      | the element or line this one is attached to, such as a boundary event's task    |
| `in <group> …`      | both         | the groups this one belongs to without being drawn inside them                  |

```
use "uml@^1"

model {
  order = uml:class "Order" classifier "entity"
    attribute "id: UUID"
    attribute "total: Money"
    method "place()"
    method "cancel()"
  first = uml:object "first: Order"
    slot "id = 42"
  paid = uml:state "Paid"
    behavior "entry / notify()"
  line = uml:class "OrderLine"
  order -[uml:associates]-> line
    source "order" multiplicity "1" composite qualifier "id: UUID"
    target "lines" multiplicity "1..*" navigable
}
```

### Compartments

A kind declares the compartments its elements draw, in order, and the word that adds a line to
each is the compartment's name. The `uml` library's kinds declare these:

| Kind              | Compartments, in drawing order                                                                    |
| ----------------- | ------------------------------------------------------------------------------------------------- |
| `uml:class`       | `parameter` (template parameters, in a dashed box in the top right corner), `attribute`, `method` |
| `uml:object`      | `slot`                                                                                            |
| `uml:interface`   | `attribute`, `method`                                                                             |
| `uml:datatype`    | `attribute`, `method`                                                                             |
| `uml:enumeration` | `literal`, `attribute`, `method`                                                                  |
| `uml:signal`      | `attribute`                                                                                       |
| `uml:stereotype`  | `attribute`                                                                                       |
| `uml:state`       | `behavior` (entry, do, exit and internal transitions)                                             |
| `uml:usecase`     | `extension`, headed "extension points"                                                            |

A document's kind declares its own with `compartment name` (see [your own kinds](#your-own-kinds)),
after those of the kind it is built on, and a library's kind with `compartments` in its manifest
(see [libraries.md](libraries.md#element-kinds)):

```
kind requirement = process {
  compartment risk
  compartment verify
}

model {
  login = requirement "Log in" risk "high" verify "by test"
}
```

- A compartment's lines are free text, which DiaDraw draws and does not read. A line is not
  something another relationship can point at: a part or a nested state that other things connect
  to is a child element.
- Clauses may go on lines of their own after the declaration's head, as above. Each
  compartment's lines keep the order they are written in, and the kind's order is the drawing's.
- An element is drawn as a box of compartments when it has a line in one, or when its kind draws
  one even empty: a `uml:class`, a `uml:datatype`, a `uml:signal` and a `uml:stereotype` always
  show their attribute compartment, a `uml:enumeration` its literals and a `uml:object` its
  slots. A `uml:state` keeps its rounded corners; a `uml:interface` with operations is a box, and
  without them a lollipop.
- A word its kind has no compartment for is an error that says which it has, or which clause was
  meant (`tech "Go"` on a container: did you mean classifier?), and the line is dropped. The core
  knows the built-in kinds, the kinds a document declares and the built-in libraries' kinds; a
  library on disk is checked by the apps and `diadraw check`, which report its kinds' lines as
  errors too. The lines of a kind nobody knows are kept, after the unknown kind's warning.
- A compartment cannot be named after another clause (`classifier`, `shape`, `tag`,
  `description`, `style`, `prop`, `multiplicity`, `on`, `source`, `target`) or an end's fact
  (`navigable`, `not`, `composite`, `shared`, `owned`, `qualifier`), a word that starts a
  statement (`group`, `use`, `model`, `view`, `theme`, `kind`), `compartment`, or an element style
  key (`fill`, …, the keys [freeform diagrams](#freeform-diagrams) list, and `abstract`,
  `interface`, `aspect`, `horizontal`, `whiteSpace`, `iconBackground`, `side`), since each reads
  as itself on a line of its own. A kind that redeclares a compartment of its base gets a warning.
- A line has no compartments: a compartment's word on a line is an error.

### `on`

- `on` names an element as a line's end does, from the innermost scope out, declared before or
  after, on the same line as `on`. It says what the element belongs to, not where it is drawn: a
  view still places it. It cannot name the element itself, what it contains, or an element
  attached to it in turn. Removing the element removes what is attached to it, and renaming it
  rewrites the `on`.
  Compartment lines and `on` belong to elements, and `source` and `target` to lines; written on
  the other, each is an error.
- The PlantUML importer writes class members as `attribute` and `method` lines (an object's as
  `slot`, an enumeration's values as `literal`), multiplicities as ends, and stereotypes as
  classifiers. The draw.io importer writes a class box's rows (draw.io's stacked list with a UML
  member, a divider or a «keyword» header) the same way, and its exporter writes them back as
  rows. Members of a kind without compartments (`class Dev <<device>> { … }`) are dropped with a
  note. draw.io's class box has two sections, so the export leaves out a kind's other
  compartments (a class's `parameter`, an enumeration's `attribute`, a state's `behavior`). The
  BPMN importer writes a boundary event's `attachedToRef` as `on`, and the BPMN export writes `on`
  back as `attachedToRef`. The CMMN importer writes an entry or exit criterion as `on` its plan
  item.
- `in` is described under [Belonging to groups: `in`](#belonging-to-groups-in).
- The property keys these replace, `uml.attributes`, `uml.methods`, `uml.sourceMultiplicity`,
  `uml.targetMultiplicity`, `bpmn.attachedTo` and `bpmn.attachedToRef`, are errors that show the
  clause to write.
- So are the BPMN keys that the bpmn library's kinds and facts replaced, each showing what to
  write: `bpmn.type` (the kind), `bpmn.loop` and `bpmn.loopType` (`loop parallel`),
  `bpmn.eventDefinitions` (`trigger timer`), `bpmn.parallelMultiple`, `bpmn.isInterrupting` and
  `bpmn.cancelActivity` (`interrupting false`), `bpmn.isForCompensation`, `bpmn.triggeredByEvent`
  (`bpmn:eventsubprocess`), `bpmn.instantiate`, `bpmn.eventGatewayType` (`parallel true`),
  `bpmn.isCollection`, `bpmn.initiatingParticipantRef` (`initiator`), `bpmn.default`, and on a
  line `bpmn.isDefault` (`default true`), `bpmn.condition` (`condition "approved"`) and
  `bpmn.associationDirection` (`towards target`). A conditional event's `bpmn.condition` stays a
  property: it is what the event's trigger names. On a bpmn kind that has no such fact the
  error says to remove the key, except an ad-hoc sub-process's or a transaction's
  `bpmn.triggeredByEvent "true"`, a BPMN attribute no fact holds, which is kept as
  `prop "bpmn.attr.triggeredByEvent"`, as the BPMN import keeps it. A kept `bpmn.attr.<name>`
  is the same error where a fact of the item's kind says that attribute on its BPMN type (a
  start's `isInterrupting`, a gateway's `default`, an association's `associationDirection`), so a
  fact has one spelling. It is also an error where the export writes the attribute itself: from
  the property the error shows (`id` on any item, a pool's `processRef`, a call activity's
  `calledElement`, a data object reference's `dataObjectRef`, a message flow's `messageRef`
  unless its `message` fact says it), or from the item (`name`, which the error shows as the
  name or the line's label, a line's `sourceRef` and `targetRef`, a group's `categoryValueRef`,
  also as `prop "bpmn.<name>"`). A message flow's `prop "bpmn.messageRef"` beside its
  `message` fact is an error too. An attribute of the BPMN schema (`implementation`,
  `messageRef`, `startQuantity`…) that the export writes back out from `prop "bpmn.<name>"` has
  that one spelling, as the import writes it (a send task's `prop "bpmn.messageRef"`), and its
  `bpmn.attr.<name>` is an error that shows it. A vendor's attribute, one whose key is retired,
  and one the export reads for something else (an event's `messageRef`, its message
  definition's; `isExecutable`, a pool's process's) stay `bpmn.attr.<name>`, as the import
  keeps them. A data association has no name in BPMN, so its label is not written. These rules
  hold on elements of kinds from no library too, by the BPMN type the export gives them (a
  `group` and a kind declared on it are a group), without the fact rules. A plain line's type
  comes from its ends at export, so its `name`, in either spelling, is only removed. The
  unprefixed `prop "bpmn.isExecutable"` off a pool, and an event's `prop "bpmn.messageRef"`
  without a message trigger (a `trigger message`, or a `trigger multiple` or
  `parallelmultiple` whose comma-separated `bpmn.triggers` lists message or lists nothing), are
  errors that show the kept spelling, or `trigger message` for an event of a bpmn kind that
  writes no trigger.

### Lines on lines

A line that has a name can be named where an element is: in an element's `on`, and as another line's
end. A UML association class and a note about a line sit `on` it, and a dependency can end on it:

```
use "uml@^1"

model {
  student = uml:class "Student"
  course = uml:class "Course"
  enrol = student -[uml:associates]-> course "enrols in"
  enrolment = uml:class "Enrolment" on enrol
    attribute "grade: Grade"
  rule = note "Closes at week 3" on enrol
  audit = uml:class "Audit"
  audit -[uml:depends]-> enrol
}
```

- Only a line declared with a name (`enrol = …`) can be named, and by that name alone: a line
  declared in an element's block is still `enrol`, not the block's path. A line without a name has
  none to write, so give it one first. An element's name wins over a line's of the same name. The
  line may be declared before or after what names it.
- What is `on` a line is drawn with a dashed link from its edge to the middle of the line, as UML
  draws an association class and a note's anchor. A line that ends on a line is drawn to the middle
  of it as a line of its own, with its arrowhead. So a note about a line is written `on` it.
- A line cannot end on itself, or on a line that ends on it in turn.
- A view draws the link, or the line on a line, when it shows both the line and the other end.
- Removing a line removes the lines that end on it, as removing an element removes the lines that
  touch it. An element on it stays, on nothing. An element `on` an element (a boundary event)
  belongs to it and goes with it, but a class or a note on a line has members and text of its own,
  which removing a line should not take. Renaming the line rewrites what names it, and a line that
  something names keeps a name.
- The draw.io importer reads the first dashed, arrowless, unlabelled edge from a shape to an edge
  as `on`, and any other edge whose end is an edge as a line on that line. The export writes both
  back as edges.

### A line's ends

`source` and `target` say what a line says about each of its ends, as UML says it of an
association's ends. The keyword takes an optional role, then the end's facts, in any order, all on
the keyword's line:

| Fact               | Says                                                                | Drawn                                                          |
| ------------------ | ------------------------------------------------------------------- | -------------------------------------------------------------- |
| `"role"`           | the role the end's element plays, right after the keyword           | beside the end                                                 |
| `multiplicity "…"` | how many there are at the end: `1`, `0..1`, `1..*`                  | beside the end, across the line; a crow's foot on an `er` line |
| `navigable`        | the other end reaches this one                                      | an open arrowhead                                              |
| `not navigable`    | it does not                                                         | a cross                                                        |
| `composite`        | the end's element is the whole, and owns the parts at the other end | a filled diamond                                               |
| `shared`           | the end's element holds the other, which lives on its own           | a hollow diamond                                               |
| `owned`            | the end is owned by the element at the other end                    | a dot                                                          |
| `qualifier "…"`    | a key that picks the other end's element; repeats                   | a box against the end's element                                |

- `composite` and `shared` go on the whole's end, where the diamond is drawn, and a qualifier on
  the end whose box it is drawn against. The text says what the reader sees; an importer or
  exporter for a UML tool, whose metamodel keeps aggregation on the other end, translates.
- An end's diamond, arrowhead or cross is part of the line's look, as its kind's drawing is: it
  goes over the kind's look and the theme, and under the style blocks that name the line, so
  `style pay { startArrow none }` still takes it off. An end that says nothing of navigability
  or aggregation keeps the arrowhead the line's look gives it.
- An end is written once, with all its facts. A fact said twice is a warning, and so is an end
  that says nothing or an empty text (`multiplicity ""`); `composite` with `shared`, or `navigable`
  with `not navigable`, is an error. In each case the last one wins.
- A fact cut short (`multiplicity` without its text, `not` without `navigable`), a misspelt one, a
  role written after the facts, or a fact without its end (`a -> b composite`) is an error that
  shows what to write.
- `navigable` has two spellings because an end has three states: it says nothing (the line's look
  decides), it is navigable (an arrowhead), or it is not (a cross). `not navigable` is UML's own
  word for the third, and `not` takes nothing else.
- The facts end with the keyword's line, so the next line always starts a clause or a statement of
  its own. `source` and `target` are names elsewhere: on a line of their own followed by `=`, `.`
  or an arrow, they start a declaration or a line (`source = queue "In"`, `target -> db`).
- The uml library's `uml:associates` is an association, drawn as a plain line. `uml:composes` and
  `uml:aggregates` are associations whose source end is preset to `composite` or `shared`: what
  `a -[uml:composes]-> b` says is what `a -[uml:associates]-> b source composite` says. A line's own
  facts go over its kind's, with a warning when one contradicts a built-in library's kind
  (`-[uml:composes]-> … source shared`), and a library declares the ends its kinds preset in
  their manifest's `ends` (see [libraries](libraries.md#the-manifest)).
- `<->` draws an arrowhead at each end and says nothing about the ends; on an association, say
  which end the other reaches with `navigable`.
- `print` writes each end that says something on a line of its own under the line's head, its
  facts in the order of the table.
- The old `multiplicity "src" "tgt"` on a line is an error that shows the ends to write
  (`source multiplicity "1" target multiplicity "*"`); its values are still read, so the drawing
  stays while the file is fixed. Changing an end in the inspector writes both ends in its place.
- The draw.io importer reads a line as a `uml:associates` with ends when it has a diamond or a
  cross at an end, or a multiplicity in a label at one of its ends and no arrowhead but an open
  one (numbered steps on a flowchart's arrows stay labels). A filled diamond is `composite`, a
  hollow one `shared`, a cross `not navigable`, an open arrowhead `navigable`, and a label at the
  end, the line's own label among them as draw.io's UML templates place it, is the end's
  multiplicity, or else its role. The arrowheads the ends read are then the ends' to say, so the
  line's own style keeps only those no end reads (a classic one, say, written out where draw.io
  draws it by default). An end later made to say its navigability or aggregation where that style
  still sets another arrowhead, or a diamond's fill, is warned, since the line's own style wins.
  The draw.io export writes the ends back as arrowheads, over an imported line's draw.io style,
  and as labels at the ends.
- The PlantUML importer reads a class diagram's associations the same way: `*--`, `o--`, `x--`
  and `-->` and `--` between class boxes (classes, objects, data types, enumerations, signals
  and stereotypes), or with a multiplicity, are `uml:associates` with ends.
- On a page of draw.io's Entity Relation palette, the importer reads crow's feet
  (`ERmandOne`, `ERone`, `ERzeroToOne`, `ERoneToMany`, `ERzeroToMany`, `ERmany`) and Chen's end
  labels (`1`, `N`, `M`, `(1,1)`) as the multiplicities of `er:relates` and `er:participates`
  lines instead (see [libraries](libraries.md#built-in-libraries)); the export writes no label for
  a multiplicity its crow's foot already draws, and redraws the crow's foot of an end edited since.

## Ports

A port is a point on an element's edge where lines end. It is a child of the built-in kind
`port`, declared in the body of the element it sits on:

```
model {
  api = component "API" {
    http = port
    admin = port "Admin"
  }
  client = container
  client -> api.http "calls"
}
style api.http { side north }
```

- `api.http` names the port as it names any child: as a line's end, in a selector, a style block
  or a hint. Being an element, a port has the clauses an element has (a `classifier` for its type,
  tags, a description). A port outside an element, or with children of its own, is an error.
- It is drawn as a small square across its owner's edge, with its name outside, beside it. Its
  owner stays a box: ports do not make it a container. A view that draws the owner draws its
  ports too, unless it excludes them (`exclude api.http`, or `exclude port` for all of them); a
  view that names a port (`include api.http`, `include port`) draws its owner with it. A port
  whose owner the view excludes, or draws only as a neighbour's outline, is left out, and a line
  to it goes to an element the view does draw, as for any child. In a sequence a port is a
  lifeline only when a step names it; named in the view alone, it stands for its owner's.
- Where it sits is presentation, so it is a style key: `side` (`north`, `south`, `east` or `west`)
  puts the port on that side, and lines to it leave and enter there; another word is a warning.
  Without `side` a port sits where its first line meets its owner, or on the west side when it
  has no line. `pin api.http at X, Y` (a drag on the canvas writes one) moves it along its
  `side` to the point nearest there, or, without a `side`, to the nearest point of its owner's
  edge. Ports on one side are kept apart.
- A kind built on `port` makes ports too: `kind socket = port { … }`, or a library's kind built
  on it.
- The `port http north` clause it replaces is an error that shows the child to write,
  `http = port`, and the style block for its side.
- The PlantUML importer writes `port`, `portin` and `portout` inside a component as its ports.

## Belonging to groups: `in`

Some groups cut across the tree of elements: an activity's partitions (swimlanes), an
interruptible region, a generalization set. An element or a line names the groups it belongs to
with `in`, and stays where it is declared:

```
kind partition = group { shape swimlane }
kind region = group { dashed true }

model {
  finance = partition "Finance"
  logistics = partition "Logistics"
  europe = partition "Europe"
  cancellable = region "Cancellable"

  bill = process "Bill" in finance europe cancellable
  pack = process "Pack" in logistics europe
  bill -> pack in cancellable          // a line is in a group too
}
```

- `in` names one group or more, each from the innermost scope out, declared before or after, on
  the same line as `in`. An element and a line can both have it; it is one clause, written once.
  On a line it goes on the head, before the `source` and `target` lines (written on an end's
  line, it ends that end's facts). After the first group, another clause's word or an end's fact
  (`tag`, `source`, `shared` …) or a compartment's line (or a text fact) ends the list; a fact
  with a word or a name does not, so facts go before `in` ([Kind facts](#kind-facts)). A top-level group with such a name goes first
  and a nested one is written by a path with a `.` (`p.source`), or goes first when an element
  there takes every such path.
- A group is any element but a port, and a line is never one. It cannot be the element itself,
  what contains it, or what it contains; naming one twice is a warning. A port is in no group
  either: it sits on its owner's edge, so `in` goes on its owner. Removing a group takes it off
  its members, and renaming it rewrites their `in`.
- How a view draws a group comes from its shape. In a `layered` view a group drawn as `swimlane`
  is a lane: its members are laid out in its band, and lanes sit side by side across the flow. When
  two lanes share a member they cross, and the lanes make a grid: one set runs across the flow,
  the other along it, as an activity's partitions in two dimensions do. When three lanes each
  share a member with the other two, they cannot make a grid: of two crossing lanes that would
  run the same way, the one declared later is drawn as a box around its members. A group of another shape
  is drawn as a box around its members, as an interruptible region is, except a category set or
  an exclusive arc, which hold lines (below). In the `tree`, `grid`, `radial` and `force`
  layouts every group is drawn as a box around its members, and in a `fixed` view so is a group
  that is not pinned; a line to a group ends on its box. A group in a container stays inside it.
- `in` is not `group "Build" { … }`, which groups the declarations written inside it.

BPMN's lanes and groups are groups of this kind. A flow node belongs to its pool and says which
lane lists it, so moving it to another lane changes one clause, not its id:

```
use "bpmn@^1" as bpmn

model {
  shop = bpmn:pool "Shop" {
    sales = bpmn:lane "Sales"
    billing = bpmn:lane "Billing"
    review = bpmn:usertask "Review order" loop parallel in sales
    charge = bpmn:servicetask "Charge card" in billing audited
    review -> charge
  }
  audited = bpmn:group "Audited"    // a group (a category value) gathers across lanes and pools
}
```

- A `bpmn:lane` owns only its child lanes (a nested lane is declared inside its lane). Anything
  else declared inside a lane is an error that shows the `in` to write.
- BPMN import and export read and write a lane's members as its `flowNodeRef`s, and a group's as
  the `categoryValueRef` of each flow element in it.
- The DMN import writes a decision service's decisions `in` it, as DMN's decisions belong to the
  model and a service only lists them, and `encapsulated true` on each that is not one of its
  outputs.
- A membership BPMN cannot say gets a warning: a lane of another process than the one the element
  is declared directly in (another pool, the pool around its sub-process, or a lane at the top of
  the model), two lanes of one lane set (`in sales billing`), or a lane and the lane that holds it.
- An automatic layout does not lay out nested lanes yet: the outer lane is not drawn as a band
  of its child lanes. A fixed view, and every imported file, draws them where they are pinned.

### Category sets and exclusive arcs

Two shapes are drawn from the lines `in` them rather than round elements: a category set and an
exclusive arc. The er library's `er:category` and `er:arc` are drawn this way, and a document's
own kinds can be too:

```
kind specialization = group { shape category }
kind exclusive = group { shape arc }

model {
  customer = system "Customer"
  individual = system "Person"
  company = system "Company"
  byKind = specialization "kind"
  individual -> customer "P" in byKind
  company -> customer "C" in byKind

  account = system "Account"
  owner = exclusive "owner"
  account -> individual "held by" in owner
  account -> company "held by" in owner
}
```

- A **category set** (`category`) is a circle between the element its lines share and their other
  ends. When the lines share their target (a specialization: `individual -> customer`), that is the
  supertype, drawn above the circle, with the subtypes below. When they share their source (a union,
  EER's category: `vehicleOwner -> individual` and `vehicleOwner -> company`), the supertypes are
  drawn above the circle, the one subtype below, and the circle shows `∪`. Each line runs between
  the circle and its other end, and one line, the stem, joins the circle to the shared element. The
  shared element is the one most of the set's lines end on, a target before a source; a line in the
  set that does not end on it is drawn on its own, with a warning, and a set with no lines is drawn
  alone, with a warning. In a view that leaves the shared element out, the set has no stem and its
  lines run as written.
- The circle shows `d` for a disjoint set and `o` for an overlapping one, and the stem is double
  when the set is complete: the facts `overlap` and `complete` that the set's kind declares, as
  `er:category` does (`byKind = er:category "kind" complete true overlap overlapping` draws `o` and
  a double stem). A fact not written takes the kind's default, disjoint and partial for
  `er:category`. A kind that declares neither, as a document's kind on `group` with `shape category`
  does, draws `d` and a single stem whatever the set states (with a warning that it has no such
  fact); for the marks, build the document's kind on `er:category`. The set's name, its
  discriminator, is written beside the circle, and a line's label is the discriminator's value for
  its subtype.
- An **exclusive arc** (`arc`) is drawn across its lines near the element they all end on, with
  a dot on each: for each instance, one of the lines holds. It takes no room in the layout, and
  its name is not drawn. An arc whose lines share no element, or that has one line, is not drawn,
  with a warning.
- Both hold lines: an element `in` one, a line that ends on an arc, and a line `in` the set it
  ends on get a warning. One with elements inside it is drawn as their container, with a warning.
- A line in a set can end on a row or a port: the stem then ends at that row's side of its table,
  or at the port. A line in a set drawn with `connector` reaches the circle by its connector at
  the end the set's lines share.
- In a `fixed` view, a line in a set is routed to or from the circle, so the `to NX, NY` of a
  `route` on it (its `from EX, EY` in a union, whose lines start at the circle) is relative to the
  circle's box, and the stem is drawn straight.

## Properties DiaDraw reads

`prop "key" "value"` stores any key. `drawio.id` marks an element imported from draw.io, whose look
is its tag blocks, kind-and-tag blocks, the blocks that name it and its own `style "…"` (see
above), and keys that start with `bpmn.` keep BPMN details for the
BPMN import and export round trip. Among them, until a trigger's details are facts: `bpmn.triggers`
lists what a `trigger multiple` event combines (`"message,timer"`), `bpmn.definitionIds` the ids
of its event definitions, and `bpmn.timer`, `bpmn.messageRef` and the like what each names. A
message flow names the message it carries with its `message` fact when the diagram draws the
message, and keeps `bpmn.messageRef` when it does not. `bpmn.element` says which BPMN type an
element was when its kind stands for several (`"implicitThrowEvent"` for a `bpmn:throw`,
`"dataStore"` for a `bpmn:datastore`, `"property"` for a process's property, a `bpmn:dataobject` BPMN
does not draw); a type the kind cannot be, or the key on a kind not from
the bpmn library, is a warning, and the kind's own type is written. `bpmn.multiplicity` keeps a
`multiple true` pool's bounds as `"min..max"` when they
are not 2..2 (`"0..10"`, `".."` for none), and `bpmn.attr.<name>` any other attribute, written back
as it was.
On a row imported from a draw.io Entity Relation table,
`drawio.key` is its key column's text where it says more than the row's facts (a numbered `FK1`;
the export writes it while it says the same facts as the row, and the marks of the row's facts,
`PK,FK`, otherwise), and `drawio.keyWidth` and `drawio.nameWidth`
the widths of its key and name cells; the draw.io export writes the row's cells back from them,
giving a type added since the import half of the row beside the key when the kept name width
leaves it no room, and at least a quarter of it otherwise.
They keep draw.io's look of the row; what the row is (`key true`, `alternate "AK1"`) prints as its
facts. On an imported er shape, a kept `drawio.style` follows the element on export: its
underline, dashes, double ellipse and double rhombus say what the element states.
`drawio.derived "1"` marks an element the draw.io import made
up for something draw.io draws as part of another shape (an event sub-process's start event, its
corner marker): the draw.io export leaves it out, unless a line is drawn to it.

## Element kinds from libraries

A library can add element kinds (its manifest's `kinds`, see [libraries.md](libraries.md#element-kinds)).
A document names them through the library's alias, as it names its shapes:

```
use "acme-platform@^1" as acme

model {
  orders = acme:service "Orders" classifier "Go"
  events = acme:topic "Order events"
  jobs = acme:queue "Jobs" {
    worker = component "Worker"
  }
  orders -> events "publishes"
}
```

- An element of a library kind draws as the kind's shape (a library drawing or a base shape) in
  the kind's colours, unless it sets its own `shape` or `style`. With children it draws as a
  boundary labelled with its classifiers, or without any with the kind's stereotype
  (`Jobs [queue]`), as C4 kinds are, with the kind's drawing, if it has one, in the corner; a kind drawn as a `looplimit` draws as a loop round them,
  and a closed kind's children are its definition, drawn only in a view of it (see `*` under
  [Views and selectors](#views-and-selectors)).
- The kind is stored as written, `acme:topic`, so the model and the printed text keep it.
- A kind whose alias no `use` declares is a parse warning. A kind the library does not have is
  a warning at the kind as written, with the library's closest kind (`er:attribute2`: did you
  mean `er:attribute`?), and the element draws as a box in the default colours. The library's
  relationship kind on an element is a warning that says to write it in an arrow, and one of its
  shapes is a warning that shows how to draw it as a shape. The built-in libraries' kinds are
  checked as the text is read, in every editor; a library on disk is checked where libraries are
  resolved (by `diadraw check`, `diadraw render` and the language server). Either way the
  document still lowers.
- Library kinds are always qualified, so they never collide with built-in kinds or with each
  other.
- A view can draw a library's kinds another way with `notation`, when the library offers one
  (see [Notations](#notations)).
- A library shape that says which kind of element it draws (its `kind` in the manifest) is a kind
  too, so `db = team.store "Orders"` draws the shape, as `db = database "Orders"` with
  `style db { shape team.store }` does. The c4 library's shapes say none: they are looks
  (`style db { shape c4:database }`), and C4's elements are the built-in kinds and the library's
  own.
- A library kind the library has renamed is an error that shows the new spelling, and one that
  is only built on (`bpmn:event`) is an error that lists the kinds built on it.

### Notations

Some diagrams have more than one drawing for the same thing: an ER model can be drawn with crow's
feet, the Chen way or in IDEF1X. A library that offers several declares them (its manifest's
`notations`, see [libraries.md](libraries.md#notations)), draws its kinds its own way by
default, and a view picks another with `notation alias:name`:

```
use "er@^1"

view lecture {
  include *
  notation er:chen
}
```

- The notation changes how the library's kinds and relationship kinds are drawn in that view
  (shape, size, style keys, and whether a line's multiplicities draw as crow's feet or text),
  never what the model says, so two views of one model can use two
  notations. Kinds of other libraries and built-in kinds are drawn as usual.
- Some notations also draw the model's elements in other places: the `er` library's `er:chen`
  draws attributes as ovals round their entity, joined to it, and a line between two entities as
  a diamond between them; `er:idef1x` draws an entity's key attributes first, above a line; and
  `er:barker` draws a subtype inside a supertype that has no attributes, with no category set. A
  supertype with attributes keeps its table, and a subtype line that shows something of its own
  (a label, a classifier, a tag, its own style, an end clause, a style block naming it, a note
  `on` it or a line to it), cannot go inside its supertype (its subtype sits in a container the
  supertype is not in, already contains the supertype, has more than one line to a supertype,
  or is in a cycle of subtype lines) or is in a set something else needs (a note `on` it, or another
  of its lines kept drawn) stays a line; its set is then drawn with all its lines. The
  document, the outline and the inspector keep the model as written, and the canvas does not move
  a box only the notation draws (a Chen diamond). The draw.io export writes these views in the
  library's own drawing, since its cells are the model's elements and lines, and `diadraw render`
  says so in a note ([libraries.md](libraries.md#notations)).
- A notation is always qualified by the library's alias, as its kinds and themes are. A bare
  name (`notation chen`) is an error that shows the spelling to write; an alias no `use`
  declares is a warning, and so is a notation the library does not have (from `diadraw check`,
  `diadraw render`, the language server and the editor). The view then draws the library's own
  way.
- One `notation` per view; a second is a warning and the last one wins. Without one, a view
  draws the library's own way. The editors offer the notations of the document's libraries in
  a picker for the current view.
- The draw.io importer writes `notation er:chen` on a page drawn with Chen's diamonds and ovals or
  EER's specialization circles, and `notation er:barker` on one with Barker's nested subtypes,
  when nothing on the page belongs to another notation (see
  [libraries](libraries.md#built-in-libraries)); a Chen oval keeps its draw.io place as a `pin`,
  and an EER circle is a category set (see
  [Category sets and exclusive arcs](#category-sets-and-exclusive-arcs)).

## Kind facts

A library kind can declare facts: clauses its elements (or lines) state about themselves, such as
what starts an event or whether a flow is the default one. A fact is written as its name and one
value after the declaration, as the other clauses are:

```
use "team-flows@^1" as flow

model {
  buyer = person
  seller = person
  paid = flow:event "Paid" trigger message
  review = flow:task "Review" loop standard
  late = flow:event "2 days" on review trigger timer interrupting false
  done = flow:end "Done"
  deal = flow:exchange "Deal" party buyer party seller initiator buyer
  review -> paid "rework" condition "missing items"
  review -> done default true
}
```

`team-flows` is the manifest example in [libraries.md](libraries.md#facts).

| A fact's type | Written as                                 | Example                     |
| ------------- | ------------------------------------------ | --------------------------- |
| values        | one of the words the kind lists            | `trigger message`           |
| `bool`        | `true` or `false`                          | `interrupting false`        |
| `text`        | a text in quotes                           | `condition "missing items"` |
| `element`     | an element, named as a line's end names it | `initiator buyer`           |
| `elements`    | one element per clause; the clause repeats | `party buyer party seller`  |

- The kind's manifest says which facts it has, and of which type
  ([libraries.md](libraries.md#facts)). An element of a kind built on a library kind (a declared
  kind, or a library shape that draws a kind) has that kind's facts too.
- A line with no kind (`->` or `<->`) takes the line facts of the library its source element's
  kind comes from (the manifest's `plainRelationship`), so `review -> done default true` says the
  flow is the default one. A line of a library kind (`-[flow:message]->`) has that kind's.
- A fact the kind does not declare, a value it does not take, a word where it takes a text (or
  the other way round) are warnings that list what the kind takes; the element still lowers. A
  fact that takes one value written twice is a warning, and the last value the kind takes counts
  (see [A clause written twice](#a-clause-written-twice)). An element a fact names
  that is not in the model is an error, and so is a fact's name at the end of its line without
  a value. The facts of a library on disk are checked by the editor, `diadraw check` and
  `render`, as its kinds are.
- A fact that is not set has the kind's default, if the manifest gives one.
- Clauses may go on lines of their own under the declaration's head, several to a line
  (`party buyer party seller`). A line that reads as a statement is one: `b person "B"` is a
  declaration missing its `=`, and so is `b person` when the kind's facts are known and none is
  close to `b`. A fact keeps
  its place when it is edited, and the printer writes facts after `on` and before tags and `in`.
- A fact whose value is a word or a name goes before an `in` on the same line, whose list of
  groups would take its words as groups: `a = er:attribute "a" key true in g`. A text fact ends
  the list, as a compartment's line does. Written after it, it is an error that says so:
  `` `key` is a fact of er:attribute: write it before `in` ``. On a line, a fact goes on the head
  or on a line of its own, not after `source` or `target`, whose facts run to the end of their
  line:
  `` `identifying` is a fact of the line: write it before `source`, or on a line of its own ``.
  An edit that adds a fact puts it before the `in`, and completion offers no fact after `in`.
- A text fact reads like a compartment's line (`alternate "AK1"`). On an element it is the fact
  when the kind declares a fact of that name; otherwise the compartment's line when the kind has
  that compartment, its own or one of a library's the host passed; otherwise a fact when the kind
  declares facts, so a misspelt `alternat "AK1"` is a warning that asks `did you mean alternate?`
  and lists the kind's compartments too. A kind of a library the parser was not given (a binding
  that parses without its host's libraries) keeps the compartment's line.
  A line has no compartments, so there it is a fact, unless the word is a compartment's and not
  a fact of the line, which is the error that says compartments belong to elements. A library
  never gives a kind a fact and a compartment of one name, counting the kinds it is built on, and
  a document's kind that declares a compartment named as a fact of its base is a warning.
- Facts are not looks: no fact may have a style key's name, an element's or a line's, and a
  style key written as a clause (`fill "#fde68a"`, or `fill` alone) is the error that says to
  write a style rule.
- A fact is written as a clause, not as a property: `prop "trigger" "timer"` on a kind of a
  built-in library that declares `trigger` is a warning that shows the clause.
- An element fact names an element from the innermost scope out, as `on` does. Renaming the
  element rewrites the fact, and removing it removes it from the fact. This holds for a library
  on disk too where the host passes its libraries to the parser, as the editors, the language
  server, MCP and the CLI do.
- The inspector shows the facts in a Facts field, one `name value` clause per line, with what the
  kind declares under it, and under an element's Facts field a pop-up for each fact of its kind
  that names one element, which sets that fact's line: the other elements, or for a
  `c4:instance`'s `of` the systems, containers, databases and queues (the kinds it can be an
  instance of). Completion after `of` (or another such fact's name) offers the same elements.
- In model JSON, an element's or a line's `facts` is a list of `{ "name", "values", "valueKind" }`,
  `valueKind` being `text` or `element` and absent for a word.

## References

A relationship's id comes from its endpoints unless it is named. Derived ids follow the
relationship: moving an endpoint changes the id, and deleting the first of two parallel ones turns `a->b#2`
into `a->b`. A route names an unnamed line by its ends, `route a -> b`, never by its derived id, and
only when no other line joins those ends: renaming an element renames the ends there too, moving
it into another container renames them as its id changes, and reconnecting a line on the canvas
rewrites its route's ends. One of several lines between the same ends is referred to by its name
and nothing else, so that deleting or reordering the others never moves a route or a connector to
another line. Where a route or a connector would need a line that has none, `print` (and so an
import) and canvas edits name it, and the inspector names a line without a name the same way when
it gives it a style: from up to four words of its label, accents folded
(`authenticate`, `Prufen` for "Prüfen"), or else from its ends (`a_b`); a keyword takes `_`
after it (`via_`), and a name that a line, an element, a kind or a style block has, or a word a
reader would take for a statement's or a value (`true`), takes `2`, `3`, …. Clearing the
name of such a line in the inspector is refused.
Naming the relationship, `pay = a -> b`, gives it the id `pay` for good: it survives endpoint changes and
reordering, and `route pay …` keeps applying (see [Relationship ids](guide/relationships.md#relationship-ids) in the user guide for when
to name one). The name is used as is, wherever the relationship is declared (it is not prefixed with
the enclosing element's path), and must be unique among relationships. It may not repeat an element's id or a kind's name, since a
style block names the line by it. Naming one relationship does not shift the derived ids of the others. `print` writes an
id that is a name as `name = …`; ids that are not names (from JSON, say) cannot be written and
come back derived.

A dotted reference resolves from the innermost scope outwards: inside `shop { … }`, `web` means
`shop.web`, and `shop.web` works anywhere. View selectors and hints resolve against the view's
scope the same way, so `view checkout of shop { pin db below web }` and
`view checkout of shop { route web -> db … }` are valid. A port is a child, so `api.http`
names the port `http` of `api` as it names any child.

## Diagnostics

Parsing never throws. The parser recovers from syntax errors on its own: a statement that does
not parse is marked, and input is skipped up to the end of its block or the next line that starts
a valid statement there, so the rest of the file still lowers. A line that starts a top-level
statement (`view v {`, `style …`) inside a block ends that block, so a missing `}` costs one
message and the next block still parses.

Each syntax error says what the parser expected and what it found (`Expected an element kind
after =, such as container, found "}"`), with skipped input quoted once and whole
(`Unexpected text "Handles orders"`). A line gets one syntax error, for its first mistake. Habits
from other languages get a hint: a colon before a label, `#` comments, `fill #fff` and `fill:` in
style blocks, commas in lists, `person a "A"` for `a = person "A"`, `tech` or `technology` for `classifier`, a
hyphen in a name, `<-` and `--` arrows, `a -> b -> c`, `a -> b` outside `model`, a view title,
`layout layered right`, `end`-terminated frames, and a look written in an element's body
(`a = process { fill "#f00" }`), which points to a style rule.

A `shape` or `style "…"` on a declaration that is not a draw.io import is an error that names the
block to write instead (`style ID { shape X k v … }`, reading the string's `k=v` and CSS-like
`k: v` parts); on a line without a name it says to name
the line first. On a note, text or box it is an error that shows the decoration's own block
(`{ fontSize 18 bold true }`).

Model errors come from the core operations and from reference resolution, at the offending span:
unknown elements (with the element a name likely misspells, or how to declare it), unknown
relationships in `route` and `connector`, duplicate ids, an element, line or scenario named after a kind, a line
named after an element, a port outside an element or with children of its own, the removed
`port http north` clause (the error shows the child to write and its style block), and bad
`use` names, repeated aliases or an alias `tag` or `relationship`, and an old name of a built-in
library's kind (the error shows the new one).

Warnings, for lines that would otherwise do nothing or something else than they say:

- an unknown element kind (with the kind it likely means, or the kind that draws a shape used as
  one), a library kind whose alias no `use` declares, a built-in library's kind that its library
  does not have (with the closest one, or what to write for its relationship kind or its shape),
  and a `shape` that contradicts its kind;
- a style key close to a known one, a word where a style key takes a number, `1` or `0` for an
  on-off key in a block, a key a note, text or box does not draw, a style block for a kind
  no element has, a port's `side` that is not `north`, `south`, `east` or `west`, and a `side` in
  a block for an element or kind that is not a port;
- a clause that holds one value written twice (the last valid one wins; see
  [A clause written twice](#a-clause-written-twice)): `description`, `shape`, `style`, `on`, `in`
  or a `prop` key on one declaration, a fact of one value, a key in one block, `layout`, `theme`,
  `notation` or `autonumber` in one view, a view's `pin … at`, `size`, `rotate` or `layout of`
  for one element, and its `route` for one line;
- a `layout of` that moves nothing: in a view whose layout is not `layered`, for the view's own
  scope (with the `layout` line to write instead), for an element the view does not draw or
  draws nothing inside, and with a `spacing`, which is the view's;
- a view's `notation` whose alias no `use` declares, or one its library does not have;
- a participant a sequence view excludes or its `include` does not pick, an `include` there that
  lists lifelines in another order than they are drawn (with the `order` to write), `autonumber` in a view that draws no scenario, and,
  in a view that draws its scenario on the boxes, `autonumber` (always numbered there), a
  `connector` or a `route`, and each message with an end the view does not draw;
- a scoped view that can show nothing;
- a closed element with children (a predefined process) that no view draws inside (no
  `view … of` it, and no view naming a step in it), and a line between an `fc:loop` and a step
  inside it;
- a second `connector` for one line in a view (the last one wins), a `route` for a line the view
  draws as connectors, a connector with an empty label or with a label that lines to other
  elements already have, a connector the view cannot draw, and one on a line that ends on a line
  (see [Connectors](#connectors));
- `shape` or `description` on a relationship (ignored).

Lines and columns are 1-based; columns count UTF-16 code units, as editors do.
`diadraw check file.draw` prints them as `file:line:column: error|warning: message`.

## Round-trip rules

1. **Lossless parse.** The tree keeps comments and whitespace.
2. **Semantic edits become text patches.** A canvas add/rename/reconnect changes the smallest span
   of text at the right place. Reconnecting rewrites only the moved endpoint, written as the
   shortest reference that resolves to the new element from where the relationship is declared,
   plus every `route` of the line, written by its new ends (a named relationship keeps its id and
   its `route name`; derived ids are derived again, so parallel relationships may renumber; see
   [the user guide](guide/relationships.md#reconnecting-a-line)). Editing an element's
   properties in the inspector (kind, label, `classifier`, `tag`, `description`, `prop`) rewrites
   just the clauses that changed, and its Shape and Style fields edit the block that names it:
   a changed value is replaced where it is written, a cleared one is deleted, and a new one is
   appended after the declaration's last clause, so comments, clause order and the element's
   body stay as they were (see [the user guide](guide/element-properties.md)). A relationship's
   label, `classifier`, arrow, `tag` and `prop` are edited the same way, and its style is the block
   that names it (a line without a name is named first, as above); a new name is written
   as `name = ` before the line (or deleted with it), and every `route` of the line follows: a new
   name is written as the route's, and a route by a name that goes is written by the line's
   ends. Style blocks and themes edited from the canvas work the same way, entry by entry: a
   changed value is rewritten in place, a dropped key's entry deleted, a new key appended to its
   block, and new blocks and theme statements go next to their kind (see [the guide](guide/styles-and-themes.md)).
   A scenario's steps edited from the Steps panel or a sequence view's canvas change only the lines of the steps the edit is
   about: a changed step is rewritten on its line, keeping its indentation and a trailing
   comment, a new one is a line of its own, and a moved step takes the comments above it along.
   When the block does not put each step on a line of its own (for example a frame on one line or
   a block comment), it is printed afresh instead, without the comments inside it, and the app
   says so (see
   [the guide](guide/scenario-steps.md)).
   Moving an element into another container on the canvas cuts its declaration, with the comment
   at the end of its line and the comment lines (or block comment) right above it, and writes it
   last in the new container's body (or the model block); every reference that names it or
   something inside it, or that is written inside it, or that its name would now hide, is written
   again as the shortest reference that resolves from where it stands, and references that still
   resolve stay as written. When the text cannot be changed in place this way (a reference
   written there could not name what it names, or a view names a scenario inside it), the move is
   refused, as a rename is, rather than printing the whole file (see
   [the guide](guide/moving.md#moving-a-box-into-a-container)).
3. **Geometric edits become hints, not coordinates.** A drag writes `pin`, `align` or `order`.
   A drag along a box's own layer writes `order` with the boxes it passed and the one it now lies
   beside; it keeps the pins along the flow and the alignments along the layer, takes the box out
   of the other `order` lines and of an `align` across the layer, and goes into the last `order`
   that named the box when that line has room for it there (see
   [the guide](guide/moving.md#placing-by-the-neighbours)).
   A note, text or legend, or a box placed at a point, is the exception: it is placed after the layout,
   so a drag pins it with its own `at X, Y` (see [Notes and decorations](#notes-and-decorations)).
4. **Freeform items still live in text.** Notes, text, boxes and legends are view-level items
   (`note`, `text`, `box`, `legend`; see [Notes and decorations](#notes-and-decorations)).
5. **Importers, not compatibility.** PlantUML, Mermaid, Structurizr and draw.io are imported into
   the model; their syntax is not parsed natively.

## Gotchas for Structurizr users

- **`*` and `**`.** In a `view … of shop`, `include *` is the shop's children only. `include **`
  adds the shop as an outline round them and the elements outside it that have a line to or
  from anything inside it. The second star means the neighbours, not a deeper level.
- **A neighbouring system is not one box.** Structurizr draws a system next to a container view
  as one box. DiaDraw draws the neighbour that the line reaches, a container say, inside an
  outline of its system.
- **`softwareSystem` is `system`.** The built-in kinds are `person`, `system`, `container` and
  `component`, with `database` and `queue` beside them; the [c4 library](libraries.md) adds
  more.
- **`technology` is a classifier.** `container "API" classifier "Go"` writes what Structurizr
  calls the technology, on elements and on lines alike, and an element may have several.
- **Shapes are kinds.** Structurizr's `cylinder` and `pipe` styles are the `database` and
  `queue` kinds: `db = database "Orders"` rather than a style on a tagged container.
- **Instances inherit their lines in the view.** A `c4:instance` takes the lines of what it is
  `of`, drawn between the instances in one `c4:environment`; there is nothing to copy, and a line
  written between two instances is drawn instead of the drawn lines.

The Structurizr importer (see [Architecture](architecture.md#integrations)) writes all of this
for you, with `include *` and the neighbours named one by one.

## Open points

Open work on the DSL and on editing it from the canvas is tracked in the
[backlog](backlog.md#dsl).
