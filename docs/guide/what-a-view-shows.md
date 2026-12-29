# What a view shows

A view draws some of the elements in the file: those its `include` line picks, without those its
`exclude` line takes out ([the reference](../dsl/views-and-scenarios.md#views-and-selectors)). The
canvas writes both lines for you when you add a shape to a view or remove one from it.

## Adding a shape

Whatever you add goes into the file, and the view you are looking at shows it: a shape or a
template from **Add shape**, a port or an interface, and what you paste or duplicate. A view that shows everything
(`include *`, or no `include` at all) needs no change for that. A view that lists its elements
gets the new one at the end of its `include` line:

```
view checkout {
  include customer shop payments   // the main parts
}
```

Here `payments` was added on the canvas. The other views keep their lines, so one that lists its
elements does not show the new shape.

An `exclude` line always wins over `include`, so the canvas leaves it as it is. When it takes out
the shape you add, such as a database in a view with `exclude database`, the shape is in the file
and a message says that the view does not show it. The same goes for a sequence diagram without
an `include`: it draws a lifeline for each participant its steps name, so a new element shows
there once a step names it.

## Removing a shape from one view

Select one or more shapes and choose **Edit ▸ Remove from this view**, or right-click them and
choose it there. They leave this view only: the file keeps the elements and their lines, and so do
the other views. **Delete** removes a shape from the whole file.

In a view that lists its elements, the shape's name goes from the `include` line. Where something
else brings it in, such as `*` or a kind, its name is added to `exclude`:

```
view overview {
  include *
  exclude audit legacy   // removed on the canvas: `legacy` was added to the line
}
```

An `include` line is never left empty, because a view without one shows everything. Removing the last
names leaves them in `include` (for a container, only its own name) and writes them in `exclude` too,
so the view is empty. A kind or a tag in `include` stays as well; when everything it picks was inside
what you removed, a warning says that it adds nothing now.

What is inside a container goes with it: `exclude shop` leaves out `shop` and all its parts, and
the parts you add to it later. Removing only a part keeps the container, and a line of that part is
then drawn to the container. In a view of one element (`view … of shop`), that element's name
takes only its outline, so removing the outline together with what is in it names each part.

What this view says about the shape goes as well: its `pin`, `size` and `rotate` lines, and a
`pin` that places another shape beside it, the routes of its lines, its name in an `align` or an
`order`, and the notes beside it. A line drawn
[as connectors](../dsl/decorations-and-connectors.md) stays while one of its ends does, as an
off-page connector to what the view leaves out. A line alone cannot be removed from a view: it is
drawn whenever both its ends are.

In a sequence diagram the lifeline goes, and so do the messages to and from it. The scenario still
has those steps, so a warning says that this view leaves them out.

## Bringing it back

Undo brings the shape back where it was. Later, edit the text: take the shape's name out of the
`exclude` line if it is there, which brings back its parts too, and otherwise write it in `include`
again, with the names of its parts. A name in both lines is not shown, because `exclude` wins. Nor is
a part of a container that `exclude` names: a warning says so when `include` names the part.
