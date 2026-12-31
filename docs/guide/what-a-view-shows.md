# What a view shows

A view draws some of the elements in the file: those its `include` line picks, without those its
`exclude` line takes out ([the reference](../dsl/views-and-scenarios.md#views-and-selectors)).
This view shows everything except `mail`:

```diadraw example
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
    db = database "Orders"
  }
  mail = system "Mail"
  customer -> shop.web "orders"
  shop.web -> shop.db "writes"
  shop.web -> mail "sends"
}

view checkout {
  include *
  exclude mail
}
```

The properties panel writes both lines, and so does the canvas when you add a shape to a view or
remove one from it.

## Choosing what it shows

Click an empty part of the canvas. The properties panel starts with **View**, about the view you
are looking at:

| Control                 | What it picks                                                                                  | What it writes      |
| ----------------------- | ---------------------------------------------------------------------------------------------- | ------------------- |
| **View of**             | What the view is about: the whole diagram, one element with something inside it, or a scenario | The name after `of` |
| **Shows**               | What to draw of that: everything, or only what you list                                        | `include`           |
| **List**                | The names, kinds and tags to draw. It is there when **Shows** is **Only these**                | `include`           |
| **Except**              | What to leave out. It wins over **Shows**, and what is inside a container goes with it         | `exclude`           |
| **Number the messages** | Numbers on the messages. It is there for a sequence diagram                                    | `autonumber`        |

Each writes its own line and leaves the rest of the view as you wrote it, and Undo takes it back:

```
view checkout of shop {     // was: view checkout
  include container mail    // Only these: container, mail
  exclude tag "old"         // Except: tag "old"
}
```

### Shows

The choices depend on what the view is of:

| The view is of    | First choice          | Other choices                           |
| ----------------- | --------------------- | --------------------------------------- |
| The whole diagram | **Everything**        | **Only these**                          |
| An element        | **What is inside**    | **With its neighbours**, **Only these** |
| A scenario        | **Every participant** | **Only these**                          |

**With its neighbours** writes `include **`, which draws the element's frame and what its lines
lead to.

### The lists

**List** and **Except** are filled in the same way:

| To                      | Do this                                                            |
| ----------------------- | ------------------------------------------------------------------ |
| Add an entry            | Type a name, a kind or a tag and press Enter, or pick a suggestion |
| Add several at once     | Put commas between them                                            |
| Take an entry off       | Click its ×                                                        |
| Take the last entry off | Press Backspace in the empty field                                 |

An entry is written as in the text: `shop.web`, `container`, `tag "old"`, `container tag "old"`.

- A name that nothing has stays in the field, and a message says why.
- So does another way to write what is on the list already, such as `db` for `shop.db`.
- A list with nothing on it is not written. Picking **Only these** changes the view once you add
  something.
- Taking the last entry off goes back to the first choice under **Shows**.

### Changing what the view is of

**View of** can change more than the name after `of`. It keeps the names in the view meaning the
same elements:

- A name that would find another element from there, or none, is rewritten. `web` in a
  `view … of shop` becomes `shop.web` when the view is of the whole diagram.
- A name that found nothing stays as it is, and may find its element now.
- When an element there has the name of a line that the view's routes use, the change is refused
  with a message that names both.

A scenario is drawn as a sequence, and anything else in layers. When the view turns into one of a
scenario, or stops being one, some of its lines go:

| In the view                                                                  | What happens                                                               |
| ---------------------------------------------------------------------------- | -------------------------------------------------------------------------- |
| The usual layout of the old kind, with the direction and spacing on its line | Goes                                                                       |
| A layout of another kind, such as `layout tree`                              | Stays                                                                      |
| `include *`                                                                  | Goes when the view becomes a scenario's, so that it shows the participants |
| `autonumber`                                                                 | Goes when the view stops being a scenario's                                |
| A list of names, kinds and tags                                              | Stays                                                                      |

## Adding a shape

Whatever you add goes into the file, and the view you are looking at shows it: a shape or a
template from **Add shape**, a port or an interface, and what you paste or duplicate. What that
changes in the view depends on its lines:

| The view                                              | What adding a shape changes in it                  |
| ----------------------------------------------------- | -------------------------------------------------- |
| Shows everything: `include *`, or no `include` at all | Nothing                                            |
| Lists its elements                                    | The new name goes at the end of its `include` line |

```
view checkout {
  include customer shop payments   // the main parts
}
```

Here `payments` was added on the canvas. The other views keep their lines, so one that lists its
elements does not show the new shape.

Two kinds of view may not show what you add. The shape is in the file all the same, and a
message says that the view does not show it:

- A view whose `exclude` line takes the shape out, such as `exclude database` for a database.
  `exclude` always wins over `include`, so the canvas leaves it as it is.
- A sequence diagram without an `include`. It draws a lifeline for each participant its steps
  name, so a new element shows once a step names it.

## Removing a shape from one view

Select one or more shapes and choose **Edit ▸ Remove from this view**, or right-click them and
choose it there. They leave this view only: the file keeps the elements and their lines, and so
do the other views. **Delete** removes a shape from the whole file.

| What brings the shape into the view   | What removing it writes                                 |
| ------------------------------------- | ------------------------------------------------------- |
| Its name on the `include` line        | The name goes from the line                             |
| Something else, such as `*` or a kind | Its name is added to `exclude`                          |
| The last names on the `include` line  | They stay in `include` and are written in `exclude` too |

```
view overview {
  include *
  exclude audit legacy   // removed on the canvas: `legacy` was added to the line
}
```

An `include` line is never left empty, because a view without one shows everything. That is why
the last names stay in it (for a container, only its own name) and go into `exclude` too, which
leaves the view empty.

A kind or a tag in `include` stays as well. When everything it picks was inside what you removed,
a warning says that it adds nothing now.

### Containers and their parts

- What is inside a container goes with it: `exclude shop` leaves out `shop` and all its parts,
  and the parts you add to it later.
- Removing only a part keeps the container. A line of that part is then drawn to the container.
- In a view of one element (`view … of shop`), that element's name takes only its outline.
  Removing the outline together with what is in it names each part.

### What else goes from the view

What this view says about the shape goes as well:

- its `pin`, `size` and `rotate` lines
- a `pin` that places another shape beside it
- the routes of its lines
- its name in an `align` or an `order`
- the notes beside it

The lines of a removed shape follow these rules:

- A line drawn [as connectors](../dsl/connectors.md) stays while one of its ends
  does, as an off-page connector to what the view leaves out.
- A line alone cannot be removed from a view: it is drawn whenever both its ends are.
- In a sequence diagram the lifeline goes with the messages to and from it. The scenario still
  has those steps, so a warning says that this view leaves them out.

## Bringing it back

Undo brings the shape back where it was. Later, use the lists under **View** in the properties
panel, or edit the text:

| Where the shape's name is | To bring the shape back                                               |
| ------------------------- | --------------------------------------------------------------------- |
| In **Except** (`exclude`) | Take it out. That brings back its parts too                           |
| Not in **Except**         | Put it in the **List** (`include`) again, with the names of its parts |

A name in both lists is not shown, because `exclude` wins. Nor is a part of a container that
`exclude` names: a warning says so when `include` names the part.

## The order of the views

The view picker above the canvas and **Diagram ▸ Views** list the views in the order of the text.
The first one is where a diagram opens, and what the command line, the Python package and Markdown
draw when you name no view. [Presenting](panels.md#presenting) goes through the views in that order,
and a draw.io file has its pages in it.

To change that order, choose the view and then **Move “…” up** or **Move “…” down** in either list,
or drag it to its place in the picker with the mouse. A line shows where it will go. In VS Code,
both commands are in **Switch View…** and in the Command Palette.

Moving `people` up in this text:

```diadraw
// Everything there is.
view all {
  include *
}

// Who uses the shop.
view people {
  include person
}
```

gives this one:

```diadraw
// Who uses the shop.
view people {
  include person
}

// Everything there is.
view all {
  include *
}
```

The comments right above the view go with it. A blank line after a comment about the whole file
keeps that one in its place. Everything else stays where it is, and each view draws what it drew
before.

A [scenario that no view draws](../dsl/scenarios.md#a-scenario-no-view-draws) gets a view that the
text does not write. It is listed before the others and stays there, so the diagram opens on it
whatever view is the first in the text. To give it a place among them, write
`view login of login { }` for the scenario `login`.
