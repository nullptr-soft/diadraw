# What can contain other elements

An element's body declares what the element contains, but not every element can contain others: a
person, a decision or a task is one thing. Its kind says so. Declaring an element in the body of
one that can't is an error, which leaves out that element and what is in its own braces:

```
model {
  alice = person "Alice" {
    phone = component "Phone"   // error: "alice" (person) can't contain other elements
  }
}
```

## The kinds that can't

| Kind                                                   | Can it contain other elements?                                                  |
| ------------------------------------------------------ | ------------------------------------------------------------------------------- |
| `person`, `decision`, `start`, `end`                   | No                                                                              |
| A library kind whose manifest says `canContain: false` | No                                                                              |
| A kind built on one of these                           | No, unless its own manifest says it can. `kind buyer = person { }` can't either |

[What a kind's elements can hold](../libraries/kind-contents.md#in-the-libraries-that-come-with-diadraw)
lists the ones in the libraries that come with DiaDraw.

## What the rule covers

- A port is not contained: it sits on its owner's edge. So any element but a port can have
  [ports](ports-and-groups.md), a person too.
- What goes for the body goes for [`in`](belonging-to-groups.md): an element can't be `in` one
  that can't contain others.
- A line or a scenario written in the body is not an element, so it can stay there.
- The importers write a shape drawn inside such an element beside it, in the same container and
  at the same place on the page, and name them in a note.
