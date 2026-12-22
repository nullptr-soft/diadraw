# The notation check is inferred, and on request

A checker for diagrams that mix notations (a UML class dropped on a C4 view) was asked for, with
room for the shape that is there on purpose. The owner chose, of three designs, that a view's
notation is inferred and that the warnings appear only on request.

- **Inferred, not declared** (principle 7): a view's notation is the library most of the boxes it
  draws are of. Nothing new is written in the file, so the language does not change. Declaring it
  (a view statement such as `follows c4`) was turned down: one more statement to keep in step with
  what the view draws. The cost is principle 5's: adding or removing one element can move the
  warnings to other lines, or clear them at a tie. The owner accepted that with the choice.
- **`notation` only breaks a tie** (principle 3): `notation er:chen` says how the er library's
  kinds are drawn, not that the view is er's, so it does not outvote the boxes. It decides only
  between libraries the view draws as many boxes of; an alias no `use` declares decides nothing.
- **On request**: a kind from another library is not a mistake the file makes; it draws as
  written, so principle 4 does not ask for a warning. The check is a lint, off by default, turned
  on by `diadraw check --lint`, the MCP `check` tool's `lint`, the apps' Check Notation setting
  (remembered as Format Document's settings are: `check.notation` in the GTK and Windows settings
  file, the user defaults on macOS, the browser on the web) and VS Code's `diadraw.checkNotation`.
  Always on would warn in files that mix notations on purpose, with nothing to write to quiet it.
- **Where a kind's notation comes from** (principle 8): a library kind is its library's, by the
  name the `use` gives it. The built-in kinds are no library's; `person`, `system`, `container`
  and `component` count as C4's, an exception listed under principle 8, since no manifest can say
  so. `process`, `decision`, `start` and `end` count as no notation's: the PlantUML activity
  import writes them beside UML's control nodes, and the BPMN export reads `start` and `end` as
  events.
- **What a view draws**: a line is checked where the view draws it, as `resolve_view` draws it
  (`drawn_lines`, which both share): at its ends or lifted to their nearest drawn ancestors, the
  first for each pair of boxes. An `include **` outline takes no lines and is not counted, and a
  sequence view (lifelines and messages) is not checked; a scenario drawn on the boxes is checked
  for its boxes, not its messages.
- **One core function** (`dsl::notation_warnings`): the CLI, MCP, the language server and the
  editor session (every app) take the same warnings, placed as the parser's are.
- **Not done here**: a way to allow one element or kind off its view's notation, which would be a
  view statement and so a change to the language; and checking within one library (a UML state on
  a class diagram, a `uml:transition` between classes), which needs a library to say which of its
  kinds go together.
