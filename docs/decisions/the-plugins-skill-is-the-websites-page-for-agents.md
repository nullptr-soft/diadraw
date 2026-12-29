# The plugin's skill is the website's page for agents

- **The website publishes the plugin's skill as the pages an AI agent starts from**: its
  instructions at `agents/`, its DSL cheat sheet at `agents/dsl/` and its diagram patterns at
  `agents/patterns/`. `llms.txt` names them first. An agent that has only the website then
  learns the same loop of write, check, render, look and fix as one that installed the plugin,
  and reads the language on one page of 21 KB, a tenth of the size of the reference's chapters.
- **The skill's files are the one source.** `site/scripts/sync-docs.mjs` copies
  `plugins/diadraw/skills/diadraw/` as it copies `docs/`, so the website and the plugin cannot
  say different things. A second, website-only text for agents would drift from the skill, as
  the cheat sheet once drifted 53 language changes behind the reference.
- **The pages stay in English in every language.** Their reader is an agent, and the cheat sheet
  follows the English reference by the translations' own rule (`docs/i18n/synced.json`).
- **Every example in them is checked by the core.** A `diadraw` block in the skill's files is a
  whole document, and the Pages build stops when one gets a diagnostic or does not draw
  (`site/scripts/check-examples.mjs`). A syntax template goes in a `text` block. An agent copies
  what it reads, so an example the engine rejects teaches every agent the mistake.
- **The instructions say how to make a link that opens a diagram in the web app.** The link
  holds the document's text (raw DEFLATE, base64url, after `app/#v1:`), so an agent can show a
  person a diagram with nothing installed, and an agent with no tools still has a way to deliver.
