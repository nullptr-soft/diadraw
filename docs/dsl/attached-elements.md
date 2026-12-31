# Attached elements and lines on lines

`on` attaches an element to another element or to a line: a boundary event to its task, an
association class or a note to a line. A line can also end on a line.

## `on`

```
import "bpmn"

model {
  review = bpmn:task "Review"
  late = bpmn:boundary "Late" on review trigger timer
}
```

`on` names an element as a line's end does: from the innermost scope out, declared before or
after. The name goes on the same line as `on`.

It says what the element belongs to, not where it is drawn: a view still places it. Removing the
element removes what is attached to it, and renaming it rewrites the `on`.

`on` cannot name:

- the element itself;
- what the element contains;
- an element attached to it in turn.

`on` and compartment lines belong to elements, and `source` and `target` to lines. Written on the
other, each is an error.

## Lines on lines

A line that has a name can be named where an element is: in an element's `on`, and as another
line's end. A UML association class and a note about a line sit `on` it, and a dependency can end
on it:

```
import "uml"

model {
  student = uml:class "Student"
  course = uml:class "Course"
  enrol = student -[uml:associates]-> course "enrols in"
  enrolment = uml:class "Enrolment" on enrol
    attribute "grade: Grade"
  rule = uml:comment "Closes at week 3" on enrol
  audit = uml:class "Audit"
  audit -[uml:depends]-> enrol
}
```

### Naming the line

Only a line declared with a name (`enrol = …`) can be named, and by that name alone: a line
declared in an element's block is still `enrol`, not the block's path. The line may be declared
before or after what names it, in the same file.

A line without a name has none to write, so give it one first. The canvas does, when you
[drop a line on it](../guide/relationships.md#ending-a-line-on-a-line).

An element's name wins over a line's of the same name. A line cannot take the name of an element
at the top level of the model: that is an error.

A line cannot end on itself, or on a line that ends on it in turn.

### How it is drawn

| Written                 | Drawn                                                                 |
| ----------------------- | --------------------------------------------------------------------- |
| An element `on` a line  | A dashed link from the element's edge to the middle of the line       |
| A line that ends on one | A line of its own to the middle of the other line, with its arrowhead |

The dashed link is how UML draws an association class and a note's anchor, so a note about a line
is written `on` it. A view draws the link, or the line on a line, when it shows both the line and
the other end.

### Removing and renaming

- Removing a line removes the lines that end on it, as removing an element removes the lines that
  touch it.
- An element on the line stays, on nothing.
- Renaming the line rewrites what names it, and a line that something names keeps a name.

An element `on` an element (a boundary event) belongs to it and goes with it. A class or a note
on a line has members and text of its own, which removing a line should not take.

## What the importers and exporters write

| Format  | What is read and written                                                                                         |
| ------- | ---------------------------------------------------------------------------------------------------------------- |
| BPMN    | The import writes a boundary event's `attachedToRef` as `on`, and the export writes `on` back as `attachedToRef` |
| CMMN    | The import writes an entry or exit criterion as `on` its plan item                                               |
| draw.io | The import reads the first dashed, arrowless, unlabelled edge from a shape to an edge as `on`                    |
| draw.io | It reads any other edge whose end is an edge as a line on that line. The export writes both back as edges        |
