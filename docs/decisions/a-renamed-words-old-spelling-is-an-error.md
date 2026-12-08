# A renamed word's old spelling is an error

The consistency review's next steps rename words. The first rename (a theme's node colouring its
label with `fontColor`, where it said `text`) kept the old spelling readable with a warning. Later
renames did not (see "One classifier for tech and the stereotype" and "Relationships have
kinds"), and once a theme's body became style rules, the `node` blocks that held `text` went
too. Before 1.0 a rename replaces the word outright:

- **The old spelling is an error that shows the new one**, in the DSL and in library manifests,
  so a file written before the rename says what to change instead of drawing differently.
- **The printer, the model and model JSON hold only the new spelling.** Nothing downstream reads
  both.
