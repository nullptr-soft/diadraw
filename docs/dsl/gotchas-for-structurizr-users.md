# Gotchas for Structurizr users

Coming from Structurizr, a few things look the same and mean something else, and a few have
another name. The Structurizr importer (see [Architecture](../architecture.md#integrations)) writes
all of this for you, with `include *` and the neighbours named one by one.

```
model {
  user = person "User"
  shop = system "Shop" {
    api = container "API" classifier "Go"
    db = database "Orders"
    api -> db "reads" classifier "SQL"
  }
  user -> shop.api "orders"
}

view containers of shop {
  include **
}
```

## Views

| Written or drawn                   | In DiaDraw                                                                                                                                                                           |
| ---------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `include *` in a `view … of shop`  | The shop's children only                                                                                                                                                             |
| `include **` in a `view … of shop` | Adds the shop as an outline round its children, and the elements outside it that have a line to or from anything inside it. The second star means the neighbours, not a deeper level |
| A neighbouring system              | Not one box, as Structurizr draws it next to a container view. DiaDraw draws the neighbour that the line reaches, a container say, inside an outline of its system                   |
| `exclude shop`                     | Reaches inside: it leaves out the shop and everything in it, so its containers need no names of their own                                                                            |

## Kinds and shapes

| In Structurizr                   | In DiaDraw                                                                                                                |
| -------------------------------- | ------------------------------------------------------------------------------------------------------------------------- |
| `softwareSystem`                 | `system`. The built-in kinds are `person`, `system`, `container` and `component`, with `database` and `queue` beside them |
| `technology`                     | A classifier: `container "API" classifier "Go"`. It is on elements and on lines alike, and an element may have several    |
| The `cylinder` and `pipe` styles | The `database` and `queue` kinds: `db = database "Orders"` rather than a style on a tagged container                      |

The [c4 library](../libraries/c4.md) adds more kinds.

## Deployment instances

Instances inherit their lines in the view. A `c4:instance` takes the lines of what it is `of`,
drawn between the instances in one `c4:environment`, so there is nothing to copy. A line written
between two instances is drawn instead of the drawn lines.
