# What a view shows

A view draws some of the elements in the file: those its `include` line picks, without those its
`exclude` line takes out ([the reference](../dsl/views-and-scenarios.md#views-and-selectors)). The
properties panel writes both lines, and so does the canvas when you add a shape to a view or remove
one from it.

## Choosing what it shows

Click an empty part of the canvas. The properties panel starts with **View**, about the view you are
looking at:

- **View of** is what the view is about: the whole diagram, one element with something inside it, or a
  scenario. It writes the name after `of`: `view checkout of shop`.
- **Shows** picks from that: **Everything** (**What is inside** for a view of an element, **Every
  participant** for a scenario), or **Only these**. A view of an element can also show it **With its
  neighbours**: `include **`, which draws the element's frame and what its lines lead to.
- **List** is there for **Only these**. Type a name, a kind or a tag and press Enter, or pick one of
  the suggestions: `shop.web`, `container`, `tag "old"`, `container tag "old"`. Several at once have
  commas between them. A name that nothing has stays in the field, and a message says why. So does
  another way to write what is on the list already, such as `db` for `shop.db`.
  The × on an entry takes it off, and so does Backspace in the empty field for the last one. A list
  with nothing on it is not written: picking **Only these** changes the view once you add something,
  and taking the last entry off goes back to the first choice under **Shows**.
- **Except** is the same kind of list, of what to leave out. It wins over **Shows**, and what is
  inside a container goes with it.
- **Number the messages** is there for a sequence diagram, and writes `autonumber`.

Each writes its own line and leaves the rest of the view as you wrote it, and Undo takes it back:

```
view checkout of shop {     // was: view checkout
  include container mail    // Only these: container, mail
  exclude tag "old"         // Except: tag "old"
}
```

**View of** can change more than the name after `of`:

- A name in the view that would find another element from there, or none, is written so that it still
  means the same one: `web` in a `view … of shop` becomes `shop.web` when the view is of the whole
  diagram. A name that found nothing stays as it is, and may find its element now. When an element
  there has the name of a line that the view's routes use, the change is refused with a message that
  names both.
- A scenario is drawn as a sequence, and anything else in layers. When the view turns into one of a
  scenario, or stops being one, the usual layout of the old kind goes, with the direction and the
  spacing on its line; a layout of another kind, such as `layout tree`, stays. `include *` goes too when
  the view becomes a scenario's, so that it shows the participants, and `autonumber` goes when it stops
  being one. A list of names, kinds and tags stays either way.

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

Undo brings the shape back where it was. Later, use the lists under **View** in the properties panel,
or edit the text: take the shape's name out of **Except** (`exclude`) if it is there, which brings back
its parts too, and otherwise put it in the **List** (`include`) again, with the names of its parts. A
name in both is not shown, because `exclude` wins. Nor is a part of a container that `exclude` names:
a warning says so when `include` names the part.
