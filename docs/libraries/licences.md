# Licences

Every library names the licence of its drawings in `license`, as an SPDX expression. `lib build`,
`lib add` and the generator of the built-in libraries read it and give the library a status:

| Status       | When                                                   | What happens                               |
| ------------ | ------------------------------------------------------ | ------------------------------------------ |
| `allowed`    | A licence on the allow-list, with no `licenseNotes`    | The library can ship with DiaDraw          |
| `restricted` | A licence on the allow-list, with `licenseNotes`       | A warning: fine for local use, not shipped |
| `disallowed` | One of the licences that are not allowed, listed below | `lib build` fails                          |
| `unknown`    | Anything else                                          | A warning: fine for local use, not shipped |

`licenseNotes` holds terms that go beyond the licence. A manifest with no `license` is an error.

`lib add` of a library's folder builds it, so it fails on a `disallowed` licence too. A bundle
that is already built is added, with a warning.

## The allow-list

These licences are allowed: `MIT`, `MIT-0`, `Apache-2.0`, `BSD-2-Clause`, `BSD-3-Clause`, `ISC`,
`0BSD`, `CC0-1.0`, `CC-BY-4.0` and `Unlicense`.

A library whose manifest says `"license": "UNLICENSED"` and `"source": { "kind": "original" }` is
allowed too. The check reads it as original work of this project.

## Licences that are not allowed

A licence is `disallowed` when its name starts with one of these:

| What the licence does                 | Names that start with                 |
| ------------------------------------- | ------------------------------------- |
| Forbids commercial use                | `CC-BY-NC`                            |
| Forbids changed copies                | `CC-BY-ND`                            |
| Is copyleft, or limits who may run it | `GPL`, `AGPL`, `LGPL`, `SSPL`, `BUSL` |
| Gives no licence at all               | `proprietary`                         |

## Expressions with AND and OR

`OR` separates alternatives, and `AND` joins the terms of one alternative. Case does not matter,
and a `+` at the end of a name is ignored.

| Status       | The expression                                     | Example               |
| ------------ | -------------------------------------------------- | --------------------- |
| `allowed`    | Every term of one alternative is on the allow-list | `GPL-3.0-only OR MIT` |
| `disallowed` | Every alternative has a term that is not allowed   | `MIT AND GPL-2.0`     |
| `unknown`    | Neither of the two                                 | `MPL-2.0`             |

"Not allowed" there means one of the names of the table above, not any name off the allow-list.

## The two vendor exceptions

AWS and Google publish their icons for diagrams with no licence of their own, and the built-in
libraries ship them as published. So two licence names are `allowed`, each for one built-in
library only:

| Licence name                        | Allowed for                      |
| ----------------------------------- | -------------------------------- |
| `LicenseRef-AWS-Architecture-Icons` | `aws`: [The aws library](aws.md) |
| `LicenseRef-Google-Cloud-Icons`     | `gcp`: [The gcp library](gcp.md) |

The manifest must have that library's name, the vendor's page as its source and no extra terms.
In any other library the two names are `unknown`.

## What ships with DiaDraw

Only `allowed` libraries are built from `assets/builtin/` into the built-in libraries.

draw.io's stencil sets are `restricted` and are not shipped at all.
[draw.io stencils](drawio-stencils.md) says how to build them yourself. The decision record
[draw.io stencils are not shipped](../decisions/drawio-stencils-are-not-shipped.md) says why.
