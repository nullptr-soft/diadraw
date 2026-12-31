# What DiaDraw is

DiaDraw is a free program for drawing diagrams, as text and on a canvas. Both show one model: type a
line and a box appears, drag the box and the text follows.

```diadraw example title="An online shop"
model {
  customer = person "Customer"
  shop = container "Web shop"
  orders = database "Orders"
  bank = system "Bank"

  customer -> shop "buys"
  shop -> orders "stores"
  shop -> bank "charges the card"
}

view overview {
  include *
  layout direction right
}
```

## Text and canvas

| When you work in | You                                                        | DiaDraw                                                    |
| ---------------- | ---------------------------------------------------------- | ---------------------------------------------------------- |
| The text         | Say what exists and what is connected                      | Arranges the boxes and routes the lines                    |
| The canvas       | Add, connect, drag, label and colour shapes with the mouse | Writes what you did as a few lines, and leaves the rest be |

You can use one and never open the other. What is saved is the text, a small `.draw` file. A box has
no coordinates in it until you drag the box to a place of its own, so a change to a diagram reads
well in a Git diff.

## One model, many diagrams

Most drawing programs hold a page of shapes. DiaDraw holds a **model**, what exists and how it is
connected, and draws **views** of it. Change a service's label once, and every view shows it.

[DiaDraw in nine ideas](https://nullptr-soft.github.io/diadraw/learn/concepts/) explains the rest.

## What you can draw

- [Software architecture in C4](c4-diagrams.md)
- [Flowcharts](flowcharts.md)
- [Sequence diagrams](sequence-diagrams.md)
- [UML](uml.md)
- [ER diagrams of a database](er-diagrams.md)
- [Business processes in BPMN](bpmn-diagrams.md)
- [Systems on AWS and Google Cloud](cloud-diagrams.md)

For anything else, [draw freely](freeform-diagrams.md): place each shape yourself.

## If you use another tool

| You draw with                    | What changes                                                                                                                   | Your diagrams                                        |
| -------------------------------- | ------------------------------------------------------------------------------------------------------------------------------ | ---------------------------------------------------- |
| draw.io, or a canvas like it     | The layout is made for you, and you can still move things. The file is text you can read. An imported page keeps its positions | [Import `.drawio`](import-export.md#drawio)          |
| Mermaid or PlantUML              | One language for every kind of diagram that it draws, and a canvas for what is easier to drag than write                       | [Import both](import-export.md)                      |
| Structurizr                      | The same idea of a model with views, more kinds of diagram, and the canvas                                                     | [Import it](import-export.md#structurizr)            |
| A modelling tool that reads BPMN | The process is text beside your code                                                                                           | [Import `.bpmn`](import-export.md#bpmn-dmn-and-cmmn) |

## When another tool fits better

| You need                          | In DiaDraw                                                                  |
| --------------------------------- | --------------------------------------------------------------------------- |
| Several people in one diagram     | Two people can't edit it live. They can share files, links and Git branches |
| Sketches by hand                  | There is no pen                                                             |
| Charts of numbers or of schedules | There are no pie, bar or Gantt charts                                       |

## Where it runs and where your diagrams stay

The [web app](https://nullptr-soft.github.io/diadraw/app/) needs no installation and no account.
There is also a desktop app, a command line, an extension for VS Code and more:
[Installing DiaDraw](install.md) lists them.

A diagram stays where you save it: on your disk, in the browser, or in
[your own Google Drive or OneDrive](cloud-storage.md). DiaDraw has no server that keeps diagrams.

DiaDraw is open source under the MIT licence. The icons of AWS and Google Cloud keep their owners'
terms: [Credits](../credits.md) lists them.

## Next

[Draw your first diagram](https://nullptr-soft.github.io/diadraw/start/first-diagram/). It takes a
few minutes, with nothing to install.
