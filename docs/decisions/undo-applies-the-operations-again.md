# Undo applies the operations again

Every operation used to work out its inverse, the operation that undoes it. Only `History`, the undo
of the C API and the Python package, used them: the apps undo in their text editor, since the text
is the document. Now `History` keeps the operations and, once in 32 steps, the model before one. To
undo a step it takes the last model it kept and applies the operations up to that step again.

- **Exact.** Undo gives the model that was there. An inverse could only add things again, so removed
  elements came back at the end of the model's order, and some models read from JSON could not be put
  back at all.
- **Simple.** An operation says what it changes, and nothing about how to take that back. A new one
  needs no inverse, and no test of one. It must do the same to the same model every time.
- **Why not a model for every step.** Models share their elements, lines and views, but each has its
  own lists of them, about 70 bytes for each element and line. A program that builds a model of
  4,000 elements one operation at a time would keep over 500 MB.
- **Why 32.** Those 4,000 steps then keep about 35 MB. The history has no limit, so it still grows
  with the steps times the size of the model: building one of 16,000 elements keeps about 500 MB.
  Undo applies 31 operations at most, which takes under a millisecond for simple ones in a model of
  4,000 elements. The worst case is undoing after 31 changes to the id of an element that contains
  the whole model, each of which rewrites every id: about 0.7 seconds.
- **Listeners** of `History` get the model, and no longer an operation, since undo has none.
- **Operations stay as they are**, in JSON too. Those that an inverse needed, such as a place in the
  order, are still there for callers that move something back themselves.
