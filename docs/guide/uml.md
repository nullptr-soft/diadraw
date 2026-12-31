# Drawing UML diagrams on the canvas

The uml library has UML's element kinds, from classes and components to states, activities and
deployment nodes, 55 in all, and UML's line kinds. In the web app and in the desktop app you add
them, fill their compartments and choose what each line means, in Add shape and Properties.

```diadraw example
import "uml"

model {
  order = uml:class "Order"
    attribute "id: UUID"
    attribute "total: Money"
    method "place()"
  line = uml:class "OrderLine"
  payable = uml:interface "Payable"
  remark = uml:comment "Totals are in euro"
  order -[uml:composes]-> line
  order -[uml:provides]-> payable
  remark -[uml:annotates]-> order
}

view main {
  include *
}
```

| To                               | Do this                                                         |
| -------------------------------- | --------------------------------------------------------------- |
| Add an element                   | Choose it in **Add shape**, under **UML**                       |
| Put a pin or a point on an edge  | Select the element, then choose the pin or the point            |
| Put an element inside another    | Open the owner with **Diagram ▸ Open inside**, and add it there |
| Fill a class's compartments      | Write them in **Compartments**, in Properties                   |
| Choose what a line means         | Pick its **Kind** in Properties                                 |
| Attach a comment or a constraint | Draw a line from it, and make its kind `uml:annotates`          |

[Kinds of the built-in libraries](../dsl/built-in-library-kinds.md#uml) lists the kinds, and
[What the built-in libraries draw](../dsl/library-drawings.md#uml) says what each one draws.

## Adding a UML element

**Add shape** lists the library under **UML**, in eight groups.
[Adding a symbol](flowcharts.md#adding-a-symbol) describes the list itself.

| Group         | Kinds                                                                                                                                                                                                                                               |
| ------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Classifiers   | Class, object, interface, data type, enumeration, signal, component, part, n-ary association, collaboration and its use                                                                                                                             |
| Use cases     | Use case, actor                                                                                                                                                                                                                                     |
| States        | State, region, shallow and deep history, entry and exit points, junction, terminate                                                                                                                                                                 |
| Control nodes | Initial and final nodes, fork, join, decision, merge, flow final                                                                                                                                                                                    |
| Packages      | Package, model, profile, stereotype                                                                                                                                                                                                                 |
| Annotation    | Comment, constraint, generalization set                                                                                                                                                                                                             |
| Deployment    | Node, device, execution environment, artifact, deployment specification                                                                                                                                                                             |
| Activities    | Activity, action, call behavior, send signal, accept event and accept time event actions, object and activity parameter nodes, input and output pins, activity partition, interruptible region, structured activity node, expansion region and node |

Click one to add it. The first one brings `import "uml"` with it, and Undo takes the two away in two
steps:

```
import "uml"

model {
  enumeration1 = uml:enumeration "New enumeration"
}
```

| The kind                                                           | What the new element is called                       |
| ------------------------------------------------------------------ | ---------------------------------------------------- |
| Most kinds                                                         | After its kind: "New accept event action"            |
| One that draws no name: an initial or final node, a fork or a join | Nothing: `initial1 = uml:initial` draws only its dot |

A document that imports the library under a name of its own keeps it: with `import "uml" as u`, a
new class is `u:class`.

## Pins, entry points and exit points

A pin and an entry or exit point sit on the edge of an element. So select the action or the state
first, and then choose the pin or the point. It goes on the selected element:

```
pay = uml:action "Pay" {
  inputpin1 = uml:inputpin "New input pin"
}
```

With nothing selected, nothing is added, and the app asks you to select the element.

## Elements inside another

To put an element inside another, such as a state in a region or an action in an activity:

1. Select the owner.
2. Choose **Diagram ▸ Open inside**. The canvas shows the view of the owner.
3. Add the element there with **Add shape**.

[Steps inside a loop](flowcharts.md#steps-inside-a-loop-or-a-predefined-process) says more about
that view. A state's own entry and exit points are on the edge you are inside of, so the view of
the state does not draw them.

## Kinds and compartments

All three are fields of [Properties](panels.md#the-properties-panel):

| To change                        | Select      | The field                            |
| -------------------------------- | ----------- | ------------------------------------ |
| An element's kind                | The element | **Kind**, under **General**          |
| A class's attributes and methods | The class   | **Compartments**, under **Advanced** |
| A line's kind                    | The line    | **Kind**, under **Advanced**         |

**Compartments** takes one line for each line of a compartment, with the compartment's word first:

| In Compartments      | What is written        |
| -------------------- | ---------------------- |
| `attribute id: UUID` | `attribute "id: UUID"` |
| `method place()`     | `method "place()"`     |
| `provided IOrders`   | `provided "IOrders"`   |

A component takes `provided` and `required`, the names of the interfaces it provides and requires.
[Compartments](../dsl/compartments-and-ends.md#the-compartments-a-kind-has) lists the words each
kind has. A name that a line to an interface says too is drawn once, as the ball or the socket, and
follows the interface when you give it another name.

A line's **Kind** offers the library's 25 line kinds, `uml:inherits`, `uml:includes` and
`uml:transition` among them.

## Lines to an interface

A line you draw between an interface and a class, a component or another element that can provide
it is written as that element providing it:

```
order -[uml:provides]-> payable
```

**Diagram ▸ Add provided interface** and **Add required interface** add the interface and its line
in one step. [Endpoints and ports](relationships.md#endpoints-and-ports) has the rest.

To show a component's interfaces as lists in its box instead of balls and sockets, set
[**This view's notation**](themes.md#this-views-notation) to `uml:interfacelists`. An interface that says
more than its name, such as one with operations or one that a port provides,
[stays drawn](../dsl/provided-and-required-interfaces.md#an-interface-that-stays-drawn).

## Attaching a comment or a constraint

Draw a line from the comment or the constraint to what it is about. Then set the line's **Kind** to
`uml:annotates`, which draws it dashed and without an arrowhead:

```
remark -[uml:annotates]-> order
```
