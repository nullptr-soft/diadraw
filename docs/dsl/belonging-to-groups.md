# Belonging to groups

Some groups cut across the tree of elements: an activity's partitions (swimlanes) or an
interruptible region. A generalization set groups lines only. An element or a line names the
groups it belongs to with `in`, and stays where it is declared:

```
kind partition = group { shape swimlane }
kind region = group { dashed true }

model {
  finance = partition "Finance"
  logistics = partition "Logistics"
  europe = partition "Europe"
  cancellable = region "Cancellable"

  bill = process "Bill" in finance europe cancellable
  pack = process "Pack" in logistics europe
  bill -> pack in cancellable          // a line is in a group too
}
```

`in` is not `group "Build" { … }`, which groups the declarations written inside it.

## Writing the clause

- `in` names one group or more, on the same line as `in`.
- Each group is named from the innermost scope out, declared before or after.
- An element and a line can both have it. It is one clause, written once: a second `in` is a
  warning, and the last one wins.
- On a line it goes on the head, before the `source` and `target` lines. Written on an end's line,
  it ends that end's facts.

### Where the list ends

After the first group, the next word may end the list:

| The next word                                                       | Ends the list?                                            |
| ------------------------------------------------------------------- | --------------------------------------------------------- |
| Another clause's word or an end's fact: `tag`, `source`, `shared` … | Yes                                                       |
| A compartment's line, or a text fact                                | Yes                                                       |
| A fact with a word or a name                                        | No, so facts go before `in` ([Kind facts](kind-facts.md)) |

A group whose name would end the list is written there by a path with a `.` (`p.source`). When it
is top-level, or an element there takes every such path, it is written from the top level:
`.source` (see [References](references-and-diagnostics.md#from-the-top-level)).

## What can be a group

| For        | A group is                                                                |
| ---------- | ------------------------------------------------------------------------- |
| An element | Any element that [can contain others](what-can-contain-other-elements.md) |
| A line     | Any element but a port. A line is never a group                           |

A group cannot be the element itself, what contains it, or what it contains. Naming one twice is a
warning.

A port is in no group either: it sits on its owner's edge, so `in` goes on its owner.

Removing a group takes it off its members, and renaming it rewrites their `in`.

## How a view draws a group

How a view draws a group comes from its shape.

| In a view                                       | A group is drawn as                                                                      |
| ----------------------------------------------- | ---------------------------------------------------------------------------------------- |
| `layered`, when the group's shape is `swimlane` | A lane: its members are laid out in its band, and lanes sit side by side across the flow |
| `layered`, when it has another shape            | A box around its members, as an interruptible region is                                  |
| `tree`, `grid`, `radial` or `force`             | A box around its members, a `swimlane` group too                                         |
| `fixed`                                         | A box around its members, when the group is not pinned                                   |

A category set or an exclusive arc is the exception: it holds lines, and is drawn from them (see
[Category sets and exclusive arcs](category-sets-and-exclusive-arcs.md)).

A line to a group ends on its box. A group in a container stays inside it.

### Lanes that cross

When two lanes share a member they cross, and the lanes make a grid. One set runs across the flow,
the other along it, as an activity's partitions in two dimensions do.

When three lanes each share a member with the other two, they cannot make a grid. Of two crossing
lanes that would run the same way, the one declared later is drawn as a box around its members.

## BPMN's lanes and groups

BPMN's lanes and groups are groups of this kind. A flow node belongs to its pool and says which
lane lists it, so moving it to another lane changes one clause, not its id:

```
import "bpmn"

model {
  shop = bpmn:pool "Shop" {
    sales = bpmn:lane "Sales"
    billing = bpmn:lane "Billing"
    review = bpmn:usertask "Review order" loop parallel in sales
    charge = bpmn:servicetask "Charge card" in billing audited
    review -> charge
  }
  audited = bpmn:group "Audited"    // a group (a category value) gathers across lanes and pools
}
```

A `bpmn:lane` owns only its child lanes: a nested lane is declared inside its lane. Anything else
declared inside a lane is an error that shows the `in` to write.

An automatic layout does not lay out nested lanes yet: the outer lane is not drawn as a band of
its child lanes. A fixed view, and every imported file, draws them where they are pinned.

### Memberships BPMN cannot say

Each of these gets a warning:

- A lane of another process than the one the element is declared directly in: another pool, the
  pool around its sub-process, or a lane at the top of the model.
- Two lanes of one lane set: `in sales billing`.
- A lane and the lane that holds it.

### Import and export

BPMN import and export read and write a lane's members as its `flowNodeRef`s, and a group's as the
`categoryValueRef` of each flow element in it.

The DMN import writes a decision service's decisions `in` it, as DMN's decisions belong to the
model and a service only lists them. It writes `encapsulated true` on each that is not one of the
service's outputs.
