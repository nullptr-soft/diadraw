# A document's kind gives its compartments options

A library's manifest could give a compartment a title, draw it when empty and put it in the corner,
and a kind declared in a document could only name it. A document's kind now says the same three
things: `compartment risk "risks" { keepEmpty true }`, `compartment input { placement corner }`.

- **The title is a label.** An item's text already goes in quotes after its name
  (`login = requirement "Log in"`, `note n "Check this"`), so a `title` key would be a second way
  to write one (principle 2). It is the option used most, and this is its shortest form.
- **The other options are a block**, as a decoration's look is. A kind's entries do not end with
  their line, so `compartment risk title "risks"` was read as a compartment and a style key of the
  kind, without a message. That spelling is now an error that shows the right one (principle 4).
- **The names are the manifest's**, `keepEmpty` and `placement`, so a word means one thing in both
  places. `showEmpty` reads a little better, but would be a second word for it.
- **They belong in the kind** (principle 1): a kind carries its notation, as it does its shape. The
  model's elements hold only the lines.
- **A kind may change a compartment it inherits.** Only what it says changes, and the compartment
  keeps its place, so `kind entity = uml:class { compartment attribute "columns" }` is still a
  class. Without this, a new title would cost the base. Naming one without an option still warns.
  A title and `keepEmpty` can be taken away (`""`, `false`), but nothing takes a compartment out of
  the corner: no kind has needed it.
  A library's kind changes a compartment it inherits in the same way; before, the base's options
  won.
- **The corner holds one compartment**, counting the inherited ones. A second is an error, and is
  drawn under the name so that its lines still show.
- **The renderer lays the document's options over the library's in one place**
  (`drawn_compartments`), which the measure, the drawing and the checks share.
- The owner chose this design before it was built.
