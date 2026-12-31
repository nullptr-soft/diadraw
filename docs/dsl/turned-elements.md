# Turned elements

A view's `rotate` turns an element with everything drawn in it, as one piece about the middle of
its box:

```
model {
  shop = system "Shop" {
    web = container "Web app"
    orders = database "Orders"
    web -> orders
  }
}

view main {
  include *
  rotate shop 30
}
```

- The children keep their places inside it, and each child's own `rotate` adds to it.
- Lines between them turn too. A line to something outside is routed to where the child ends up.
- The text on lines, and the view's notes, text and boxes, stay upright.

## Placed upright, then turned

The element is placed as it is upright and then turned.

| Written                                                    | Says                              |
| ---------------------------------------------------------- | --------------------------------- |
| A `pin` of something inside it                             | Where that is before the turn     |
| In a fixed view, the `via` of a line with both ends inside | Where the line is before the turn |
| The `via` of a line to the outside                         | Where the line is drawn           |

## What is reported as ignored

| Hint                                | When                                                                             |
| ----------------------------------- | -------------------------------------------------------------------------------- |
| `align`, `order`, `pin a.b below c` | It ties an element inside to one outside, or to the turned element itself        |
| `rotate`                            | In a sequence view                                                               |
| `rotate`                            | On a row or a port: they turn with their owner only                              |
| `rotate`                            | On a group drawn round what is `in` it (a lane), or on an arc drawn across lines |
| `rotate`                            | On an element with others in it, inside eight turned ones already                |
