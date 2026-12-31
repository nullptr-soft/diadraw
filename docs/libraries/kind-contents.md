# What a kind's elements can hold

Four keys of a kind say what its elements hold, and what they sit on.

| Key                 | What it says                                                             |
| ------------------- | ------------------------------------------------------------------------ |
| `canContain: false` | Its elements cannot contain other elements                               |
| `owns`              | The only kinds an element of the kind may have inside it                 |
| `closed: true`      | An element's children are its definition, drawn in a view of the element |
| `on: true`          | Its elements sit on another element's edge                               |

## Kinds that cannot contain others

`canContain: false` says that its elements can't contain other elements, as an actor or a
decision can't. Three things follow:

- Declaring an element inside one is an error.
- The importers write a shape that is drawn inside one beside it.
- The canvas drops nothing into one.

| `canContain` | What holds                                        |
| ------------ | ------------------------------------------------- |
| Left out     | The kind it is built on decides                   |
| `true`       | The kind can contain others though its base can't |

`true` does nothing for a kind of port, which holds nothing: `lib build` warns about it.

A port sits on an element's edge and is not contained in it. So an element that can't contain
others can have ports.

### In the libraries that come with DiaDraw

Of the built-in kinds, `person`, `decision`, `start`, `end` and `port` can't contain others. In
the libraries these can't:

| Library     | The kinds that cannot contain others                                                                                                                  |
| ----------- | ----------------------------------------------------------------------------------------------------------------------------------------------------- |
| `uml`       | `actor`, `usecase`, `interface` and 28 more: see under the table                                                                                      |
| `bpmn`      | Events, gateways, tasks, `callactivity`, data, `message`, `annotation`, `choreographytask`, `callchoreography`, `conversation` and `callconversation` |
| `flowchart` | Every kind but `loop` and `predefined`                                                                                                                |
| `cmmn`      | Tasks, `milestone`, event listeners, criteria and `annotation`                                                                                        |
| `er`        | `category` and `arc`                                                                                                                                  |
| `dmn`       | Every kind but `decisionservice` and `group`                                                                                                          |

In the `uml` library these cannot: `actor`, `usecase`, `interface`, `action`, `sendsignal`,
`acceptevent`, `accepttime`, `callbehavior`, `association`, `collaborationuse`, `objectnode`,
`parameternode`, `expansionnode`, `generalizationset`, `comment` and `constraint`. Nor can the
pins, or the symbols that control a flow or a state: `initial`, `final`, `fork`, `decision`,
`shallowhistory` and the like.

The services of `aws` and `gcp` can, since a VPC holds subnets and a deployment runs in a service.

## What a kind owns

`owns` is a list of the library's kinds. It is all an element of the kind may have inside it, and
a kind built on one of them counts too. Anything else declared inside one is an error that shows
the `in` to write instead.

The `bpmn` library's lane has `"owns": ["lane"]`. A lane owns its child lanes, and its flow nodes
stay in the pool and say `in` the lane.

An element `in` such a group gets a warning in three cases:

- It is not declared directly in the group's owner.
- It is in two groups of one owner.
- It is in a group and in the group that holds it.

The language checks `owns` for the built-in libraries only.

## Closed kinds

`closed: true` makes an element's children its definition.

| The view                                             | What it draws                               |
| ---------------------------------------------------- | ------------------------------------------- |
| A view of everything: `*`, and a kind or a tag there | The element as itself, without its children |
| `view … of` the element                              | Its children                                |
| A view that names one of the children                | That child                                  |

The `flowchart` library's predefined process is closed: the main chart draws the call, and a view
of it the subroutine.

## Kinds that sit on another element

`on: true` says that its elements sit on another element's edge: `bpmn:boundary … on review`. Two
things get a warning:

- An element of the kind without `on`.
- An element with `on` of another kind built on the same kind. The warning says to write this one.
