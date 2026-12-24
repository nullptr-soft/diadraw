# Selecting and moving several elements

- **A group move pins every box.** Dragging one of several selected boxes moves them all by the
  grabbed box's offset and writes `pin … at` for each, as one batch (one undo step), whatever the
  layout. Placing a whole group by its neighbours (Option/Alt) has no clear meaning, so a group
  always lands where it is let go. In a fixed view, lines whose two ends both move keep their
  bend points relative to them, and a container without its own `pin … at` is left unpinned when
  all its drawn children move (it wraps them where they land), or pinned at its drawn size when
  some stay.
- **One text pass per kind of change.** `ViewEdit::move` plans against the view as it stands:
  rewrites first (they keep every index), then removals last first, then appended hints.
  `update_source` patches each such run against one parse (rewrites of different hints, removals
  in falling order, hints appended to one view as one insertion), so a group move parses the text
  a few times, not once per box. A 1000-box move went from 12 s to under 100 ms (release build),
  whether the boxes were pinned, unpinned or placed by relative hints.
- **A move that rounds to nothing leaves existing pins alone.** A fraction of a unit at a high
  zoom does not rewrite an element's own `pin … at` or a route, so a group that is already pinned
  records no empty undo step; boxes placed by the layout still get their pins.
- **The band takes what it wholly encloses**, nodes by their turned bounds and explicit lines by
  every route point, so pressing inside a container never selects its siblings by accident.
  Shift or Command/Ctrl adds the band to the selection; a click on one of several selected
  boxes, without a drag, selects it alone.
- **Every canvas.** The shared C++ canvas and the web canvas (`src/apps/web/src/canvas.ts`,
  through the WebAssembly session's `move`) select and move several elements alike, and every
  native app runs the scripted test.
