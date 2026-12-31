# Sequence diagrams

A sequence diagram shows who sends which message to whom, in order. In DiaDraw it is a `scenario`: a
list of steps in the model, and a view that draws it.

```diadraw example
model {
  user = person "Shopper"
  web = container "Web shop"
  pay = system "Payments"

  checkout = scenario "Check out" {
    user -> web "Pay now"
    activate web
    web -> pay "charge(card)"
    alt "accepted" {
      pay --> web "paid"
      web --> user "Thank you"
    } else "declined" {
      pay --> web "declined"
      web --> user "Try another card"
    }
    deactivate web
  }
}

view checkout of checkout {
  autonumber
}
```

The boxes are the model's own, so the same `web` can stand in a C4 view and in many scenarios.

## The steps

| To draw                         | Write                                                    |
| ------------------------------- | -------------------------------------------------------- |
| A call                          | `user -> web "Pay now"`                                  |
| A message that nobody waits for | `web ->> mail "receipt"`                                 |
| A reply                         | `web --> user "Thank you"`                               |
| A bar while someone is busy     | `activate web`, and later `deactivate web`               |
| A choice                        | `alt "accepted" { … } else "declined" { … }`             |
| Something that may happen       | `opt "has a coupon" { … }`                               |
| A repetition                    | `loop "for each line" { … }`                             |
| Things at the same time         | `par "stock" { … } else "mail" { … }`                    |
| A note                          | `note "sent within a minute" right of web`               |
| A line across the diagram       | `divider "Later"`                                        |
| A participant that joins later  | `web -> new session "open"`, with `session` in the model |

[Scenarios](../dsl/scenarios.md) has every step, with those that only UML uses.

## The view

| To                                        | Write in the view    |
| ----------------------------------------- | -------------------- |
| Number the messages                       | `autonumber`         |
| Choose the order of the lifelines         | `order user web pay` |
| Leave a participant out                   | `exclude pay`        |
| Draw numbered lines between boxes instead | `layout layered`     |

## On the canvas

| To                  | Do this                                                            |
| ------------------- | ------------------------------------------------------------------ |
| Start one           | Choose **New sequence diagram…** in the view picker                |
| Add a message       | Drag from one lifeline to another                                  |
| Add another step    | **Add…** in the **Steps** panel, in Properties                     |
| Move a step         | Drag it up or down                                                 |
| Change a message    | Type in its row in the Steps panel                                 |
| Number the messages | Click an empty part of the canvas and tick **Number the messages** |

[Editing a sequence diagram's steps](scenario-steps.md) describes the panel.

## Next

- **File ▸ Examples… ▸ UML ▸ Sequence checkout** is a [bigger one](examples.md#uml).
- [Import and export](import-export.md) reads Mermaid's and PlantUML's sequence diagrams.
