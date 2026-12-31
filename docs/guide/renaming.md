# Renaming an element

An element's name is the identifier before `=`, such as `db` in `db = database "Orders DB"`.
Renaming changes it and every reference to it, so nothing that names the element breaks.

## How to rename

| Where                                 | How                                                                             |
| ------------------------------------- | ------------------------------------------------------------------------------- |
| The Properties panel                  | Select the element and type the new name in **Id**, under **Advanced**          |
| The canvas, on the selected element   | Choose **Edit ▸ Rename** (F2), and type it in the dialog's **Identifier** field |
| The text, on the name under the caret | **Edit ▸ Rename** (F2) too                                                      |
| VS Code                               | Rename Symbol (F2)                                                              |

Renaming `db` to `orders` in

```
model {
  shop = system "Shop" {
    web = container "Web app"
    db = database "Orders DB"
    web -> db "writes"
  }
}

view main {
  include shop.web shop.db
  pin shop.db below shop.web
}
```

changes four lines:

```
    orders = database "Orders DB"
    web -> orders "writes"
  …
  include shop.web shop.orders
  pin shop.orders below shop.web
```

## What follows the new name

| What                | How it follows                                                                                                        |
| ------------------- | --------------------------------------------------------------------------------------------------------------------- |
| References          | Relationships, views, `pin`s, `route`s, notes and sequences are rewritten where they are, so comments and layout stay |
| Its children        | They move with it                                                                                                     |
| Its own style block | The block takes the new name                                                                                          |
| Its label           | It stays. An element without a label keeps showing its id                                                             |
| The selection       | The element stays selected under its new name                                                                         |

A reference that the new name would hide is written from the top level. Inside `shop`, a
top-level `db` is written `.db` once a child of `shop` is renamed `db`.

The rename is one undo step.

## Names that are refused

A name that another element already has, or a keyword where the name is written, is refused, and
the status line says why. In **Id** the field is outlined in red while it holds such a name, and
its tooltip says why.

## See also

- To change the text on the box and keep its name, edit its **Label** in
  [Properties](element-properties.md#general).
- To move an element into another parent, drag it there on the canvas: see
  [Moving boxes](moving.md#moving-a-box-into-a-container).
- To name a line, see [Naming a relationship](relationship-properties.md#naming-a-relationship).
