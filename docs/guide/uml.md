# Drawing UML diagrams on the canvas

The uml library (`use "uml@^1"`) has UML's element kinds, from classes and components to states,
activities and deployment nodes (see [libraries](../libraries.md) for the full list), and its
line kinds. Every app lets you add them without typing.

## Adding a UML element

**Add** in the toolbar lists the built-in kinds, then **Flowchart** and **UML**. UML groups the
library's kinds as the library does:

| Section       | Kinds                                                                                                          |
| ------------- | -------------------------------------------------------------------------------------------------------------- |
| Classifiers   | class, object, interface, data type, enumeration, signal, component, part, n-ary association, collaboration, … |
| Use cases     | use case, actor                                                                                                |
| States        | state, region, history states, entry and exit points, junction, terminate                                      |
| Control nodes | initial and final nodes, fork, join, decision, merge, flow final                                               |
| Packages      | package, model, profile, stereotype                                                                            |
| Annotation    | comment, constraint, generalization set                                                                        |
| Deployment    | node, device, execution environment, artifact, deployment specification                                        |
| Activities    | activity, action, call behavior, send signal, accept event and time event, object and parameter nodes, pins, … |

On macOS, Windows and Linux it is a submenu of **Add**; in the web app the same entries are at the
end of the **Add…** list, and in the **Shapes** palette.

Choosing one adds an element of that kind to the view on the canvas. If the document does not
use the uml library yet, its `use` line is written at the same time:

```
use "uml@^1"

model {
  enumeration1 = uml.enumeration "New enumeration"
}
```

A new element is named after its kind ("New accept event action"). A kind whose elements draw no
name, such as an initial or final node, a fork or a join, gets none: `initial1 = uml.initial`
draws only its dot.

On macOS, Windows and Linux one Undo takes both lines away; in the web app it takes two. A
document that already uses the library keeps its own alias, so with `use "uml@^1" as u` a new
class is `u.class`. To put an element inside another (a state in a region, an action in an
activity), select the owner and choose **Open Inside**, then **Add** there, as for a
[flowchart's loop](flowcharts.md#steps-inside-a-loop-or-a-predefined-process).

To change an element's kind afterwards, pick another one in the inspector's **Kind** field; a
line's kind (`uml.inherits`, `uml.includes`, `uml.transition`, …) is the **Kind** field of the
line's inspector. A class's compartments are its **Attributes** and **Methods** fields.

To attach a comment or a constraint to what it is about, draw a line from it and set the line's
**Kind** to `uml.annotates`, which draws it dashed without an arrowhead.
