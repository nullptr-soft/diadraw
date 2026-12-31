# Foundations

The `base` module holds small tools the rest is built on. Most are what you would expect. This page
is about those that have an idea behind them.

## Results instead of exceptions

A function that can fail returns dd::Result, which is either a value or a dd::Error with a message
for the person using DiaDraw. dd::fail makes the error. The compiler warns when a result is ignored.
This matters most at the edges: a C caller or a browser cannot catch a C++ exception.

## Ordered maps that are cheap to copy

dd::OrderedMap is a map by name that remembers the order things were added in, as a JavaScript
object does. The order counts, because it is the order elements are printed and laid out in.

Copies of a map share one table until one of them changes. The first change to a copy gives it a
table of its own, which copies the keys and a `shared_ptr<const V>` for each value, not the values.
This is what makes models cheap _values_: undo, previews and the check after each edit all keep
whole models around.

Any change ends the map's iterators, even one that replaces a value. To change a map while going
over it, go over a copy; the first change then copies the table once. A pointer to a value holds
until that value is replaced or erased.

Taking one item out is O(n), since the items behind it move up. Use dd::OrderedMap::erase_if to take
out many in one pass.

## Optionals that are seldom set

A `std::optional<std::string>` takes the room of a string whether it holds one or not, and an
element has members that few elements set: a group, a line it sits on, the file it was imported
from. dd::Rare is an optional that takes one pointer while it is unset and keeps a value it holds on
the heap. It is read as a `std::optional` where a function takes one. Use it for a member of a
record there are many of, when most of them leave it unset; everywhere else, a `std::optional` is
the plainer choice.

Two lists share in the same way. A dd::SharedVector (a model's style blocks, themes and kinds) is
one vector that its copies share until one of them calls `edit()`. A dd::SharedItems (the elements
and lines of a dd::ResolvedView) shares each item on its own, so a view holds the model's elements
themselves and has its own only of those it draws otherwise than written. To change one, put
another in its place (`update`).

## Regular expressions as JavaScript has them

Several importers and checks began in TypeScript and depend on how JavaScript matches text.
`std::regex` differs from that and between compilers, works on bytes, is slow, and can run out of
stack on a long line. So dd::js::Regex is its own engine, with JavaScript's syntax and meaning.

It is a **backtracking** matcher: it tries one way, and on failure goes back to the last choice and
tries the next. The pattern is compiled into a tree of nodes, and each node is told what to run if
it matches. On top of that are shortcuts that skip work for most inputs:

- _First bytes._ The set of bytes a match can start with. Positions with another byte are skipped at
  once.
- _Required text._ If every match must contain some fixed text, the search first looks for that text
  and gives up if it is not there.
- _Bit tables._ Whether a single ASCII character fits a class such as `[a-z_]` is one lookup in a
  128-bit table.
- _Loops, not recursion._ A repeated simple item, such as `[^"]*`, runs in a loop. A long line then
  needs no deep stack.

Like any backtracking engine it can be slow on a pattern with nested repeats. Patterns are written
by us and never by users, so take care when you write one, and scan by hand where a pattern runs on
every line of a big file (`io/src/plantuml/scan.hpp`).

## Measuring text without a font

Layout must know how wide a label is, on a server, in a browser and in tests, with the same answer
in each. So the widths of the characters of Inter and Helvetica are compiled in as tables, and
dd::text_ems adds them up. Kerning is left out, so the answer is at most a little too wide and never
too narrow. Characters the font lacks count as 1 em if they are wide (Chinese, emoji) and 0.6 em if
not.

## Tables without start-up cost

Some generated tables hold thousands of names. A table of pointers to strings must be fixed up by
the system each time the program starts. dd::PoolStr stores an offset into one long text instead, so
the table is plain data and each string is kept once.

## JSON, numbers and text

dd::Json keeps the order of an object's members and prints numbers as JavaScript does
(dd::js_number_string), because the same data crosses to JavaScript and back. Text is UTF-8
everywhere. Offsets are bytes inside the core, and are converted to UTF-16 units only where
JavaScript or the language server protocol needs them.
