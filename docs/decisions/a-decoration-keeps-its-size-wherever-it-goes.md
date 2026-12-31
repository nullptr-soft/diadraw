# A decoration keeps its size wherever it goes

- **A size follows any place, or none.** `size W, H` goes after a note's, a text's or a legend's
  anchor, or straight after its text: `note "Hi" right of api size 200, 80`,
  `text "Checks" size 300, 40`. It could be written only after `at X, Y`, so resizing a note beside
  an element on the canvas would have had to pin it at a point, and it would have lost its dashed
  line and stopped following the element. The owner chose keeping it attached. It is the word and
  the numbers that `size a 200, 80` and a pin's `size` already have (principles 2 and 3), in the
  view (principle 1), and only that part of the line changes (principle 5).
- **The place comes first, then the size, then the look.** Another order is an error that shows the
  right one, so one line is written one way (principle 2).
- **A box around elements takes none.** It is as large as they need; `size` and a number there is an
  error that says so, not one about an element named `size` (principle 4).
- **Both numbers are more than 0,** as for an element's `size`. Such a note drew nothing, or outside
  its box, without a word. An imported shape without a width or height is as large as its text.
- **`size` is no legend's name,** as no other word that starts a part of its line is
  ([the legend](a-views-legend-is-made-from-what-it-draws.md)). Otherwise a half-typed `legend size`
  would be a legend with that name (principle 4).

Revisit if a note should have a width alone and be as tall as its text: `size 200` is free for it.
