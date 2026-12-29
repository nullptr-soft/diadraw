# References, diagnostics and round trip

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
reordering, and `route pay …` keeps applying (see [Relationship ids](../guide/relationships.md#relationship-ids) in the user guide for when
to name one). The name is used as is, wherever the relationship is declared (it is not prefixed with
the enclosing element's path), and must be unique among relationships. It may not repeat an element's id or a kind's name, since a
style block names the line by it. Naming one relationship does not shift the derived ids of the others. `print` writes an
id that is a name as `name = …`; ids that are not names (from JSON, say) cannot be written and
come back derived.

A dotted reference resolves from the innermost scope outwards: inside `shop { … }`, `web` means
`shop.web`, and `shop.web` works anywhere that no nearer element takes that path. A reference
that starts with a `.` is an element's whole id read from the top level, wherever it is written:
inside `shop { … }`, where `db` means `shop.db`, `.db` is the top-level `db`, and `.shop.db` is
`shop.db` from anywhere. The `.` touches the name, and no name comes right before it (`g.db` is
one name, `g .db` two, as in `in g .db`), and a statement starts with one only at the start of a line or right after a body's `{`: `web -> g .db` is an error that shows `g.db`. It works wherever an element is named: a line's ends,
`on`, `in`, a fact's element, a scenario's steps and a view's selectors, hints, routes and
decorations. `print`, imports and canvas edits write it only where no shorter name reaches the
element: a canvas edit that would otherwise make a reference read another element (a reconnect,
a rename, a move into a container, a new element that takes the name) writes that reference this
way, in place, instead of printing the file. View selectors and hints resolve against the view's
scope the same way, so `view checkout of shop { pin db below web }` and
`view checkout of shop { route web -> db … }` are valid. A port is a child, so `api.http`
names the port `http` of `api` as it names any child.

## Diagnostics

Parsing never throws. The parser recovers from syntax errors on its own: a statement that does
not parse is marked, and input is skipped up to the end of its lines (see
[Lines and statements](syntax.md#lines-and-statements)), so the rest of the file still lowers. A line that starts a top-level
statement (`view v {`, `style …`) inside a block ends that block, so a missing `}` costs one
message and the next block still parses.

Each syntax error says what the parser expected and what it found (`Expected an element kind
after =, such as container, found "}"`), with skipped input quoted once and whole
(`Unexpected text "Handles orders"`). A line gets one syntax error, for its first mistake. Habits
from other languages get a hint: a colon before a label, `#` comments, `fill #fff` and `fill:` in
style blocks, commas in lists, `person a "A"` for `a = person "A"`, `tech` or `technology` for `classifier`, a
hyphen in a name, `<-` and `--` for `->`, `a -> b -> c`, `a -> b` outside `model`, a view title,
`layout layered right`, `end`-terminated frames, a clause other than the title and `description`
in the head of `model` (`model "Shop" tag "x" {`), a second string there
(`model "Shop" "About" {`, which shows the `description` to write), and a look written in an element's body
(`a = process { fill "#f00" }`), which points to a style rule. A line that breaks
[the line rules](syntax.md#lines-and-statements) says which: a second statement on a line (`a line holds
one statement: start b on a line of its own`), a line indented under a statement that does not go
on with it, and a clause written under its statement without being indented (`a clause goes on a
line indented under its statement`).

A `shape` or `style "…"` on a declaration is an error that names the
block to write instead (`style ID { shape X k v … }`, reading the string's `k=v` and CSS-like
`k: v` parts); on a line without a name it says to name the line first. A file imported from draw.io when looks were still on its declarations reports one error for all of them. On a note, text, box or arrow it is an error that shows the decoration's own block
(`{ fontSize 18 bold true }`).

Model errors come from the core operations and from reference resolution, at the offending span:
unknown elements (with the element a name likely misspells, or how to declare it), unknown
relationships in `route` and `connector`, duplicate ids, an element, line or scenario named after a kind, a line
named after an element, a port outside an element or with children of its own, an element inside (or `in`) one
[that can't contain others](ports-and-groups.md#what-can-contain-other-elements), the removed
`port http north` clause (the error shows the child to write and its style block), the removed
`use` line (the error shows the `import` to write), bad library names in an `import`, repeated
aliases or an alias `tag` or `relationship`, an `as` on a file's `import`, and an old name of a
built-in library's kind (the error shows the new one). An `import` of a file that cannot be read
or comes back to its own file, a name declared in two files, and an error inside an imported file are errors at the
import's path (see [Models in several files](libraries-and-facts.md#models-in-several-files)).
An arrow in a view (`memo -> api`) is an error when it is written with anything but `->` (`<->` shows
`{ startArrow classic }`), when both its ends are elements (it shows the relationship to write),
when it joins a thing to itself, and when an end names another arrow, a line, or neither a
decoration of the view nor an element (an element the view does not draw is a warning; see [Arrows](decorations-and-connectors.md#arrows)).

Warnings, for lines that would otherwise do nothing or something else than they say:

- an unknown element kind (with the kind it likely means, or the kind that draws a shape used as
  one), a library kind whose alias no `import` declares, a built-in library's kind that its library
  does not have (with the closest one, or what to write for its relationship kind or its shape),
  and a `shape` that contradicts its kind;
- a style key close to a known one, a colour that is neither hex nor a web colour name (with the
  name it likely misspells, the `#` hex needs, or the name a `#` stands before), and a colour name
  in a block not in lower case, a word where a style key takes a number, `1` or `0` for an on-off
  key in a block, a key a note, text, box or arrow does not draw, a style block for a kind no
  element has, a port's `side` that is not `north`, `south`, `east` or `west`, and a `side` in a
  block for an element or kind that is not a port;
- a clause that holds one value written twice (the last valid one wins; see
  [A clause written twice](semantics.md#a-clause-written-twice)): `description`, `shape`, `style`, `on`, `in`
  or a `prop` key on one declaration, a fact of one value, a key in one block, `layout`, `theme`,
  `notation` or `autonumber` in one view, a view's `pin … at`, `size`, `rotate` or `layout of`
  for one element, its `route` for one line, and the model's title or `description` given again,
  in the same `model` head or in another `model` block;
- a `layout of` that moves nothing: in a view whose layout is not `layered`, for the view's own
  scope (with the `layout` line to write instead), for an element the view does not draw or
  draws nothing inside, and with a `spacing`, which is the view's;
- a view's `notation` whose alias no `import` declares, or one its library does not have;
- a file imported twice by one file, and one library that two files use in two ranges;
- a participant a sequence view excludes or its `include` does not pick, an `include` there that
  lists lifelines in another order than they are drawn (with the `order` to write), `autonumber` in a view that draws no scenario, and,
  in a view that draws its scenario on the boxes, `autonumber` (always numbered there), a
  `connector` or a `route`, and each message with an end the view does not draw;
- a scoped view that can show nothing;
- an element `include` names that is inside one the view's `exclude` leaves out, and a kind or a tag
  there when everything it picks is left out and some of it only because of what it is inside;
- a closed element with children (a predefined process) that no view draws inside (no
  `view … of` it, and no view naming a step in it), and a line between an `fc:loop` and a step
  inside it;
- a second `connector` for one line in a view (the last one wins), a `route` for a line the view
  draws as connectors, a connector with an empty label or with a label that lines to other
  elements already have, a connector the view cannot draw, and one on a line that ends on a line
  (see [Connectors](decorations-and-connectors.md#connectors));
- an arrow between decorations at an element the view does not draw, the same arrow written twice
  or the other way round (which a `{ startArrow classic }` says once), an arrow from a note to
  the element it is placed beside (which draws that line already), and one between a box and an
  element it is drawn around, which has no room to be drawn
  (see [Arrows](decorations-and-connectors.md#arrows));
- `shape` or `description` on a relationship (ignored).

On request, the notation check adds warnings for an element, a line or a shape that is not of the
library most of its view's boxes are of (a view's `notation` breaks a tie): `diadraw check --lint`,
the apps' Check Notation and VS Code's `diadraw.checkNotation`. It is off by default and changes
nothing that is drawn; see [Checking a view's notation](../guide/notation-check.md).

Lines and columns are 1-based; columns count UTF-16 code units, as editors do.
`diadraw check file.draw` prints them as `file:line:column: error|warning: message`.

## Round-trip rules

1. **Lossless parse.** The tree keeps comments and whitespace.
2. **Semantic edits become text patches.** A canvas add/rename/reconnect changes the smallest span
   of text at the right place. Reconnecting rewrites only the moved endpoint, written as the
   shortest reference that resolves to the new element from where the relationship is declared
   (from the top level, `.db`, when no other does),
   plus every `route` of the line, written by its new ends (a named relationship keeps its id and
   its `route name`; derived ids are derived again, so parallel relationships may renumber; see
   [the user guide](../guide/relationships.md#reconnecting-a-line)). Editing an element's
   properties in the inspector (kind, label, `classifier`, `tag`, `description`, `prop`) rewrites
   just the clauses that changed, and its Shape and Style fields edit the block that names it:
   a changed value is replaced where it is written, a cleared one is deleted, and a new one is
   appended after the declaration's last clause, so comments, clause order and the element's
   body stay as they were (see [the user guide](../guide/element-properties.md)). A relationship's
   label, `classifier`, `->` and its kind, `tag` and `prop` are edited the same way, and its style is the block
   that names it (a line without a name is named first, as above); a new name is written
   as `name = ` before the line (or deleted with it), and every `route` of the line follows: a new
   name is written as the route's, and a route by a name that goes is written by the line's
   ends. Style blocks and themes edited from the canvas work the same way, entry by entry: a
   changed value is rewritten in place, a dropped key's entry deleted, a new key appended to its
   block, and new blocks and theme statements go next to their kind (see [the guide](../guide/styles-and-themes.md)).
   A scenario's steps edited from the Steps panel or a sequence view's canvas change only the lines of the steps the edit is
   about: a changed step is rewritten on its line, keeping its indentation and a trailing
   comment, a new one is a line of its own, and a moved step takes the comments above it along.
   When the block does not put each step on a line of its own (for example a frame on one line or
   a block comment), it is printed afresh instead, without the comments inside it, and the app
   says so (see
   [the guide](../guide/scenario-steps.md)).
   Moving an element into another container on the canvas cuts its declaration, with the comment
   at the end of its line and the comment lines (or block comment) right above it, and writes it
   last in the new container's body (or the model block); every reference that names it or
   something inside it, or that is written inside it, or that its name would now hide, is written
   again as the shortest reference that resolves from where it stands (from the top level when no
   other does), and references that still resolve stay as written. A rename and a new element
   write the references their name would hide the same way. When the text cannot be changed in
   place this way (a view names a scenario inside it), the move is refused rather than printing
   the whole file (see
   [the guide](../guide/moving.md#moving-a-box-into-a-container)).
   The layout places the element in its new container, so the hints that placed it before go, in
   every view that drew it where it was: its `pin`, the `pin … at` of what it holds, each `pin`
   between them and what stayed behind, and their names in an `align` or `order` that also names
   something that stayed. Only the lines about it change. Sequence and `layout fixed` views keep theirs, and a fixed view it is
   dropped in pins it.
   Any other edit whose text would not say what the edit does is refused too, such as an element
   that hides the name of a line a view routes to.
   Imported items are not written into the file: an edit that would change one is refused,
   naming the file that declares it (see
   [Models in several files](libraries-and-facts.md#models-in-several-files)).
3. **Geometric edits become hints, not coordinates.** A drag writes `pin`, `align` or `order`,
   except into or out of a container, where the layout places the element.
   A drag along a box's own layer writes `order` with the boxes it passed and the one it now lies
   beside; it keeps the pins along the flow and the alignments along the layer, takes the box out
   of the other `order` lines and of an `align` across the layer, and goes into the last `order`
   that named the box when that line has room for it there (see
   [the guide](../guide/moving.md#placing-by-the-neighbours)).
   A note, text or legend, or a box placed at a point, is the exception: it is placed after the layout,
   so a drag pins it with its own `at X, Y` (see [Notes and decorations](decorations-and-connectors.md#notes-and-decorations)).
4. **Freeform items still live in text.** Notes, text, boxes, legends and the arrows between them
   are view-level items (`note`, `text`, `box`, `legend`, and `memo -> api`; see [Notes and decorations](decorations-and-connectors.md#notes-and-decorations)).
5. **Importers, not compatibility.** PlantUML, Mermaid, Structurizr and draw.io are imported into
   the model; their syntax is not parsed natively.

## Gotchas for Structurizr users

- **`*` and `**`.** In a `view … of shop`, `include *` is the shop's children only. `include **`
  adds the shop as an outline round them and the elements outside it that have a line to or
  from anything inside it. The second star means the neighbours, not a deeper level.
- **A neighbouring system is not one box.** Structurizr draws a system next to a container view
  as one box. DiaDraw draws the neighbour that the line reaches, a container say, inside an
  outline of its system.
- **`exclude` reaches inside.** `exclude shop` leaves out the shop and everything in it, so its
  containers need no names of their own.
- **`softwareSystem` is `system`.** The built-in kinds are `person`, `system`, `container` and
  `component`, with `database` and `queue` beside them; the [c4 library](../libraries.md) adds
  more.
- **`technology` is a classifier.** `container "API" classifier "Go"` writes what Structurizr
  calls the technology, on elements and on lines alike, and an element may have several.
- **Shapes are kinds.** Structurizr's `cylinder` and `pipe` styles are the `database` and
  `queue` kinds: `db = database "Orders"` rather than a style on a tagged container.
- **Instances inherit their lines in the view.** A `c4:instance` takes the lines of what it is
  `of`, drawn between the instances in one `c4:environment`; there is nothing to copy, and a line
  written between two instances is drawn instead of the drawn lines.

The Structurizr importer (see [Architecture](../architecture.md#integrations)) writes all of this
for you, with `include *` and the neighbours named one by one.
