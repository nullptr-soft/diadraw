# Resolving a library

Resolving an `import` is finding the library it names. DiaDraw looks in three places, in this
order, and takes the first that has a version for the import:

| Order | Where it looks         | The version it takes                                                |
| ----- | ---------------------- | ------------------------------------------------------------------- |
| 1     | The lockfile           | The one that `diadraw-lock.json` pins for exactly that `name@range` |
| 2     | The cache              | The highest that satisfies the range                                |
| 3     | The built-in libraries | The highest that satisfies the range                                |

Nothing here uses the network.

## The lockfile

The lockfile is the nearest `diadraw-lock.json`: in the document's folder, or in a folder above
it. [`diadraw lib add`](commands.md) writes it.

A pin holds for the `name@range` as the document writes it, and only while the cache or the
built-in libraries have the pinned version. Take a lockfile that pins `team-shapes@^0.1.0` to
0.1.0, and a cache that also has 0.1.1:

| The document imports | It gets | Because                                    |
| -------------------- | ------- | ------------------------------------------ |
| `team-shapes@^0.1.0` | 0.1.0   | The lockfile pins this `name@range`        |
| `team-shapes@^0.1`   | 0.1.1   | No pin for it, so the highest in the cache |

## The cache

The cache is a folder that holds one JSON bundle per version of a library. It is `$DIADRAW_CACHE`,
else `$XDG_CACHE_HOME/diadraw/libraries`, else `~/.cache/diadraw/libraries`.

`diadraw lib add` and `diadraw lib install` fill it, and `diadraw lib list` shows what it holds:
see [The diadraw lib commands](commands.md).

## A library that is not found

A library that is in none of the three places is not fetched, and neither is one whose file
there cannot be read. The document gets a warning that says what to run:

| The case                                                   | The warning                                                                                                                                       |
| ---------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------- |
| No version of the library is there                         | Library nope is not installed; run `diadraw lib add nope@^1`                                                                                      |
| Versions are there, but none satisfies the range           | No installed version of c4 matches ^2 (have 1.0.0); run `diadraw lib add`                                                                         |
| A version satisfies the range, but its file cannot be read | Version 0.1.0 of team-shapes is installed, but DiaDraw cannot read its file; add the library again from its folder or file with `diadraw lib add` |

The rest of the document is drawn as
[Names that are not found](importing.md#names-that-are-not-found) says.

## Which apps read the lockfile and the cache

| The app                                                | The libraries it has                              |
| ------------------------------------------------------ | ------------------------------------------------- |
| The CLI                                                | The lockfile's, the cache's and the built-in ones |
| The VS Code extension, its preview and language server | The same                                          |
| The web app and the desktop app                        | The built-in ones                                 |
