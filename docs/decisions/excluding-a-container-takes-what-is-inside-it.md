# Excluding a container takes what is inside it

`exclude shop` took only the shop's frame: with `include *`, its containers stayed in the view, drawn
without it. Leaving a system out took the name of everything in it (`exclude shop shop.web shop.db`),
and a part added to the shop later came back into the view on its own.

- **An element that `exclude` picks takes everything inside it,** at any depth, whether the line picks
  it by name, by kind or by tag. A list stays right when a part is added (principle 5), and one name
  says it (principle 7).
- **`include` and `style` still mean the one element they pick.** `include shop` draws the shop as one
  box, which is how a view zooms out, so it cannot bring the parts too. A selector therefore picks the
  same elements on every line, and `exclude` alone reaches inside them. That is an exception to
  "one meaning for each word" (principle 3), which the owner confirmed in December 2026: a container
  without its frame is rarely what `exclude shop` is written for, and what is left out of a picture
  is left out whole.
- **It does not matter whether the view would draw the container.** `exclude` used to pick a kind or a
  tag only among the elements the view holds, which made no difference while each went alone. Now it
  would: `exclude system` would take a bank's containers while a line somewhere draws the bank's
  outline, and give them back when that line is deleted (principle 5). So an element is left out when
  `exclude` picks it or anything it is inside. A kind or a tag that leaves nothing out is still a
  warning.
- **A view's own element, and what that is in, go alone.** `include **` in a `view … of shop.api` draws
  the outline of `shop` round the API's neighbours, so `exclude system`, written to leave out the other
  systems, picks `shop` as well. Taking everything inside it would leave out the API, the one element
  the view is of. Sparing the API alone would still take the shop's other containers, which nobody
  who wrote `system` asked to lose, and no line could then drop the outline and keep them. So only the
  outline goes, as before.
- **A name in `include` that `exclude` covers is a warning** (principle 4). `include shop.web` with
  `exclude shop` draws nothing for that name, and the two lines may be far apart. So is a kind or a tag
  whose every element is covered: `include database` with `exclude shop`, where the only databases are
  the shop's.
- **The frame alone is left out by not including it:** `include shop.web shop.db`, or
  `include container database`. There is no second word for it (principle 2).
- Lines are lifted as they were: one that ends at a part left out goes to the nearest element around
  it that the view draws, and nowhere when there is none.

**What changes for files.** A view that excludes a container and relied on its parts staying draws less
than before. It is done before version 1.0.0, while the language may still change (principle 9).
`include *` with `exclude shop` gets no warning about it, since the line has a plain meaning either
way. No sample or importer wrote it: the
Structurizr importer resolves the workspace's `exclude` itself and writes the elements a view shows.
