# Element kinds from libraries

- **Plugins that add element kinds are libraries.** A manifest's `kinds` declares them, next to
  the shapes they draw with, and they travel the same way: `use`, the lockfile, the cache, the
  built-ins. No second extension mechanism, nothing executable, and the WebAssembly module and
  native hosts resolve them identically. A kind is data (a shape and colours), so code-defined
  kinds (custom layout or rendering) would need a different mechanism; nothing asks for one yet.
- **Library kinds are always qualified (`acme.service`).** It keeps parsing independent of
  library resolution (the parser never needs the libraries to know what a name means), and two
  libraries, or a library and a later built-in, cannot claim the same kind. Unqualified aliases
  for kinds could come later as an opt-in per `use`.
- **The model stores the qualified kind as written.** Like `shape alias.x`, the alias is
  document-local; tools that read the model JSON resolve it through `libraries`.
- **Checking a kind is the host's job.** The parser only checks that the alias is declared;
  whether the library has the kind is reported where libraries are resolved (language server,
  CLI), next to the unknown-shape warning (`library::unknown_references`).
- **Renderer: a `KindResolver` beside the `ShapeResolver`.** Kinds and shapes are separate
  namespaces in a library (`c4.person` may be both), so they resolve separately.
  `LibraryArt` carries both; it converts from a bare `ShapeResolver`, so existing session
  providers keep compiling.
