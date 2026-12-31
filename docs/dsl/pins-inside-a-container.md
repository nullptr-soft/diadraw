# Pins inside a container

The point of `pin a.b at X, Y` counts from the top-left corner of the box `a.b` is drawn in. That
is so in every layout but a `sequence`, where a `pin` does nothing:

```
model {
  shop = system "Shop" {
    web = container "Web app"
  }
}

view main {
  include *
  pin shop at 200, 100
  pin shop.web at 40, 60
}
```

This draws `web` 40 right of `shop`'s left side and 60 below its top, at 240, 160. Moving `shop`,
by its pin or by the layout, takes `web` along, and `web` is as far from `shop`'s corner when
`shop` has no `pin`. An element in no box counts from the page's corner, 0, 0.

## Which box it is

The box is the element's own container, when the view draws it. When the view leaves that
container out, the element is drawn in no box, whatever the container itself is in. A `group`
block does not count, nor does a group the element is `in`.

| The element                                                                   | Its point counts from                              |
| ----------------------------------------------------------------------------- | -------------------------------------------------- |
| Is drawn outside its container by a notation, as `er:chen` draws an attribute | The box it is drawn in, or the page's corner       |
| Is in a turned container                                                      | Where the corner is before the container is turned |
| Is a port                                                                     | Its owner's corner                                 |

In a `layout fixed` view, an [adornment](element-style-keys.md#adornments) keeps its spot on its
parent whatever its `pin` says.

The bend points of a `route`, and the `at X, Y` of a note, text or box, always count from the
page's corner.

## The container's corner stays

A `pin … at` inside a container leaves the container's corner where it is: the container grows to
the right and down. A point left of or above the container's own padding is kept as written, over
its edge or its name.

A `pin db left of web` or `above web`, where `web` has a point and there is no room for `db`
inside the padding, is not followed, which is a warning.

Another hint can still put a box without a point past the left side or the top. The container
then grows there, and what is pinned inside goes along with its corner.

## What has no pin in a fixed view

In a `layout fixed` view, what has no `pin` goes in a row under what is pinned beside it, in its
container or on the page. A container without a `pin` goes in that row too, with what it holds.
