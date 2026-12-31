# An example on the website shows its text and its diagram

- **A DiaDraw code block marked `example` keeps its text and gets, under it, the diagram the
  text draws and a link that opens the text in the web app** (` ```diadraw example `). A reader
  learning the language sees what a text draws without leaving the page, and one click puts the
  same text in the editor to change. Before, a page showed either the text (a plain block) or
  the picture (` ```diadraw render `), and of 138 examples on the English pages 10 were drawn.
- **Marking is by hand, one block at a time.** Many blocks are fragments, or text that is wrong
  on purpose, and neither can be drawn. A block is marked when it is a whole document and its
  picture teaches something the text alone does not.
- **On a page where the pictures are the point, the diagram comes first and its text is folded**
  (` ```diadraw example picture title="…" `). The Examples page draws all seventeen, up to 90 lines
  of text each, and a reader looks for a diagram like their own before they read how it is written.
- **A page in `docs/` shows a `.draw` file by a link that is a paragraph of its own.** The site puts
  the file's diagram there. In the repository it stays a link that works, and the text of the
  example is not copied into the page, where it could fall behind the file the apps ship.
- **An example must be a whole document that the core reads with no diagnostic, error or
  warning.** The build stops with the page and the line otherwise. A reader copies an example
  and opens it in the app, so one that draws there with a warning teaches the warning.
- **The diagram is drawn when the site is built**, as inline SVG by the same code as a rendered
  block (`renderBlock` of `@diadraw/markdown`), so a page needs no script and no WebAssembly to
  show it. The link is the app's share link, which holds the text.
- **It is a plugin of the site, not a word of `@diadraw/markdown`.** The link into the app, the
  labels in five languages and the rule about diagnostics are the website's. If people who use
  the Markdown plugins on their own sites ask to show text and diagram together, the word can
  move there with the link as an option.
- **A Markdown copy keeps the text and leaves the diagram and the link out.** The text says the
  same as the picture, and a share link is a few hundred characters an agent has no use for; the
  [pages for agents](the-plugins-skill-is-the-websites-page-for-agents.md) say how to make one.
- **The build checks each figure it wrote.** In an MDX page the Markdown processor once nested
  the caption inside the picture, where the link stood on the diagram's white and could not be
  read in the dark theme. After a build, every example's figure must be a picture and then a
  caption with its link (`checkExamples` in `site/scripts/example-blocks.mjs`).
