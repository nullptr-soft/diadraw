# draw.io editor for Confluence

(Superseded: the app, `src/apps/confluence-drawio`, has been removed from the repository. It
bundled draw.io's stencils and icons, which draw.io's terms forbid in Atlassian products without
JGraph's written permission. DiaDraw's own Confluence app and its draw.io import and export stay.)

- **A second Forge app, not a second macro.** `src/apps/confluence-drawio` is its own app, so a
  site can install the draw.io editor without DiaDraw's WebAssembly core (and the `unsafe-eval`
  script policy it needs), and the DiaDraw app does not have to ask for an external frame.
- **draw.io bundled with the app, in a frame.** The editor is draw.io itself (Apache 2.0),
  unchanged, from the `draw.war` of a pinned release (checked by SHA-256), driven through its
  embed mode's JSON message protocol. Bundling keeps the diagram and the code that edits it on
  Atlassian's servers, with no external frame for administrators to approve; it costs about
  29 MB (zipped) per deploy and moving to new draw.io releases by hand. Leaving out the server
  side, sources, maps, the viewer and other integrations' bundles takes a third off. A build with
  `DRAWIO_URL` loads draw.io from embed.diagrams.net or a self-hosted copy instead. The app says
  "draw.io editor" to describe what it opens and does not use draw.io's logo or name as its own,
  since it is not a JGraph product.
- **One editable SVG stored with the macro.** Save asks draw.io for `xmlsvg`: the drawing with the
  whole `.drawio` file (every page) in its `content` attribute. The page shows that SVG as an
  image without loading draw.io, the editor opens the same SVG again, and the SVG download is a
  file draw.io can open. It is stored in the macro's configuration (deflated and Base64-encoded)
  rather than in Forge storage or an attachment, so it is copied, versioned and exported with the
  page like any other macro and the app needs no scopes. The image is pinned to the page's light
  or dark theme, since draw.io draws default colours with CSS `light-dark()`.
