# The model

The `model` module holds what a document says, without how it is written or drawn. It has three
parts: the data, the operations that change it, and the question "what does this view show?".

## The data

| Type                                     | What it is                                                                             |
| ---------------------------------------- | -------------------------------------------------------------------------------------- |
| dd::Element                              | A thing: a person, a class, a database. It has an id, a kind, a name, perhaps a parent |
| dd::Relationship                         | A line from one dd::Endpoint to another. An endpoint is an element, or another line    |
| dd::Group                                | A frame around elements that is not an element itself                                  |
| dd::Scenario                             | Steps in time, for a sequence diagram                                                  |
| dd::View                                 | One diagram: what it includes, how it is laid out, its hints and decorations           |
| dd::StyleRule, dd::ThemeDef, dd::KindDef | How things look, and kinds the document declares                                       |
| dd::Model                                | All of the above                                                                       |

A few facts help when reading the code:

- An **id** is a path. `shop.web` is `web` inside `shop`, and its parent's id is `shop`. Renaming or
  moving an element therefore changes the ids of everything inside it.
- A line without a name gets an id from its ends, `a->b`. Several between the same ends are told
  apart by a number.
- A **kind** is a word such as `container` or `uml:class`. A kind can be built on another. The chain
  of kinds it comes from is its _lineage_, and a rule for a kind also applies to the kinds built on
  it. Code that asks about many elements asks a dd::KindTable, which works each kind out once.
- A **port** is an ordinary child whose kind is `port`, drawn on the edge of its owner.
- Items are kept in the order the document names them, and that order shows in the picture.

The parser builds sound models. A model may also come from JSON that anyone wrote, so code that
walks from child to parent must stop even if the parents form a ring.

## Operations

A change to a model is a dd::Operation: `AddElement`, `ReconnectRelationship`, `ReplaceHint` and
about forty more, in the namespace dd::op. dd::apply_operation checks that the change makes sense,
and gives back the new model. If the check fails, nothing has changed.

Some operations change more than they name. Removing an element also removes what is inside it and
every line that touches any of that. A dd::op::Batch applies its steps one by one, and if one fails
the batch as a whole does nothing.

Because the changes are data, one description serves the canvas, the text patcher, the C interface
and importers.

**Undo** (dd::History) keeps the operations, and the model as it was before one in every 32 of them.
To undo a step it takes the last model it kept and applies the operations up to that step again;
redo applies the step. An operation always does the same to the same model, so undo gives exactly
the model that was there, and no operation has to know how to undo itself. A copy of a model shares
its elements, lines and views but has its own lists of them, about 70 bytes for each, which is why
the history does not keep one for every step. A new change empties the redo stack. The
apps with a text editor use that editor's own undo instead, since the text is the document.

## What a view shows

dd::resolve_view turns a dd::View into a dd::ResolvedView, and dd::ViewResolver does the work.

**Which elements.** Start with what `include` selects, then take away what `exclude` selects, along
with anything inside it. A selector is a name, a kind, a tag, or:

- `*`: the direct children of the view's scope, or everything if it has none.
- `**`: the same, plus the scope itself and its neighbours, meaning anything outside with a line to
  or from something inside. This is what a C4 container diagram needs.

**Which lines.** A line is drawn if both its ends are. If an end is hidden, walk up from it to the
nearest parent that is drawn, and draw the line there. Such a line is _implied_: `web -> db` appears
in an overview as `shop -> storage`. Many hidden lines may end up between the same two boxes, so
only the first is kept, and none is drawn where a real line exists already. A line that falls inside
a single box vanishes.

**Everything else.** The groups that still hold something, the theme and rules, connectors, ports
and, for a scenario, its steps. The result is complete: layout and rendering never look at the model
again. It shares with the model what it does not change, so a view costs little more than its list
of what is drawn, and it stays as it is when the model changes or goes.

## Which style rule wins

A document's `style` blocks work like CSS. For one element the rules are applied from the most
general to the most specific, and later ones overwrite earlier ones key by key:

1. `style *`
2. `style container`, where a rule for the exact kind beats one for the kind it is built on
3. `style tag "old"`
4. `style container tag "old"`
5. `style shop.web`, which names the element
6. The same with a tag

At the same level, the one written later wins. A theme's rules come beneath the document's, with one
exception. Its rules for a tag, such as the built-in `red`, come just before the document's rules
for tags. So they win over a document's `style container`, as anyone who adds the tag expects. (The
rule for the tag `external` stays beneath, as the look of outside systems is only a default.)

An imported drawing can have about as many rules as elements, and testing each rule against each
element would then be slow. dd::RuleIndex files the rules by the word in their selector, so an
element looks only at the few that could apply.
