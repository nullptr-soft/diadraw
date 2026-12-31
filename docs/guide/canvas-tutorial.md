# Tutorial on the canvas

In this tutorial you draw a small online shop with the mouse: who uses it, what it is made of, and
how the parts talk to each other. You type only the labels. Beside the canvas, DiaDraw writes the
diagram as text.

Open [the web app](https://nullptr-soft.github.io/diadraw/app/) or the desktop app, and choose
**File ▸ New** for an empty diagram.

## 1. Add two boxes

1. Click **Add shape** and choose **person**.
2. Double-click the figure, type `Customer` and press Enter.
3. Add a **system** the same way, and name it `Shop`.

![Customer and Shop side by side on the canvas, and the two lines that declare them in the text](images/tutorial-shapes.png)

Each shape is one line of text. `person1` is the name the canvas gave the figure, for the rest of
the text to use, and `"Customer"` is the label you typed:

```
  person1 = person "Customer"
```

## 2. Connect them

1. Click `Customer`. A round handle appears at its right side.
2. Drag that handle (1) onto `Shop` (2) and let go.

![Customer selected, with 1 at its round handle and 2 beside Shop](images/tutorial-connect.png)

`Shop` moves below `Customer`: the layout follows the arrows, and you didn't have to place
anything. The text has the line too, as `person1 -> system1`.

## 3. Say what the line means

Double-click the line, type `buys from` and press Enter.

![The label "buys from" being typed on the line between Customer and Shop](images/tutorial-label.png)

## 4. Look inside the shop

1. Click `Shop` and choose **Diagram ▸ Open inside**. The canvas is empty, and the status
   line warns about it, until the shop has a part.
2. Add a **container** and name it `Web app`.
3. Add another, and name it `API`.
4. Add a **database** and name it `Orders DB`.

![The inside of the shop: Web app, API and Orders DB in a row, in the view system1](images/tutorial-inside.png)

You now have two views of one model. The list above the canvas, at the right, says which one you
see. Choose `default` there to see the whole diagram, with the parts inside the shop, and `system1`
to come back.

Connect the parts as in step 2: `Web app` to `API`, and `API` to `Orders DB`.

## 5. Move a box

Drag `Orders DB` to the right of `API`. A red line shows when the two are level.

![Orders DB on its way to the right of API, with a red line through the middle of both](images/tutorial-move.png)

Letting go writes where the box is into this view, with numbers of your own:

```
  pin system1.database1 at 200, 89
```

Hold Option (Alt on Windows and Linux) while you drag, and it writes a rule instead of numbers: here
`align system1.container2 system1.database1`, which keeps the two level.
[Moving boxes](moving.md#placing-by-the-neighbours) lists the others.

## 6. Give it a colour

1. Click `Orders DB`, and open **Properties** with the button at the right end of the bar above the
   canvas.
2. Under **Appearance**, click the colour beside **Fill** and pick **Orange**.

![Orders DB selected, and the colours that Fill offers in the Properties panel](images/tutorial-colour.png)

The colour goes into a `style` block at the top of the text, so it holds in every view.

## What you have drawn

This is the whole document, as the view `default` shows it:

```diadraw example
style system1.database1 {
  fill "#f97316"
}

model {
  person1 = person "Customer"
  system1 = system "Shop" {
    container1 = container "Web app"
    container2 = container "API"
    database1 = database "Orders DB"
  }
  person1 -> system1 "buys from"
  system1.container1 -> system1.container2
  system1.container2 -> system1.database1
}

view default {
  include *
}

view system1 of system1 {
  include *
  pin system1.database1 at 200, 89
}
```

Save it with **File ▸ Save**, or take a picture of it with [**File ▸ Export**](exporting.md).

## Where to go next

| To                                              | Read                                                                                                              |
| ----------------------------------------------- | ----------------------------------------------------------------------------------------------------------------- |
| Build the same shop by typing                   | [The tutorial](https://nullptr-soft.github.io/diadraw/learn/tutorial/), which goes on to a sequence diagram       |
| Learn one feature at a time, inside the app     | [The app's tutorials](tutorials.md), under **Help ▸ Tutorials**                                                   |
| Give `person1` and the others names of your own | [Renaming an element](renaming.md)                                                                                |
| Draw another type of diagram                    | [Flowcharts](flowcharts.md), [UML](uml.md), [sequence diagrams](sequence-diagrams.md) or [BPMN](bpmn-diagrams.md) |
