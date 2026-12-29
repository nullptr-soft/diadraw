# Lines on one track are drawn side by side

Each layout routes a line on its own: a fixed view through its `route` bends, the layered engine's
lines out of their containers round the boxes, and the lines that leave or enter one box on a
shared trunk. Two lines could then run on top of each other for a stretch, and in a large diagram
the reader could not tell which went where. After every layout but `sequence` and `tree`, the
straight runs that two or more lines share on one track are spread across it, 4 px apart
(`kParallelLineGap`) and centred on where they were routed. 2 px, the first value tried, read as
one thick line at 100% zoom where three or more lines share a track; the owner chose 4 px. It is
presentation only (principle 1): nothing is added to the model or to what a user writes.

- **Parallel lines stay parallel**: a run keeps its direction and only moves across its track, so
  the bends at its two ends move along the runs before and after it. A line stays at right angles.
- **Fewest crossings where they part**: the runs on a track are ordered by which side each line
  turns off to, so a line leaving towards the top is drawn on the top side. Where two lines must
  cross (each turns across the other's run), they now cross visibly instead of hiding the crossing
  in a shared run.
- **Ends stay on their boxes**: an end moves along a side of its box, and only while it stays on it
  and its run leaves the box across that side. An end at a port moves the same way along the outer
  side of the port's bounding box, so lines out of one port leave it side by side, whatever its
  shape. At a diamond or round port an end off the middle then stops a little short of the drawn
  outline, more so further from the middle; the owner chose the bounding box so that a port's shape
  never keeps its lines from being spread. An end at a table's row, or on a round, diamond or turned
  element that is not a port (whose line ends on the outline), does not move, and the other runs of
  its bundle are spread beside it; a bundle with two such ends is left as routed. A run moves only
  as far as the runs before and after it keep their direction, and a line an exclusive arc crosses
  stays as routed. A label on a moved run moves with it.
- **A bundle that does not fit is squeezed, then its port grows**: a bundle too wide for the side
  it leaves is drawn closer, an eighth of the gap at a time down to half of it (2 px,
  `kMinParallelLineGap`), and a port with more lines than it holds 2 px apart grows along its
  side (`place_ports`): a 14 px port holds four lines 4 px apart, up to seven closer, and eight
  make it 16 px. The owner chose squeezing before growing, so most ports keep their size. A port
  whose size is written (`size`, or `pin … at … size`) keeps it, and so does one in a `tree` or
  `sequence` view, which spreads no lines; a side too small even at 2 px leaves the bundle as
  routed.
- **A fan turns in the order it reaches out**: lines that leave one point (a port's middle, a
  side's) and turn the same way cross unless the one that reaches further turns first. A
  `perpendicular` line turns where its 16 px stub ends, but a right-angled line can turn anywhere
  along its first run. So in a fan out of a port, or with such a slanted line, each right-angled
  turn moves out to the furthest turn of the lines that reach further, 8 px past a slanted one's,
  or to 8 px before the stub of a slanted line that reaches less far, while it keeps clear of the
  boxes. Other fans (the lines a layered engine routes out of one side) keep the engine's turns.
  Where two lines turn the same way at one place, the spread draws on the outside the one that goes
  on less steeply, a right-angled turn outside a slanted one.
- **Fewest crossings first, then narrowest**: each run takes the lowest slot clear of the runs it
  overlaps and on its side of them. On a long track where each line is better below the one
  before, that steps the lines down across the track; where that is wider than the runs around
  them leave room for, the runs take the lowest clear slots along the track instead, as wide as the
  deepest pile of overlapping runs, and cross where they part.
- **Written bends are spread too**: a `route … via` sets where a line bends, and the line is drawn
  within half the bundle's width of it. Imported draw.io diagrams, the largest ones, write bends
  for about a third of their lines. This is an exception to the exactness of `route` (principles
  4 and 5: a line's drawing can shift by a few pixels when another line joins its track), which
  the owner confirmed for this change.
- **The canvas edits what is written**: the layout keeps a moved line's points as routed
  (`EdgeRoute::routed`, `routed` in the JSON the web app reads), and the canvases (the C++ one
  of the native apps and the web one) put their bend handles there and write those back, so a
  drag never writes the spread offsets into the `route`.
- **A tree keeps its stems**: the lines from a node to its children share one stem, as an org
  chart draws them; the tree layout is left as it is.
- **How it is done**: the nudging step of orthogonal connector routing (Wybrow, Marriott and
  Stuckey, Graph Drawing 2009, as libavoid does it), with a fixed offset instead of its solver.
  On the showcase and corpus diagrams (99 views) the overlapping pairs of lines went from 116 to 9;
  most of the rest end on round BPMN shapes.
- **Left for later**: a gap that grows with the room there is (it only shrinks where a bundle does
  not fit); spreading the ends of lines that meet a box at one point along its side, as the layered
  engine already does within its channels; carrying an end on a round element that is not a port
  along its outline; slanted runs; and a way to keep a bus on purpose, which would be a `layout`
  option of the view or a style rule, not something written on the line (principle 1).
