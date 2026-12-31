# draw.io stencils

draw.io keeps most of its icons in about 200 **stencil sets**: AWS, Azure, Cisco, flowchart shapes
and more. DiaDraw does not ship them, as [their licence](#what-the-licence-allows) limits where they
may be used. You can use a copy of your own like any library.

A set is a library named `drawio-<set>`, such as `drawio-aws4` or `drawio-cisco19`:

```
import "drawio-aws4@^32" as aws4

style fn { shape aws4:lambda_function }

model {
  fn = component "Handler"
}
```

For most AWS icons, and for Google Cloud's current products, you need no set. The built-in
[aws](aws.md) and [gcp](gcp.md) libraries have them, and the import from draw.io writes those.

## What the licence allows

draw.io is under the Apache License 2.0, and its stencils have one more restriction. Without written
permission, neither they nor the libraries you convert them to may be used in, built into, or
distributed for use with:

- Atlassian's products,
- products from Atlassian's marketplace or plugin ecosystem.

The restriction does not cover the diagrams that you make and export. The icons of AWS, Azure, Cisco
and other vendors are also subject to the vendors' trademark terms. `assets/NOTICE` in DiaDraw's
repository has the full text.

## Two ways to use the sets

|                                                      | All the sets, in one folder    | A few sets, converted by you |
| ---------------------------------------------------- | ------------------------------ | ---------------------------- |
| You need                                             | A copy of DiaDraw's repository | draw.io's stencil file       |
| draw.io's version                                    | 32.6.9                         | That of your copy            |
| [draw.io's import](#importing-from-drawio) uses them | Yes                            | No                           |

Both work in the CLI, in VS Code, and in the packages for Python and Node.js. The web app and the
desktop app have the built-in libraries alone, so they can't use the sets.

### All the sets, in one folder

The folder `assets/drawio/` of DiaDraw's repository has 204 sets with 9,088 shapes. It is there for
building and testing DiaDraw. Set `DIADRAW_DRAWIO` to your copy of it:

```bash
export DIADRAW_DRAWIO=~/diadraw/assets/drawio
diadraw lib list
```

`lib list` then lists every set. The folder is the one that holds `index.json.gz` and `sets/`.

To use a set without the variable from then on, add it once on each computer, while the variable is
set:

```bash
diadraw lib add "drawio-aws4@^32"
```

A program that uses `@diadraw/wasm` gives the folder to `setFileSystem(fs, { drawio: '…' })`. That
is for drawing documents. Its `importDiagram` needs `loadDrawioIndex` and `stencils: true`.

### A few sets, converted by you

draw.io's stencil file is `src/main/webapp/js/stencils.min.js` in its repository,
`github.com/jgraph/drawio`. Convert the sets you want, and add each one:

```bash
diadraw lib build --drawio stencils.min.js --set cisco19,azure -o libs
diadraw lib add libs/drawio-cisco19-1.0.0.json
```

- [`lib add`](commands.md) prints the `import` line for your document.
- A file on its own gives version 1.0.0, which `^32` does not match. In a copy of draw.io's
  repository, `stencils.min.js` gives draw.io's version.
- Without `--set`, every set is converted.
- A single set's `.xml` file works in place of `stencils.min.js`.

A stencil's text, its images and other stencils inside it are not drawn. Shapes that draw.io draws
in code are not stencils, so no set has them.

## Importing from draw.io

The import in the CLI and in the packages for Python and Node.js uses the folder of sets for
draw.io's icons:

| The icon                                | With the folder                    | Without it                             |
| --------------------------------------- | ---------------------------------- | -------------------------------------- |
| One that the `aws` or `gcp` library has | That library's kind                | The same                               |
| Another that a set has                  | The stencil, in the cell's colours | A plain icon box in the cell's colours |
| One that no set has                     | A plain icon box                   | The same                               |

Flowchart symbols and basic shapes, such as rectangles, become DiaDraw's own shapes either way.

The document then imports the sets it uses, at `^32`. Whoever draws it needs them from the folder
too: a set that you convert yourself does not take the cell's colours.

The import in VS Code, the web app and the desktop app always works as it does without the folder.

[DiaDraw's code](../guide/code.md#drawios-stencils) says how the folder `assets/drawio/` is made
again.
