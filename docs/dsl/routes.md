# Routes

In a `layout fixed` view, a `route` sets a line's bend points, and where the line leaves its
source and enters its target:

```
model {
  a = process "Billing"
  b = decision "Paid?"
  check = a -> b "check"
}

view page1 {
  layout fixed
  pin a at 40, 40 size 120, 60
  pin b at 240, 30 size 100, 80
  route check via 200, 70 200, 70 from 1, 0.5 to 0, 0.5
}
```

`route a -> b via X, Y … from EX, EY to NX, NY` has three parts:

| Part   | What it sets                                               |
| ------ | ---------------------------------------------------------- |
| `via`  | The line's bend points                                     |
| `from` | Where the line leaves its source, relative to the box, 0–1 |
| `to`   | Where the line enters its target, relative to the box, 0–1 |

`from` is the end the relationship names first, also in a `route b -> a` of an `a <-> b`.

Where the line shares a track with other lines it is drawn a few pixels aside (see
[Lines on one track](#lines-on-one-track)).

## Naming the line

The line is named as other hints name elements:

| The line is named by                   | Written        | When                                |
| -------------------------------------- | -------------- | ----------------------------------- |
| Its ends, resolved in the view's scope | `route a -> b` | When no other line joins those ends |
| The relationship's name                | `route pay`    | When the relationship has a name    |

For the ends, every line from `a` to `b` counts, named or not, and a `<->` line in both
directions.

- Ends that more than one line joins are an error that asks for the line's name.
- So is a number after the ends (`route a -> b #2`): which line it picks would change when a line
  before it goes.
- The id in quotes (`route "a->b#2"`) was the spelling before, and is an error that shows the
  route to write.

`print`, importers and canvas edits write the name when the line has one, else its ends. When the
ends do not single the line out, they name it first (see
[References](references-and-diagnostics.md#a-line-that-is-named-for-you)).

In a list, as in `include api route db`, `route` is the name of an element, as every word of a
list on its line is (see [Lines and statements](syntax.md#lines-and-statements)). A `route` starts
a line of its own.

## Where the line leaves and enters

Without `from` and `to` the line leaves towards its first bend point.

A right-angled line whose `from` or `to` is on a side of an unturned box meets that side square.
When its last bend would bring it in along the side, it turns 20 pixels out from the side first.

Without a `via` the line goes round the other boxes from there. From a corner or a place inside
the box (on the slope of a diamond) it goes straight out of the box first, unless the box holds
its other end.

### Under the drawio theme

Under the `drawio` theme, a line that takes its `edgeStyle` from a tag's block, as imported ones
do, does not go round the boxes from a `from` or `to`.

With no `via`, such a line bends halfway between the two boxes, as draw.io does. It does so when
its `to` is on the side facing its source and its `from`, if any, on the side facing its target.

## Lines on one track

Lines whose straight runs would lie on one another for a stretch are drawn side by side, 4 pixels
apart and centred on the track they were routed on. That goes for every layout but `sequence` and
`tree`, and for a `route`'s track too.

| An end                                                                        | What happens to it                                                                  |
| ----------------------------------------------------------------------------- | ----------------------------------------------------------------------------------- |
| At a port                                                                     | It moves along the outer side of the port's bounding box, whatever the port's shape |
| At a diamond or round port, off the middle                                    | It stops a little short of the drawn outline                                        |
| At a table's row, or on a round, diamond or turned element that is not a port | It stays where it is                                                                |
| At any other box                                                              | It moves along its box's side                                                       |

The canvas edits a `route` as it is written, not as it is drawn (see
[Lines on one track are drawn side by side](../decisions/lines-on-one-track-are-drawn-side-by-side.md)).

### A bundle too wide for the side

A bundle too wide for the side is drawn closer, down to 2 pixels apart. So a 14 px port holds four
lines 4 pixels apart, and up to seven closer.

A port with more lines grows along its side to hold them, unless its size is written, by `size` or
by its `pin … at … size`.

### Lines that turn the same way

Lines that leave one port, or one point with a `perpendicular` line among them, and turn the same
way turn in the order they reach out, the one that goes furthest first. So they do not cross: a
right-angled line turns before or after a `perpendicular` line's stub ends.
