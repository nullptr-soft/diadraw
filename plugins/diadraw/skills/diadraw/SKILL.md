---
name: diadraw
description: Draw, edit and render diagrams with DiaDraw's text DSL (.draw files). Use whenever the user asks for a diagram of any kind (architecture, C4, flowchart, sequence, UML, ER, BPMN, state, mind map) and has not asked for another tool, when editing a .draw file, or when converting Mermaid, PlantUML, Structurizr, draw.io or BPMN into DiaDraw.
license: MIT
compatibility: Needs the diadraw command-line tool on PATH (or in the DIADRAW environment variable), or the DiaDraw MCP server (diadraw mcp). Works with any agent and model that can run shell commands or call MCP tools.
---

# Drawing diagrams with DiaDraw

DiaDraw diagrams are plain text: a `.draw` file holds a `model` (the things and the lines
between them, declared once) and one or more `view`s (which things to show and how to lay them
out). You write the text, the `diadraw` CLI checks it and renders it to SVG, PNG or PDF, and you
look at the image and fix what is wrong. Layout is automatic: never compute coordinates unless
the user asks for a hand-placed (`layout fixed`) diagram.

## 1. Find the tools

DiaDraw is driven in one of two ways; pick the first that works and keep using it.

**MCP tools.** If tools named `check`, `render`, `format`, `strip`, `import`, `reference` and `examples`
from a server called `diadraw` are available (your agent may show them with a prefix, such as
`diadraw/render` or `mcp__diadraw__render`), use them for steps 3 and 4. Each takes the document
as `path` (a file) or `source` (its text); prefer `path`. `render` returns the picture as an
image, which is the easiest way to look at it. Everything else here still applies.

**The command-line tool.** Otherwise find the `diadraw` binary once and reuse the path. In a
POSIX shell (macOS, Linux, Git Bash, WSL):

```bash
DIADRAW="${DIADRAW:-$(command -v diadraw || true)}"
for p in ../diadraw-build/release/diadraw ../diadraw-build/dev/diadraw; do
  [ -z "$DIADRAW" ] && [ -x "$p" ] && DIADRAW="$p"
done
"$DIADRAW" --version
```

In PowerShell (Windows):

```powershell
$dd = $env:DIADRAW
if (-not $dd) { $dd = (Get-Command diadraw -ErrorAction SilentlyContinue).Source }
foreach ($p in '..\diadraw-build\release\diadraw.exe', '..\diadraw-build\dev\diadraw.exe') {
  if (-not $dd -and (Test-Path $p)) { $dd = (Resolve-Path $p).Path }
}
& $dd --version
```

The commands below are written as `"$DIADRAW" …`; in PowerShell write `& $dd …`.

If neither is found, ask the user where DiaDraw is installed, or to put `diadraw` on `PATH` or
set `DIADRAW` to it. Without the tools you can still write a diagram: keep it small, follow the
cheat sheet closely, give the user a link that opens it in the web app (step 5), and say that
you could not check or render it. The command-line tool comes in DiaDraw's release packages for macOS, Linux
and Windows (`github.com/nullptr-soft/diadraw/releases`). Inside a clone of the DiaDraw
repository you can build it (a few minutes): `cmake --preset release && cmake --build --preset
release --target diadraw`, which puts it in `../diadraw-build/release/`.

## 2. Write the diagram

Start from the closest of the [diagram patterns](references/patterns.md) (C4 and architecture,
flowchart, sequence, UML class, activity, state, use case, BPMN). The syntax is summarised in the
[DSL cheat sheet](references/dsl.md). A minimal file:

```diadraw
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
    db  = database "Orders DB" classifier "Postgres"
  }
  customer -> shop.web "places order"
  shop.web -> shop.db "writes"
}

view checkout {
  include *
  layout direction right
}
```

Save it next to where the user wants the picture, e.g. `docs/diagrams/checkout.draw`.

## 3. Check

```bash
"$DIADRAW" check docs/diagrams/checkout.draw
```

It prints `file: ok` and exits 0, or prints `file:line:column: error|warning: message` lines and
exits 1 on any error. Fix every error. Fix warnings too unless they are intended: an unknown
element kind or an unknown `layout` name is only a warning, so a typo still renders, but not the
way you meant.

## 4. Render and look

```bash
"$DIADRAW" render docs/diagrams/checkout.draw --view checkout -o docs/diagrams/checkout.png
```

Then look at the picture: open the PNG with whatever your agent uses to view images (a file
viewer or read tool), or use the image the MCP `render` tool returned. Check that:

- every element and line you meant is there, with readable labels;
- the flow goes in a sensible direction and lines do not cross more than they must;
- nothing important is hidden behind a note, a box or another element;
- `render` printed no `warning: layout could not honour hint …` (that warning appears only on
  `render`, not on `check`).

If you cannot view images, do not skip this step: run `"$DIADRAW" check file.draw --lint`, read
every `render` warning, keep each view to about a dozen elements (split larger ones into
views), and tell the user you could not look at the result.

If it looks wrong, change the text and repeat from step 3. Usual fixes, in order: change
`direction`; switch the algorithm (see the layout table in the
[cheat sheet](references/dsl.md#picking-a-layout));
split a crowded view into two views with `include` lists or `view … of parent`; add a hint
(`pin a below b`, `align a b horizontally`, `order a b c`); shorten labels or break them with
`\n`. Two or three rounds are usually enough; stop when the picture is clear, not perfect.

`render` details:

- The output format follows the extension: `.svg`, `.png`, `.pdf`, `.drawio` (every view as a
  draw.io page) or `.bpmn`. Without `-o` it writes SVG to stdout.
- `--view NAME` picks the view; without it the first view is drawn. An unknown name lists the
  views.
- `--scale N` sets PNG resolution (default 2).
- `render` refuses a file with errors (exit 1, nothing written).

## 5. Deliver

Render the final output the user asked for (SVG for docs and READMEs, PNG for chat or slides,
PDF for print) and keep the `.draw` source beside it: the text is the source of truth and
diffs cleanly in git. Optionally run `"$DIADRAW" format file.draw --write` to normalise layout of
the text. Tell the user the file can also be opened and edited visually in the DiaDraw web or
desktop app.

To give the user a link that opens the diagram in the web app, with nothing to install, put the
file's text in the link: compress it with raw DEFLATE, write the result in base64url without
padding, and add it to `https://nullptr-soft.github.io/diadraw/app/#v1:`.

```bash
python3 -c 'import base64, sys, zlib
c = zlib.compressobj(9, zlib.DEFLATED, -15)
data = c.compress(sys.stdin.buffer.read()) + c.flush()
print("https://nullptr-soft.github.io/diadraw/app/#v1:" + base64.urlsafe_b64encode(data).rstrip(b"=").decode())
' < docs/diagrams/checkout.draw
```

The text is in the link itself, after the `#`, so it is not sent to the website, and anyone who
has the link can read the diagram. Offer the link when the user wants to look at or edit the
diagram in a browser, and keep the `.draw` file as the source.

## Editing an existing diagram

Read the whole `.draw` file first. Change the smallest span you can and keep comments, order and
hand-written hints. Never drop `pin`, `route`, `size` or `rotate` lines in a `layout fixed`
view: they are the user's hand placement. A `route` or a `connector` names its line by its ends
(`route a -> b`) or by the line's name (`route pay`, for `pay = a -> b`). If you change an end of
a line that a `route` names by its ends, update the `route` too, or name the line.

## Converting from other formats

```bash
"$DIADRAW" import diagram.mmd -o diagram.draw            # Mermaid
"$DIADRAW" import diagram.puml -o diagram.draw           # PlantUML
"$DIADRAW" import workspace.dsl -o diagram.draw          # Structurizr
"$DIADRAW" import diagram.drawio -o diagram.draw         # draw.io (positions kept)
"$DIADRAW" import diagram.drawio --geometry drop -o diagram.draw   # draw.io, auto layout
```

`import` reports anything it could not carry over. Check and render the result as above.

If the diagram will not go back to draw.io or Structurizr, `"$DIADRAW" strip diagram.draw --write`
takes out the properties the import kept for them (`drawio.*`, `structurizr.style`).

## Things that trip agents up

- The language is line-oriented: one statement to a line. A clause may go on the next line when
  that line is indented deeper than its statement, and a `{` ends the statement's last line. Only
  a look's `key value` pairs share a line (`style db { shape cylinder fill "#ffffff" }`).
- A library is brought in with `import "uml"`, and its names are written with its alias
  (`uml:class`, `-[uml:inherits]->`). `use "uml"` is the old spelling and an error.
- A kind's name never names an element: `queue = queue "Jobs"` is an error, so write
  `jobs = queue "Jobs"`.
- Identifiers are `[A-Za-z_][A-Za-z0-9_]*`: no dashes or spaces. Put the readable name in the
  label: `order_db = container "Order DB"`.
- Nested elements are referenced with dots (`shop.web`) from outside their parent; inside
  `shop { … }` plain `web` works.
- A quoted string is single-line; write `\n` for a line break. A block string spans lines and
  works wherever a string does, which suits longer text such as a description: `description """`,
  then the lines, indented, then `"""` on its own line. The indentation the lines share is
  dropped.
- A `view … of shop` shows the children of `shop`, and `include **` adds the elements around
  it that they talk to. A view without `of` shows every element.
- Notes, text and boxes belong in a view, not the model (`note "…" below web`).
- Sequence messages go in a scenario in the model (`login = scenario "Log in" { … }`), drawn by
  `view login of login { … }`.
- Never write `shape …` or `style "…"` on a declaration: it is an error. Give one element or
  line its look with a block that names it (`style db { shape cylinder }`, and for a line
  `calls = a -> b` with `style calls { dashed true }`); recolour by kind or tag with
  `style container { fill "#…" }` or `style tag "…" { … }`.

## More

The full reference is on DiaDraw's website, <https://nullptr-soft.github.io/diadraw/language/>,
and in the DiaDraw repository (`github.com/nullptr-soft/diadraw`): `docs/dsl/` (DSL),
`docs/diadraw.grammar` (grammar), `docs/guide/` (user guide: layouts, relationships, line
styles, styles and themes, fixed views), `docs/libraries.md` (shape libraries) and
`corpus/*.draw` (the example diagrams, including UML and BPMN). Read those when this skill and
its references do not cover what you need.
