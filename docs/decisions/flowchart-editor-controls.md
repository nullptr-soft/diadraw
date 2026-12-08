# Flowchart editor controls

Every app (GTK, macOS, Windows and the web) can now add the flowchart library's symbols and reach
what loops and predefined processes own:

- **Add lists the flowchart kinds**, in a Flowchart submenu grouped by the library's categories
  (`dd::host::add_choices`), and the first one writes `use "flowchart@^1" as fc` with it, as one
  change on the native apps. The alias is `fc`, as the docs write it, or `fc2`, `fc3`… when a
  `use` or a declared kind has that name, or an element, a named line or a scenario has it as its
  last name: the names the unknown-kind hint counts. The web's Add and palette write the same, and
  MCP's `reference` gives the library as `use "flowchart@^1" as fc` with `fc.<kind>`; one core
  function, `library::preferred_library_alias`, says the alias for the hint, Add and MCP.
  Add offered only the flowchart library at first (the uml library joined it, below); other libraries' kinds stay in the web palette
  and the inspector. Both are by the library's name (principle 8 exceptions, listed there) until
  the manifest can say a short alias and that Add offers a library.
- **Open Inside** shows the `view … of` the selected element, and writes one named after it
  when there is none, so Add makes steps of a loop or a subroutine there. It is not tied to
  flowcharts: it opens any element.
- **A line drawn to or from an `fc.comment` (or a kind built on it) is `-[fc.annotates]->` from
  the comment**, as the library's description of the comment says to attach it and the
  reference writes it. This is done by the kind's notation name in the core (a
  principle 8 exception, listed there) until a manifest key can say which line kind attaches a
  kind; `bpmn.annotation` would then get its association the same way. (Replaced by the
  manifest's `connects`: see [ER editor controls](er-editor-controls.md).)
