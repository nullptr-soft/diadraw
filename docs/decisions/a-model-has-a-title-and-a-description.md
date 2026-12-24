# A model has a title and a description

A model needed a place to say what it is called and what it is about: a document's heading, an
importer's workspace name, what an agent or a reader learns before the first box. Both are written
in the head of the `model` block, as an element's label and description are:

```
model "Order system" description "How an order goes from the shop to the warehouse." {
  shop = system "Shop"
}
```

- **The model** has `title` and `description`, both optional strings, kept in its JSON as
  `title` and `description` and set together by one operation, `describeModel`, whose inverse
  puts both back.
- **Why the head of `model`** (principles 1 and 2): what the model is called and what it is about
  stay true however it is drawn, so they belong to the model, not to a view, a style or a theme. A
  label after the word and a `description` clause are how the language already names and
  describes an element, so the model takes the same two constructs and no new keyword; a `title`
  keyword would have been a second way to write a label. The head takes nothing else: any other
  clause before the `{` is an error that names the two it takes.
- **A view still has no title.** A heading drawn on a view is presentation, and stays a `text`
  decoration; the model's title is not drawn by any view.
- **Several `model` blocks** may each give them; the last one written wins and each later one
  gets the warning of [a clause written twice](a-clause-written-twice-warns-and-the-last-valid-one-wins.md).
  The editors write the title and description in the block that gives them, else in the first
  `model` block, as the smallest edit of its head; a document with no `model` block, or with more
  than one block that gives them, is printed again.
- **The editors**: the properties panel shows the model's Title and Description as its first two
  fields while nothing is selected, on every platform, through the same `DocumentFields` the theme
  and style fields use. A field left empty, or with blanks only, removes its part.
- **Not yet**: the importers do not read a source's own title (Structurizr's workspace name and
  description, PlantUML's and Mermaid's `title`), and no exporter writes the title into its file.
  Each is a small change on top of the model field when it is wanted.
