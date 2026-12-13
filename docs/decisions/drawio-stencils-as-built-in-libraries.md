# draw.io stencils as built-in libraries

> No longer shipped: see [draw.io stencils are not shipped](drawio-stencils-are-not-shipped.md)
> (2026-12-10). The sets are still generated and read as below when a copy is pointed at.

- **Shipped, restricted: Andriy's decision (2026-11-03).** All 204 of draw.io's stencil sets
  (9,088 shapes) ship as built-in `drawio-<set>` libraries, although the licence check marks them
  `restricted`: draw.io is Apache-2.0, but its stencils may not be used in, distributed for use
  with, or incorporated into Atlassian products or the Atlassian marketplace without written
  permission, and the vendor sets (AWS, Azure, GCP, Cisco, IBM, …) are subject to the vendors'
  trademark terms. Each manifest carries that text as `licenseNotes`; `assets/NOTICE`
  holds the attribution, the restriction, the vendor note and the Apache-2.0 text;
  `diadraw lib list`, the web palette and the import report say "restricted". DiaDraw itself is
  not an Atlassian product, so it may ship them; anyone building DiaDraw into one must not.
- **Pinned and reproducible.** `tools/gen/drawio_stencils.mjs` regenerates
  `assets/drawio/` from draw.io 32.6.9 (commit `3e707fd2`), checking the SHA-256 of
  `stencils.min.js`; downloading or reading a local checkout gives byte-identical output.
- **Compact and lazy.** Each set is a gzipped bundle (4.31 MB for all sets, the largest
  `drawio-aws4` at 703 KB) plus an 88 KB index of sets and draw.io style names. Nothing is
  loaded up front: hosts install a loader (`setDrawioLoader`: the file system in Node, asset URLs
  in the web app) and `preloadLibraries(model.libraries)` fetches the sets a document uses before
  the synchronous resolver runs. The web app's main chunk grew by 30 KB (6.5 KB gzipped) for the
  URL list, loader and palette; the sets are 205 separate assets, never inlined.
- **Drawn in the cell's colours.** The converter writes placeholder colours (`#fffffe` fill,
  `#000001` stroke, `#374152` glyph fill) and libraries declare them in `colors`; the renderer
  swaps them for the element's fill and stroke, as draw.io applies a cell's style to its
  stencil. Tile icons (AWS `resourceIcon`/`productIcon` with `resIcon`/`prIcon`, Cisco 2019
  `cisco19.rect` with `prIcon`) draw the glyph in the stroke colour on a tile of the fill colour
  (`iconBackground`). Styled elements draw the stencil filling the cell (`aspect=fixed` keeps
  proportions) with the label where the style puts it.
- **The draw.io importer maps stencils to the libraries** (adding the `use`) whenever the index
  is available; `stencils: false` keeps icon boxes. Over the draw.io corpus, 2,638 of 3,583
  stencil shapes now draw with their artwork; the other 945 are shapes draw.io draws in code
  (floor-plan walls and doors, AWS groups, arrows, mock-ups, 3D AWS servers), not stencils.
