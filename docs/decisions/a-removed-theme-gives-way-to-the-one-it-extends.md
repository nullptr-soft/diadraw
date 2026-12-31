# A removed theme gives way to the one it extends

- **Removing a theme leaves no name behind that nothing declares.** Each `theme` statement and each
  `extends` that names it names the theme it extends instead. A theme changes only what it sets, so
  its base is the nearest look there is. Going back to the document's theme or to `default` would
  change more than the person asked for.
- **A theme that extends none gives way to `default`,** which is
  [not written](a-default-is-not-written.md). Only a view says `theme default`, when the document has
  a theme that the view would take otherwise.
- **The `theme` statements it overrode go too when no known theme is left in their place.** Of
  several in one place the last known one counts, so an old one that nobody sees would start to
  count.
- **A rename to a name that is used but not declared is refused.** What uses it is drawn with the
  default theme now, and would change without being asked about.
- **The app asks nothing before it,** as for a style block. The canvas shows what changed, and one
  undo brings the theme and every use of it back.
- **A rename is an edit of its own** (`renameTheme`), not a removal and a new theme, so the theme's
  lines and comments stay as they are.
- **Files that import this one are not changed.** An edit writes one file. A name they still use is
  reported there, as for a renamed element.
