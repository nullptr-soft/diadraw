# The diadraw lib commands

`diadraw lib` makes a library, and installs libraries for the documents of a project.

| Command                                 | What it does                                                          |
| --------------------------------------- | --------------------------------------------------------------------- |
| `diadraw lib init [dir] [--name NAME]`  | Starts a library: a manifest, an example shape and fragment, a README |
| `diadraw lib build [dir] [-o file]`     | Checks the library and builds it into one bundle, `dist/library.json` |
| `diadraw lib pack [dir] [-o dir]`       | Builds it, writes `dist/<name>-<version>.ddlib`, prints its integrity |
| `diadraw lib add <library> [--range R]` | Installs a library into the cache and pins it in `diadraw-lock.json`  |
| `diadraw lib install`                   | Makes the cache hold everything the lockfile pins                     |
| `diadraw lib list`                      | Lists the built-in libraries and the installed ones                   |

`dir` is the library's folder. Without it, the command works in the current folder.

No command uses the network. To use a library from the web, download its `.ddlib` and add the
file.

## From a new library to a document

```bash
diadraw lib init shapes --name team-shapes
diadraw lib build shapes
diadraw lib pack shapes
diadraw lib add shapes/dist/team-shapes-0.1.0.ddlib
```

`lib add` prints the `import` to paste into the document:

```
added team-shapes@0.1.0 as team-shapes@^0.1.0 (/work/diadraw-lock.json)
import it with: import "team-shapes@^0.1.0" as team_shapes
```

[The manifest](manifest.md) says what a library's folder holds, and
[Bundles and sanitising](bundles.md) what `lib build` writes.

## Where lib build and lib pack write

| The command           | The file it writes                                    |
| --------------------- | ----------------------------------------------------- |
| `lib build`           | `dist/library.json` in the library's folder           |
| `lib build -o <file>` | `<file>`                                              |
| `lib pack`            | `dist/<name>-<version>.ddlib` in the library's folder |
| `lib pack -o <dir>`   | `<name>-<version>.ddlib` in the folder `<dir>`        |

Without `-o`, the file replaces what is in its place. A link there is replaced by the file, and
the file it led to is left as it is. A `dist` that is a link out of the library's folder, or a
link to nothing, is not written into:

```text
lib build: /work/shapes/dist is a link that does not lead to a folder inside the library; name the output with -o
```

`lib init` writes through no such link either. It leaves a file that is there, a link included,
and stops at a `shapes` or `fragments` folder that is a link out of the library's folder.

A command that cannot write its file says which one, and fails:

```text
lib pack: cannot write /work/afile/team-shapes-0.1.0.ddlib
```

## What lib add takes

| Given                                  | What it installs                                        |
| -------------------------------------- | ------------------------------------------------------- |
| A library's folder                     | The library, built first                                |
| A `.ddlib` file, or a bundle's `.json` | That bundle                                             |
| `name` or `name@range`                 | The built-in or cached library: `diadraw lib add c4@^1` |

The lockfile pins the range you gave. Without one it pins `^` and the library's version, and
`--range` pins another: `diadraw lib add shapes --range "~0.1"`.

## The lockfile

`lib add` updates the nearest `diadraw-lock.json`, in the current folder or above it. With none, it
writes one in the current folder. Commit the lockfile with the project:
[Resolving a library](resolution.md) says how a document's `import` reads it.

```json
{
  "lockfileVersion": 1,
  "libraries": {
    "c4@^1": { "version": "1.0.0", "resolved": "builtin", "integrity": "sha256-…" },
    "team-shapes@^0.1.0": {
      "version": "0.1.0",
      "resolved": "libs/team-shapes-0.1.0.ddlib",
      "integrity": "sha256-…"
    }
  }
}
```

| Key         | What it holds                             |
| ----------- | ----------------------------------------- |
| The name    | The `name@range` that a document imports  |
| `version`   | The version that import gets              |
| `resolved`  | Where `lib install` gets the library from |
| `integrity` | `sha256-…` of the canonical bundle JSON   |

`resolved` is one of these:

| `resolved`               | Where the library comes from                                             |
| ------------------------ | ------------------------------------------------------------------------ |
| A path                   | A folder, a `.ddlib` or a bundle, relative to the lockfile               |
| `builtin`                | The built-in libraries                                                   |
| `cache:<name>@<version>` | The local cache alone, so `lib install` cannot restore it somewhere else |
| A URL                    | Nowhere: `lib install` does not fetch it, and reports the library failed |

## What lib install checks

`lib install` reads the nearest lockfile. A library the cache already holds, with the lockfile's
integrity, is left as it is. Any other is read from `resolved` and checked twice before it goes
into the cache:

- Its version is the `version` the lockfile pins.
- Its integrity is the lockfile's `integrity`.

The command prints `installed`, `cached` or `failed` for each library, and fails when one did.

## draw.io's stencil sets

`lib build --drawio` converts draw.io's stencil sets, one library per set:

```bash
diadraw lib build --drawio stencils.min.js --set aws4,flowchart -o libs
```

`--set` names the sets to convert, and all of them are converted without it. `-o` names the folder
the libraries go into, and must be given. [draw.io stencils](drawio-stencils.md) says what the sets
are and why DiaDraw does not ship them.
