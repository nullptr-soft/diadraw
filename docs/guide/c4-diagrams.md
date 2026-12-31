# C4 diagrams

The C4 model describes software at four levels, from the people around a system down to its
components. In DiaDraw all the levels are one model. A box holds what is inside it, and each level
is a view.

```diadraw example
model {
  client = person "Customer"
  bank = system "Internet banking" {
    web = container "Web app" classifier "React"
    api = container "API" classifier "Java"
    db = database "Accounts" classifier "PostgreSQL"
  }
  mail = system "E-mail" tag "external"

  client -> bank.web "uses"
  bank.web -> bank.api "calls" classifier "JSON/HTTPS"
  bank.api -> bank.db "reads and writes"
  bank.api -> mail "sends e-mail"
}

view context {
  include client bank mail
}

view containers of bank {
  include **
  layout direction right
}
```

You never draw a line twice. The context view shows the customer connected to the bank, because the
customer is connected to something inside it.

## The boxes

| To draw                       | Write                                                        |
| ----------------------------- | ------------------------------------------------------------ |
| A person                      | `client = person "Customer"`                                 |
| A software system             | `bank = system "Internet banking"`                           |
| A container                   | `api = container "API" classifier "Java"`, inside its system |
| A component                   | `login = component "Sign-in"`, inside its container          |
| A database or a queue         | `db = database "Accounts"`, `jobs = queue "Jobs"`            |
| Something outside your system | `tag "external"` after its name. It is drawn grey            |
| What it is for                | `description "Shows the balance"` after its name             |

`classifier` is the technology. None of these needs a library.

## The views

| C4 diagram     | The view                                                                                  |
| -------------- | ----------------------------------------------------------------------------------------- |
| System context | `view context { include client bank mail }`                                               |
| Containers     | `view containers of bank { include ** }`                                                  |
| Components     | `view components of bank.api { include ** }`                                              |
| Dynamic        | A [scenario on boxes](../dsl/scenarios.md#a-scenario-on-boxes)                            |
| Deployment     | The kinds of [the c4 library](../libraries/c4.md): environments, nodes and running copies |

`of bank` draws the inside of the bank. `include **` adds the people and systems that it talks to,
and `include *` leaves them out. [Views](../dsl/views-and-scenarios.md) has the other ways to choose
what a view shows.

## On the canvas

| To                                    | Do this                                                          |
| ------------------------------------- | ---------------------------------------------------------------- |
| Add a person, a system or a container | **Add shape**. They are among the common shapes                  |
| Put a container in a system           | Choose **Diagram ▸ Open inside** on the system, and add it there |
| Say what technology it uses           | Select it, and fill **Classifiers** in Properties                |
| Move a box into another               | Drag it in. See [Moving boxes](moving.md)                        |
| Go to another view                    | The view picker, above the canvas                                |

## Next

- **File ▸ Examples… ▸ C4** has [four diagrams](examples.md#c4) to start from.
- A browser app, a phone app and a deployment have drawings of their own in
  [the c4 library](../libraries/c4.md).
- [Import and export](import-export.md) reads Structurizr and C4-PlantUML.
