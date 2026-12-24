# Freeform diagrams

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
  `east` or `west`) is the side of its owner it sits on (see [Ports](ports-and-groups.md#ports)). A `frame`'s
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
  [Semantics](semantics.md)). An automatic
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
  `rounded` (rounded corners; `curved` wins when both are on), `edgeStyle` (`none` straight,
  `perpendicular` straight between 16-pixel stubs square to each end's side, `orthogonalEdgeStyle`
  at right angles; draw.io's other styles, which imported lines keep, are drawn here at right
  angles (`elbowEdgeStyle`, `isometricEdgeStyle`, `entityRelationEdgeStyle`, `segmentEdgeStyle`,
  `sideToSideEdgeStyle`, `topToBottomEdgeStyle`, `manhattanEdgeStyle`) or as the layout routes the
  line (`sequenceEdgeStyle`, `loopEdgeStyle`), and any other value is a warning; a line to itself
  or to a table row keeps its own route, and where a `perpendicular` line's stub at a port would
  cut through the port's owner, the part between its stubs goes round the owner, to the side of
  the other end's box that the shortest way round reaches, unless a `route` fixes that end or the
  box is turned),
  `startArrow`, `endArrow`, `startFill`, `endFill`, and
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
  clauses of their own (see [Compartments, ends and `on`](compartments-and-ends.md)).
- `shape`, in a style block, takes a base shape: `rect rounded ellipse circle rhombus triangle hexagon octagon cylinder
parallelogram trapezoid document cloud actor person note card step arrow process stadium cube
swimlane folder queue interface text image invisible bar frame module lifeline port delay display
stored internal tape drum documents papertape manualinput manual merge extract collate sort
offline parallel bracket cardfile looplimit table row category arc`. `bar` is a
  filled bar, a fork or join in activity diagrams; `category` (a category set's circle) and
  `arc` (Barker's exclusive arc) are drawn from the lines `in` them (see
  [Category sets and exclusive arcs](ports-and-groups.md#category-sets-and-exclusive-arcs)). A `table` draws its
  name in a header and its children as rows under it, and a `row` is such a row (an ER entity
  and its attributes; see [libraries.md](../libraries.md#element-kinds)). `delay` to `cardfile`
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
  `route a -> b via X, Y … from EX, EY to NX, NY` sets a line's bend points and where
  it leaves its source and enters its target (relative to the box, 0–1); where it shares a track
  with other lines it is drawn a few pixels aside (see below). A right-angled line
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
  name it first (see [References](references-and-diagnostics.md#references)). The id in quotes (`route "a->b#2"`) was the
  spelling before and is an error that shows the route to write. In a list, as in `include api route db`, `route`
  is still the name of an element, unless an arrow, `via`, `from` or `to` follows the next name.
  Without `from`/`to` the line leaves towards its first bend point. On the canvas of a fixed
  view, moving or resizing a box rewrites its `pin … at … size`, and dragging bend points rewrites
  its `route` (see [Drawing by hand in fixed views](../guide/fixed-views.md)).
- In every layout but `sequence` and `tree`, lines whose straight runs would lie on one another for
  a stretch are drawn side by side, 4 pixels apart and centred on the track they were routed on, a
  `route`'s too; an end moves along its box's side, and an end at a port along the port's outer
  side. A bundle too wide for the side is drawn closer, down to 2 pixels apart, so a 14 px port
  holds four lines 4 pixels apart and up to seven closer; a port with more lines grows along its
  side to hold them, unless its `size` is written (by `size` or by its `pin … at … size`). Lines
  that leave one port, or one point with a `perpendicular` line among them, and turn the same way
  turn in the order they reach out, the one that goes furthest first, so they do not cross: a
  right-angled line turns before or after a `perpendicular` line's stub ends. An end at a table's
  row, or on a round, diamond or turned shape, stays where it is. The canvas edits a `route` as it is written, not as it is drawn
  (see [Lines on one track are drawn side by
  side](../decisions/lines-on-one-track-are-drawn-side-by-side.md)).
