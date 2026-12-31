# Diagram patterns

Small, working starting points, one per kind of diagram. Each one checks clean and renders with
the DiaDraw CLI. The DiaDraw repository's `corpus/` folder has fuller examples of each
(`c4-*`, `flow-*`, `uml-01` … `uml-06`, `bpmn-01`, `bpmn-02`).

## Architecture (C4 context and containers)

One model, two views: the system from outside, and its containers.

```diadraw
style tag "external" { fill "#999999" }

model {
  customer = person "Customer" description "Buys things online"
  mail = system "Mail service" tag "external"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
    api = container "API" classifier "Go"
    db  = database "Orders DB" classifier "Postgres"
    jobs = queue "Jobs" classifier "SQS"
  }
  customer -> shop.web "browses"
  shop.web -> shop.api "calls" classifier "JSON/HTTPS"
  shop.api -> shop.db "reads and writes"
  shop.api ->> shop.jobs "enqueues"
  shop.api -> mail "sends receipts"
}

view context {
  include customer shop mail
  layout direction right
}

view containers of shop {
  include *
  layout direction right
  pin db below api
}
```

## Flowchart

```diadraw
model {
  begin  = start "Start"
  form   = process "Show login form"
  valid  = decision "Credentials valid?"
  home   = process "Open dashboard"
  failed = process "Show error"
  done   = end "End"

  begin -> form
  form -> valid
  valid -> home "yes"
  valid -> failed "no"
  failed -> form "retry"
  home -> done
}

view login {
  include *
}
```

## Sequence

Messages live in the view; the model only declares the participants.

```diadraw
model {
  user = person "User"
  web  = container "Web app"
  api  = container "API"
  db   = database "DB"

  login = scenario "Log in" {
    user -> web "Log in"
    activate web
    web -> api "POST /session"
    api -> db "find user"
    db --> api "user"
    alt "valid" {
      api --> web "token"
      web --> user "Welcome"
    } else "invalid" {
      api --> web "401"
      web --> user "Error"
    }
    deactivate web
    web ->> api "audit event"
  }
}

view login of login {
  autonumber
}
```

## UML class diagram

Each member is an `attribute "…"` or `method "…"` line in the class's compartments, and what a
line says about each end is a `source …` or `target …` clause under it: a role, then facts such as
`multiplicity "0..*"`, `navigable`, `composite`. The kind of line is the uml library's relationship
kind (`uml:associates`, `uml:composes`, `uml:inherits`, …), which brings its drawing.

```diadraw
import "uml"

model {
  shape_ = uml:class "Shape" classifier "interface" method "+ area(): double"
  circle = uml:class "Circle" attribute "- r: double" method "+ area(): double"
  square = uml:class "Square" attribute "- side: double" method "+ area(): double"
  canvas = uml:class "Canvas" method "+ add(s: Shape)" method "+ draw()"

  circle -[uml:realizes]-> shape_
  square -[uml:realizes]-> shape_
  canvas -[uml:composes]-> shape_ "holds"
    source multiplicity "1"
    target "shapes" multiplicity "0..*" navigable
}

view classes {
  include *
  layout direction up
}
```

## UML activity and state diagrams

The uml library's kinds carry their drawing: `uml:initial` is a solid dot, `uml:final` a ring,
`uml:fork` and `uml:join` solid bars, `uml:state` a rounded box.

```diadraw
import "uml"

model {
  initial = uml:initial ""
  created = uml:state "Created"
  paid    = uml:state "Paid" description "entry / reserve stock"
  shipped = uml:state "Shipped"
  final   = uml:final ""

  initial -> created
  created -> paid "pay [amount ok] / send receipt"
  paid -> shipped "handed to carrier"
  created -> final "cancel"
  shipped -> final
}

view lifecycle {
  include *
  layout direction right
}
```

Partitions are groups their actions name with `in`; drawn as `swimlane` they are lanes:

```diadraw
kind partition = group { shape swimlane }

model {
  customer = partition "Customer"
  shop = partition "Shop"
  order = process "Place order" in customer
  ship = process "Ship" in shop
  order -> ship
}
```

## UML use case diagram

```diadraw
import "uml"

style relationship { endArrow none }
style uml:actor { fill "#ffffff" fontColor "#1e293b" }   // stick figures, named below

model {
  customer = uml:actor "Customer"
  shop = system "Online shop" {
    order = uml:usecase "Place order"
    pay   = uml:usecase "Pay"
  }
  customer -> shop.order
  shop.order -[uml:includes]-> shop.pay
}

view usecases {
  include *
  layout direction right spacing 60
  size customer 48, 64
}
```

## BPMN

BPMN uses the built-in `bpmn` library: one kind per BPMN element, and what BPMN draws as a
marker is a fact (`trigger timer`, `loop parallel`, `interrupting false`; see
`docs/libraries/bpmn.md`). An automatic layout with `direction right` is enough for
a process, lanes included: the flow nodes stay in their pool and name their lane with `in`, after
their facts (a lane owns only its child lanes). For exact positions, use a `layout fixed` view
with `pin … at … size` as `corpus/bpmn-01-order-process.draw` does.

```diadraw
import "bpmn"

style relationship { endArrow block endFill true }

model {
  shop = bpmn:pool "Shop" {
    sales = bpmn:lane "Sales"
    warehouse = bpmn:lane "Warehouse"

    received = bpmn:start "Order received" trigger message in sales
    check    = bpmn:usertask "Check order" in sales
    valid    = bpmn:exclusive "Valid?" in sales
    reject   = bpmn:sendtask "Reject" in sales
    rejected = bpmn:end "Rejected" in sales
    ship     = bpmn:servicetask "Ship" in warehouse
    shipped  = bpmn:end "Shipped" in warehouse

    received -> check
    check -> valid
    valid -> ship "yes" condition "the order is valid"
    valid -> reject "no" default true
    ship -> shipped
    reject -> rejected
  }
}

view process {
  include **
  layout direction right
}
```

## Hand-placed (fixed) diagram

Only when the user wants exact positions.

```diadraw
style a { fill "#dae8fc" }

model {
  a = process "Billing"
  b = decision "Paid?"
  a -> b "check"
}

view page1 {
  include *
  layout fixed
  pin a at 40, 40 size 120, 60
  pin b at 240, 30 size 100, 80
  route a -> b from 1, 0.5 to 0, 0.5
}
```

## Notes, titles and frames

```diadraw
model {
  shop = system "Shop" {
    web = container "Web app"
    api = container "API"
    db = database "Orders DB"
  }
}

view checkout of shop {
  include *
  text "Checkout, container level" { fontSize 18 bold true }
  note "Owned by team Web" right of web
  box pci "PCI scope" around api db
}
```
