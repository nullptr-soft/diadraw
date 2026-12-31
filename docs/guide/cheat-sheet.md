# Cheat sheet

The part of DiaDraw's language that most diagrams need, on one page.
[The language reference](../dsl/README.md) has the rest, and [Keywords](../dsl/keywords.md) lists
every word.

## A whole document

```diadraw example
style tag "external" { fill "#e5e7eb" stroke "#6b7280" fontColor "#374151" }

model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
    db = database "Orders DB"
    web -> db "saves orders"
  }
  bank = system "Bank" tag "external"
  customer -> shop.web "buys"
  shop.web ->> bank "charges"
}

view parts of shop {
  include **
  layout direction right
  pin bank below shop.web
}
```

`model` says what exists, once. Each `view` picks, arranges and draws some of it, and a `style`
block gives a look.

`model`, `view`, `style`, `theme` and `import` go outside each other, in any order. Only `theme` may
also go in a view.

## Elements

| To                             | Write                                                         |
| ------------------------------ | ------------------------------------------------------------- |
| Declare an element             | `shop = system "Shop"`: its name, its kind and its label      |
| Say what it is built with      | `web = container "Web app" classifier "React"`                |
| Put elements inside            | `shop = system "Shop" { … }`, each on a line of its own there |
| Name an element inside another | `shop.web`                                                    |
| Mark elements to style or pick | `bank = system "Bank" tag "external"`                         |
| Frame elements without nesting | `group "Build" { … }`                                         |
| Use a library's kind           | `import "uml"`, then `order = uml:class "Order"`              |
| Break a label into lines       | `"Web\napp"`                                                  |
| Leave a comment                | `// to the end of the line`, or `/* … */`                     |

These kinds need no import: `person`, `system`, `container`, `component`, `database`, `queue`,
`process`, `decision`, `start` and `end`.

## Lines

| To                               | Write                              |
| -------------------------------- | ---------------------------------- |
| Join two elements                | `web -> db`                        |
| Label the line                   | `web -> db "saves orders"`         |
| Point both ways                  | `web <-> db`                       |
| Show an asynchronous call        | `web ->> bank`, drawn dashed       |
| Use a library's line             | `book -[uml:inherits]-> item`      |
| Name the line, to style it later | `saves = web -> db "saves orders"` |

## Views

| To                                          | Write                                                                        |
| ------------------------------------------- | ---------------------------------------------------------------------------- |
| Draw everything                             | `view all { include * }`, or no view at all                                  |
| Draw some elements                          | `include customer shop`                                                      |
| Leave one out                               | `exclude bank`                                                               |
| Draw what is inside an element              | `view parts of shop { include * }`: `parts` is its name                      |
| Draw its outline and its neighbours as well | `include **` in that view                                                    |
| Lay out from left to right                  | `layout direction right`                                                     |
| Pick another layout                         | `layout tree`, `grid`, `radial`, `force`, `fixed`, or `layered`, the default |

A view's statements each take a line. [What a view shows](what-a-view-shows.md) and
[Layouts](layouts.md) say more.

## Placing and annotating

These go in a view:

| To                                | Write                                 |
| --------------------------------- | ------------------------------------- |
| Put a box next to another         | `pin db below web`, or `right of`     |
| Put a box at a point              | `pin db at 200, 80`                   |
| Line boxes up                     | `align web db`                        |
| Change the order side by side     | `order a b c`, for boxes in one layer |
| Leave more room between the boxes | `layout spacing 60`                   |
| Add a note                        | `note "Check the cache" right of web` |
| Draw a frame round some boxes     | `box "In the cloud" around web db`    |
| Add a key to the picture          | `legend below db`                     |

## Looks

| To                            | Write                                  |
| ----------------------------- | -------------------------------------- |
| Style every element of a kind | `style container { fill "#438dd5" }`   |
| Style by a tag                | `style tag "external" { dashed true }` |
| Style one element             | `style shop.web { shape hexagon }`     |
| Style a named line            | `style saves { stroke "#b91c1c" }`     |
| Change every colour at once   | `theme dark`                           |

Most used keys: `fill`, `stroke`, `strokeWidth`, `dashed`, `rounded`, `fontColor`, `fontSize` and
`shape`. [Element style keys](../dsl/element-style-keys.md) has them all.

## Sequence diagrams

The steps are a `scenario` in the model, and a view `of` it draws them:

```diadraw example
model {
  user = person "User"
  app = system "App"

  login = scenario "Log in" {
    user -> app "name and password"
    alt "correct" {
      app --> user "home page"
    } else "wrong" {
      app --> user "try again"
    }
  }
}

view login of login {
  autonumber
}
```

`->` is a call, `-->` a reply and `->>` an asynchronous message.
[Sequence diagrams](sequence-diagrams.md) shows the frames, notes and activations.

## When something is wrong

| You see                                    | Usually it is                                                        |
| ------------------------------------------ | -------------------------------------------------------------------- |
| A warning about an unknown kind or library | A typing mistake in the kind, or a missing `import`                  |
| An error on the second thing in a line     | Two statements on one line: give each its own                        |
| An error on `queue = queue "Jobs"`         | A kind's name used as an element's name: write `jobs = queue "Jobs"` |
| An error on `shape` or `fill` in `model`   | A look written on an element: put it in a `style` block              |
