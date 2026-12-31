# Diagrams in Confluence

DiaDraw for Confluence Cloud adds a **DiaDraw diagram** macro to Confluence pages. You write the
diagram's text in the macro's editor, and the page shows the diagram. The text is saved with the
macro, so anyone who can edit the page can open the diagram again and change it.

The diagram is drawn in the reader's browser, by the same core as the apps. The app is an
Atlassian Forge app with no server of its own: the diagram's text stays in your Confluence site.

```diadraw render
model {
  author = person "Author"
  confluence = system "Confluence page" {
    macro = container "DiaDraw macro" classifier "Forge app"
    core = container "DiaDraw core" classifier "WebAssembly"
  }
  author -> confluence.macro "writes the text"
  confluence.macro -> confluence.core "draws it in the browser"
}

view page of confluence {
  include *
  layout direction right
}
```

## Adding a diagram

1. Edit a page, type `/diadraw` and pick **DiaDraw diagram**. The editor opens with a small
   example.
2. Replace the example with your diagram. The text is on the left, and the drawing on the right
   follows as you type.
3. Pick the **View** to show when the text has more than one, and a **Theme**.
4. Press **Save**, or Ctrl+S (⌘S on a Mac). **Cancel** leaves the macro as it was.

To change the diagram later, select the macro in the page editor and press its **Edit** button.

## The editor

The text pane is the web app's, with line numbers and syntax colours, so it edits the same way:

| To                | Do this                                                                                                         |
| ----------------- | --------------------------------------------------------------------------------------------------------------- |
| See what is wrong | Errors are underlined in the text and listed under it with line and column. Click one in the list to jump to it |
| Complete a word   | Keep typing: [completion](completion.md) offers what fits                                                       |
| Find text         | Ctrl+F, or ⌘F on a Mac                                                                                          |
| Tidy the text     | **Format source**, Shift+Alt+F. Its [settings](formatting.md) are in the **⋯** menu beside **Source**           |
| Fold a block      | Click the `⌄` in the margin of its first line (see [Folding blocks in the text](folding.md))                    |

While the text has errors, the drawing stays as it last was, dimmed. The text pane turns dark
with the page's dark theme.

## Picking a theme

The **Theme** picker lists the [built-in themes](themes.md#built-in-themes) and the
themes your text declares. It keeps no setting of its own: it changes the text, so the text
stays the whole description of the diagram.

| You pick                                        | What happens in the text                                |
| ----------------------------------------------- | ------------------------------------------------------- |
| A theme                                         | A `theme` line is written, the same line you would type |
| `default`                                       | The `theme` line is taken out again                     |
| A theme, when the view has its own `theme` line | That line changes                                       |

## Importing Mermaid, PlantUML and other diagrams

**Import…** converts a diagram from another tool into DiaDraw text. It reads Mermaid, PlantUML,
Structurizr DSL, draw.io, BPMN 2.0, DMN and CMMN 1.1.

1. Press **Import…**.
2. Paste the diagram, or pick a file. Choose its **Format**; for a file the editor picks it from
   the file's name.
3. Press **Import**.

The import replaces the text in the editor, and Ctrl+Z brings the old text back. What the
importer could not carry over is listed under the editor, so you can add it by hand. This is a
quick way to move diagrams from Mermaid or PlantUML macros to DiaDraw.

## Saving a diagram as a picture

Point at a diagram in the page and two buttons appear in its corner. **SVG** and **PNG** save
the diagram as a file named after its view. The PNG is drawn at twice the diagram's size, for
sharp slides.

## Exporting the page

Confluence's PDF and Word exports cannot run the app. In an export the macro shows the diagram's
text as a code block, under the words **DiaDraw diagram**. Save the diagram as SVG or PNG and
attach it when an export must show the picture.

## Publishing diagrams from a repository

When your diagrams live as `.draw` files in a repository, publish them to a page instead of
pasting them into macros. The publisher draws each view of each file as SVG and attaches it to
the page:

| The file has      | Its attachment is named                  |
| ----------------- | ---------------------------------------- |
| One view, or none | `checkout.svg`                           |
| Several views     | `checkout-<view>.svg`, one for each view |

Publishing again adds a new version of each attachment whose drawing changed and skips the
rest, so the images on the page follow the repository.

Insert an attachment into the page once, and later publishes update it in place. Use
Confluence's image picker, or let `--insert` add an image of each new attachment at the end of
the page.

### From a terminal

With the repository built (see the [app's README](../../src/apps/confluence/README.md)):

```bash
export CONFLUENCE_BASE_URL=https://example.atlassian.net
export CONFLUENCE_EMAIL=you@example.com
export CONFLUENCE_API_TOKEN=…   # from id.atlassian.com, Security, API tokens
node path/to/diadraw/src/apps/confluence/dist/cli.js publish docs/diagrams/*.draw --page 123456 --insert
```

| Option          | What it does                                                             |
| --------------- | ------------------------------------------------------------------------ |
| `--page <id>`   | The page to attach to: the number in its URL, after `/pages/`            |
| `--view <name>` | Publishes only that view; repeat the option for several                  |
| `--insert`      | Adds an image of each new attachment at the end of the page              |
| `--dry-run`     | Draws the files and lists the attachments, without contacting Confluence |

A file with errors stops the publish with its errors, like `diadraw check`. The site and the
account can also be given as `--base-url` and `--email`. The token is read only from
`CONFLUENCE_API_TOKEN`, so it stays out of the shell's history.

### In GitHub Actions

The `DiaDraw to Confluence` action does the same on every push. Keep the account and its API
token in repository secrets:

```yaml
name: Diagrams to Confluence
on:
  push:
    branches: [main]
    paths: ['docs/diagrams/**']
jobs:
  publish:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - uses: nullptr-soft/diadraw/src/apps/confluence@main
        with:
          files: docs/diagrams/**/*.draw
          page-id: '123456'
          base-url: https://example.atlassian.net
          email: ${{ secrets.CONFLUENCE_EMAIL }}
          api-token: ${{ secrets.CONFLUENCE_API_TOKEN }}
```

Two more inputs match the terminal's options: `views`, a list of view names separated by
spaces, and `insert: 'true'`.

The action builds the DiaDraw core on each run, which takes a few minutes, until the core is
published as a package.

## Installing the app

The app is not in the Atlassian Marketplace yet. A site administrator installs it from the
DiaDraw repository with the Forge command line tool; the steps are in
[src/apps/confluence/README.md](../../src/apps/confluence/README.md).
