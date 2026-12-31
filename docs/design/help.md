# Design: a Help that teaches DiaDraw

Status: **proposal**, for the owner's review. The owner liked the Help tab's layout and decided
the first step (December 2026): Concepts, Tutorial, Language, Guide and Libraries open the
website's pages, and no app takes a WebKit dependency (#229). The rest of the open questions at
the end are still open. Since then the native macOS, GTK and Windows apps are retired for the
desktop app ([the decision](../decisions/the-desktop-app-is-the-web-app-in-tauri.md)), so Help is
the web app's and the desktop app's, and this proposal no longer plans a Help for each native
shell.

## Why

Help today is a list of shortcuts. On the web the Help tab has five buttons: **Help** (the mouse
and keyboard dialog), **About**, **Examples ▾**, **Report a bug** and **Give feedback**, the
**Help** one opening the mouse and keyboard list (`host/data/canvas-help.txt`).

Everything a person needs to learn DiaDraw already exists, but outside the app:

| Material                  | Where it is                                                            | Shape                                                 |
| ------------------------- | ---------------------------------------------------------------------- | ----------------------------------------------------- |
| DSL reference             | `docs/dsl/`                                                            | 1,870 lines, 30 sections, translated into 4 languages |
| User guide                | `docs/guide/` (25 chapters)                                            | Markdown, translated into 4 languages (most chapters) |
| Libraries and their kinds | `docs/libraries.md`, the library manifests                             | Markdown, JSON                                        |
| Concepts                  | "DiaDraw in nine ideas" (project files, `concepts.draw`)               | A `.draw` file: each card is a live example           |
| Getting started           | `site/src/content/docs/start/first-diagram.mdx`                        | Website page (MDX)                                    |
| Tutorial                  | `site/src/content/docs/learn/tutorial.mdx`, `site/src/tutorial/*.draw` | Six steps, each a whole document                      |
| DSL cheat sheet           | `plugins/diadraw/skills/diadraw/references/dsl.md`                     | 270 lines, written for agents but readable            |
| Examples                  | `corpus/*.draw`, read by the web app (`examples.ts`)                   | Already in the Help tab and File › Examples           |
| Shortcuts                 | `host/data/canvas-help.txt`                                            | Already in every app                                  |
| Hover and completions     | `src/lsp` (`lsp::hover`, `lsp::completions`)                           | Used by VS Code; no app's text pane uses them yet     |

The website shows most of this, but only online, and only for the version on the website. A
person in the desktop app on a train, or on an older release, has the shortcut list and nothing
else.

## Goals

1. **Three kinds of reader, one place.** Someone new wants to know what DiaDraw _is_ (concepts).
   Someone learning wants to _do_ something guided (tutorial). Someone working wants to _look up_
   one thing quickly (reference, shortcuts, a kind's name). Help serves all three, in that order.
2. **The same Help on every platform**: the web app and the desktop app on macOS, Linux and
   Windows, per the platform parity rule.
3. **Offline, and for the version you run.** The desktop app carries its Help inside it;
   nothing in Help needs a network except links that are plainly online (feedback, the website).
4. **One source.** Help is built from `docs/` and the tutorial files, the same files the website
   uses. Nobody writes a page twice, and the translation workflow (`tools/i18n-status.mjs`) stays
   as it is.
5. **Learning by doing.** Every example in Help can be opened as a new, untitled document with
   one click, as the website's **Open in DiaDraw** does.

Out of scope: translating the apps' own buttons and menus (they are English only today), video,
and anything that sends data anywhere.

## The Help tab (web and desktop)

![The Help tab and the Help pane, a mockup: new buttons are marked with an orange dot](help-tab-mockup.png)

```
┌ File │ Edit │ Add │ View │ Help ─────────────────────────────────────────────────────────────┐
│ ┌──────────────────────────┐ ┌────────────────────────────────────────┐ ┌───────────────────┐ │
│ │ [?]      [▶]      [▤]   │ │ [{ }]     [📖]     [◇]       [⌨]       │ │ [🔍 Search help ] │ │
│ │ Concepts Tutorial Exam-  │ │ Language  Guide ▾  Libraries Mouse and │ │                   │ │
│ │                   ples ▾ │ │                              keyboard  │ │                   │ │
│ │          Learn           │ │               Reference                │ │      Search       │ │
│ └──────────────────────────┘ └────────────────────────────────────────┘ └───────────────────┘ │
│ ┌───────────────────────────────────────────────┐                                             │
│ │ [✦]        [🐞]          [💬]         [ⓘ]     │                                             │
│ │ What's new Report a bug  Give feedback About  │                                             │
│ │                 DiaDraw                       │                                             │
│ └───────────────────────────────────────────────┘                                             │
└───────────────────────────────────────────────────────────────────────────────────────────────┘
```

(The groups sit in one row; the drawing wraps only to fit this page. On narrow windows each group
folds into one button, as every ribbon group does.)

- **Learn**
  - **Concepts** opens _DiaDraw in nine ideas_: the nine cards (element, kind and library,
    nesting and ids, relationship, port, compartments, view, style and theme, notes and
    decorations), each with its picture, its few lines of text and one sentence. An **Open as
    diagram** button opens the cards' `.draw` file itself, which is the best demonstration that
    every picture is drawn from text.
  - **Tutorial** opens the tutorial (see below).
  - **Examples ▾** stays as it is.
- **Reference**
  - **Language** opens the DSL reference at its contents.
  - **Guide ▾** lists the guide's chapters by topic (drawing on the canvas, layout, styles,
    integrations) and opens the one picked.
  - **Libraries** lists each library and its kinds, each kind drawn, with the line to write it
    (`order = uml:class "Order"`) and its facts and compartments. It is generated from the
    manifests, so it is never out of date.
  - **Mouse and keyboard** is today's Help dialog, under the name that says what it is.
- **Search**: one field that searches every Help page (titles, headings and text) and, for a
  word of the language, jumps to where the reference defines it.
- **DiaDraw**: **What's new** (this version's release notes), **Report a bug**, **Give
  feedback** and **About**, as now.

### Where Help opens

Help opens in a **Help pane** docked at the right of the canvas, where the properties panel is,
and not in a dialog: a person reading about `pin` wants to try it on the canvas beside the page.
The pane has back and forward, a home page, the search field, and a button that pops it into its
own window (desktop) or a new tab (web). It remembers the last page and its width.

The home page has three cards, one per kind of reader:

```
  New here?                    Learn by doing               Look it up
  DiaDraw in nine ideas        Tutorial: 6 steps, ~15 min   Language · Guide · Libraries
  [ the infographic thumb ]    [ step 1 thumbnail ]         Mouse and keyboard · Search
```

Every DiaDraw code block in a Help page that is a whole document gets **Open in DiaDraw**, which
opens it as a new untitled document, as File › Examples does; one that is a fragment gets
**Copy**. The build decides which is which by checking each block with the core (as
`site/scripts/render-tutorial.mjs` checks the tutorial), so the label never lies.

### The tutorial

The website's six steps become the in-app tutorial. Its pane shows one step at a time: the step's
text, **Open this step** (the step's document, as a new untitled document), and Back and Next.
Each step ends with a small **Try it** task the reader does on the canvas or in the text ("drag
the database below the API", "give the web app a classifier").

In the first version the tasks are text only. A later version can check them, because each is a
fact about the model the core can already answer (an element exists, a `pin` names two elements,
a classifier is set), and mark the step done. Checking is a separate piece of work, and is not needed for the tutorial to be useful.

The tutorial's documents move from `site/src/tutorial/` to `corpus/tutorial/`, so the host
library compiles them in as it compiles the examples, and the website reads them from there.

### Contextual help

- **F1** (**⌘?** on a Mac) opens Help. With the cursor on a word of the
  language in the text (`pin`, `layout`, `notation`, a style key) they open the reference at
  that word; elsewhere they open the Help home page. **Mouse and keyboard** gets its own
  shortcut (open question 4).
- A diagnostic in the text pane gets a **Learn more** link to the reference section about it.
  This needs each diagnostic to name its section, which the core does not do today (diagnostics
  are messages with spans, `docs/dsl/diagnostics.md`); adding a stable code or anchor to each
  diagnostic is a change to the DSL's diagnostics and gets a DSL review.
- Hover in the text pane (the core's `lsp::hover`, already used by VS Code) is a natural
  neighbour of this work, but a feature of the text pane, not of Help. It is listed here only
  because its **Read more** would open the same Help pages.

## How the pages are shown

Help is a bundle of static HTML pages, built once:

| Platform        | Viewer                                                     | Cost |
| --------------- | ---------------------------------------------------------- | ---- |
| Web             | the pages under `app/help/`, in the Help pane's `<iframe>` | none |
| Desktop (Tauri) | the same pages, bundled with the web build                 | none |

The pages only display, and their links are caught by the app: a link to another Help page
navigates in the pane, an **Open in DiaDraw** link (`diadraw-help:open?example=…`) opens the
document in the app, and a link to the web opens the system browser. The pages run no script of
their own beyond the search, and load nothing from the network.

This is the recommended option because it renders the reference's tables, code and pictures the
same way everywhere. The alternatives were:

- **Open the website.** Cheapest, but not offline and not for the running version. It stays as
  the fallback for a build without the bundle, and as **DiaDraw Website**.
- **Open the bundle in the system browser** (`file://…/help/index.html`). Offline, no new
  dependency, but Help leaves the app and **Open in DiaDraw** needs a URL scheme each OS must
  register.

## Building the bundle

A new script, `tools/gen/help.mjs`, builds `help/` from:

- `docs/dsl/*.md`, `docs/guide/*.md`, `docs/libraries.md`, and their translations under
  `docs/i18n/<lang>/` (a page not yet translated falls back to English);
- the concepts file (moved into the repository as `docs/concepts.draw`) and the tutorial (its text
  moved from the website's MDX into `docs/tutorial.md`, with the steps in `corpus/tutorial/`, so
  the website and the apps read the same files);
- the library manifests, for the Libraries pages;
- `host/data/canvas-help.txt`, for a Mouse and keyboard page per platform;
- the release notes of this version (open question 6).

It renders Markdown with `markdown-it`, draws pictures and the concepts cards with the core
(through `@diadraw/wasm`, as the website does), rewrites links between docs to links between
pages and links to source files to GitHub, checks every DiaDraw block, and writes a small search
index (`search.json`, a list of headings and their text, searched in the page with no library).
The pages get one stylesheet, light and dark, that follows the app's appearance.

The bundle is built by `npm run build:help`, and the release workflow builds it once and puts it
into the web build, which the desktop app's packages carry.

A guess at its size: the English pages with their SVGs are under 2 MB; five languages under 6 MB
before compression.

## Phases

Each phase is one pull request per platform group, and each is useful on its own.

1. **Content and the bundle.** `tools/gen/help.mjs`, the concepts file and the tutorial moved into
   the repository, the website reading the tutorial from its new place. The web Help tab gets the
   new buttons and the Help pane.
2. **Help offline in the desktop app.** The bundle in each package, F1/⌘?, and **Open in
   DiaDraw**.
3. **Search and context.** The search field, and F1 on a word in the text.
4. **A tutorial that checks.** The Try it tasks marked done, and a first-run offer of the
   tutorial (open question 5).
5. **Learn more on diagnostics**, after the DSL review of diagnostic codes.

## Open questions for the owner

1. **Pane or window?** The proposal docks Help at the right of the canvas, beside or in place of
   the properties panel, so a reader can try things while reading. Is a docked pane right on
   every platform, or would you rather have a separate Help window in the desktop app?
2. **WebKitGTK on Linux.** _Answered: no WebKit dependency._ Moot since the GTK app is retired:
   the desktop app on Linux already runs in WebKitGTK.
3. **Which language?** The apps are English only, but the docs are also in Polish, Ukrainian,
   French and German. Should Help follow the system's language (falling back to English page by
   page), stay English like the rest of the app, or have its own picker in the Help pane?
4. **Shortcuts.** F1 and ⌘? open the mouse and keyboard list today. The proposal gives them to
   Help as a whole and gives Mouse and keyboard its own shortcut (Shift+F1, and ⌥⌘? on macOS;
   Ctrl+/ and ⌘/ are taken by the text editor's comment toggle). Is that change worth it, given
   people may already know F1?
5. **First run.** _Answered by [the onboarding design](onboarding.md): a first visit gets one
   offer of the tour in a bar along the bottom, and nothing opens on its own._ Should a person's
   first start of an app open the Help home page (or offer the tutorial in one line in the status
   bar), or should Help never open on its own?
6. **What's new.** There is no changelog in the repository; release notes live on GitHub
   Releases. Should the release workflow write `docs/releases/<version>.md` that Help can carry,
   or should What's new simply link to the release page (online only)?
7. **Concepts as the infographic or as pages?** The proposal shows the nine cards as one page
   drawn from `concepts.draw`. Alternatively each card becomes a short page of its own with more
   text and a link into the reference. Which reads better to you?
8. **The cheat sheet.** The plugin's DSL cheat sheet is a good one-page summary for people too.
   Should Help show it as a **Quick reference** next to the full Language reference, which would
   make it a page people read and so worth keeping in sync with every DSL change, not only in
   translation pull requests?
9. **Libraries reference.** A page per library listing every kind is large for aws (761 kinds)
   and gcp. Should those pages list kinds by category, with search, or stop at the categories and
   point to the Add tab's gallery?
