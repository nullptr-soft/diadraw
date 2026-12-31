# Importing a library

A document names each library it uses in an `import` line. It then writes the library's names
with the library's alias:

```
import "c4"
import "cloud-icons@^2.1" as icons

style gateway { shape icons:gateway }

model {
  web = c4:browserapp "Web shop"
  gateway = component "Gateway"
  web -> gateway
}
```

## The import line

An import is written `import "<name>[@<range>]" [as <alias>]`. The imports go before the model: one
further down is read too, and `diadraw format` moves it to the top.

| Part         | What it says                                                     |
| ------------ | ---------------------------------------------------------------- |
| `<name>`     | The library, such as `c4` or `@acme/cloud-shapes`                |
| `@<range>`   | The versions that will do, as a [version range](#version-ranges) |
| `as <alias>` | The name under which the document writes the library's names     |

Without `as`, the alias is the last segment of the library's name. Each run of characters that an
identifier cannot hold becomes one `_`, so `@acme/cloud-shapes` is written `cloud_shapes`.

Two rules hold for aliases:

- An alias names one library in a document. A second `import` with the same alias is an error.
- An alias cannot be `tag` or `relationship`. They are keywords of a selector, so no style rule
  could name the library's kinds.

The same keyword reads another file of the model. A string that ends in `.draw` names a file, and
any other names a library: see [Models in several files](../dsl/models-in-several-files.md).

The old `use` line is an error that shows the `import` to write.

## A library's names in a document

| Written                   | Where                     | What it names                         |
| ------------------------- | ------------------------- | ------------------------------------- |
| `shape <alias>:<shape>`   | In a style block          | A shape or a composite of the library |
| `<id> = <alias>:<kind>`   | In the model              | An element kind the library adds      |
| `-[<alias>:<kind>]->`     | In a line of the model    | A relationship kind of the library    |
| `theme <alias>:<name>`    | In the document or a view | A theme of the library                |
| `notation <alias>:<name>` | In a view                 | A notation of the library             |

The language reference has a chapter on each:

- [Element kinds from libraries](../dsl/library-element-kinds.md)
- [Relationship kinds](../dsl/relationship-kinds.md)
- [Styles and themes](../dsl/styles-and-themes.md)
- [Notations](../dsl/notations.md)

A shape that says which kind it draws can be written as a kind too: see
[A shape that is a kind too](../dsl/library-element-kinds.md#a-shape-that-is-a-kind-too).

### Names that are not found

A name is not found when its library is not installed, or has no such shape or kind. The diagram
is still drawn:

| Not found | The element is drawn as |
| --------- | ----------------------- |
| A shape   | Its kind's usual shape  |
| A kind    | A box                   |

Each is a warning in `diadraw check`, in `diadraw render` and in the editor.

## Imports in the diagram's properties

With nothing selected, **Imports** in the properties lists the libraries and files that the
document imports, so you can change them without writing the lines yourself.

| To                         | Do this                                                                      |
| -------------------------- | ---------------------------------------------------------------------------- |
| Import a library           | Click **Add import** and type its name, or pick it from the list             |
| Import a file              | Click **Add import** and type its path, such as `people.draw`                |
| Write its names otherwise  | Type another **Alias**. `uml:class` becomes `u:class` everywhere             |
| Say which versions will do | Type a [range](#version-ranges) in **Versions**, or empty it for any version |
| Stop importing something   | Click **−**                                                                  |

**Versions** shows for a library that does not come with DiaDraw. A new import of one starts with
its major version (`team-shapes@^2`), and you can type the range with the name too.

The app says why when a change cannot be made, and leaves the text alone:

- The alias is taken by another library, a kind, an element, a relationship or a scenario, or it is
  `tag` or `relationship`.
- The text still needs what the import brings. The message names the first line that does.
- A file cannot be read, or it has an error.
- The document is not saved yet, so it has no folder to read a file from.

What an imported file imports is listed too, and is changed in that file.

## Version ranges

A range says which versions of the library will do. Ranges are semver: `^1`, `~1.2`, `1.x`,
`>=1.2 <2`, `1.2 - 1.6`, `^1 || ^2`, or one exact version. Without a range, any version will do.

| The library | How its version is fixed                                                                |
| ----------- | --------------------------------------------------------------------------------------- |
| Built in    | It comes with the app, so it is written without a range: `import "uml"`                 |
| On disk     | The lockfile that [`diadraw lib add`](commands.md) writes pins it, or a range you write |

The apps, completion and the importers all write a built-in library without a range.
[Resolving a library](resolution.md) says which version an import gets.
