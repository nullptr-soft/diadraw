# Working on DiaDraw with Claude

Read [README.md](README.md) for the repository map and [src/README.md](src/README.md) for the
C++ core and its build. Design decisions are in [docs/decisions/](docs/decisions/README.md), and the
DSL's principles in [docs/dsl-principles.md](docs/dsl-principles.md).

## Workflow

- Claude works in cloud sessions on a fresh clone of `github.com/mykulyak/diadraw`, not in the
  checkout on the owner's Mac.
- Start every change from the latest `main` on its own branch named `claude/<short-topic>`, for
  example `claude/reconnect-edge`. One branch and one pull request per piece of work.
- Push the branch and open a pull request against `main`. Keep it small enough to review; split
  unrelated changes. Do not push to `main` directly and do not rewrite history on someone else's
  branch.
- Write commit messages as one imperative summary line (like the existing history, e.g.
  "Reconnect an edge to another element from the canvas"), a blank line, then the why.
- The pull request description says what changed, why, and how it was tested: which commands
  ran and passed, and what could not be run in the cloud (see below).
- The owner merges. After a merge, start the next change from the new `main`.

## Platform parity

A feature is done when it works in the web app and in the desktop app, the web app in Tauri
(`src/apps/desktop`), on macOS, Linux and Windows, unless the owner says otherwise for that
feature. The native macOS, GTK and WinUI apps are gone
([the decision](docs/decisions/the-desktop-app-is-the-web-app-in-tauri.md)).

## Gestures and layout hints

A GUI operation must never leave a layout hint that can't be honoured
([the decision](docs/decisions/a-gesture-leaves-no-hint-unmet.md)):

- If the hints can all hold together, the layout must honour them all.
- If the edit contradicts an older hint, the same edit updates or removes that hint, and one undo
  restores both.
- Changing a view's layout is exempt: hints the new layout doesn't use stay in the text.

## Translations and the plugin's cheat sheet

A pull request that changes the docs changes only the English pages (`docs/`). It does not
touch the translations under `docs/i18n/` or the plugin's DSL cheat sheet
(`plugins/diadraw/skills/diadraw/references/dsl.md`): editing them in every feature pull request
turned one conflict into five. A separate translation pull request brings them up to date:
`node tools/i18n-status.mjs` lists the English commits each one is behind, and after
translating, `node tools/i18n-status.mjs --write` records the commit they now follow in
`docs/i18n/synced.json`. Until then the website shows the previous translation.

## Syncing with the public repository

`/sync-with-public` ([the command](.claude/commands/sync-with-public.md)) bumps the patch version,
opens the sync pull request on `nullptr-soft/diadraw`, waits for its CI and fixes what fails, in as
many rounds as it takes, until every check is green. Each round of fixes bumps the version again.
`/sync-with-public <N>` continues an open one. Run it only when the owner asks. Every fix goes into
this repository first, and only `tools/sync-public.mjs` moves it to the public one. It needs `gh`
signed in to an account that can push there.

## Reviewing C++ changes

Two review commands live in [.claude/commands/](.claude/commands/), each run by its own reviewer
agent from [.claude/agents/](.claude/agents/):

| Command                     | Agent               | Reviews                                                                                               |
| --------------------------- | ------------------- | ----------------------------------------------------------------------------------------------------- |
| `/cpp-review [target]`      | `cpp-reviewer`      | correctness, RAII, UB, modern C++20, hostile input, AI blind spots and this repository's conventions  |
| `/cpp-perf-review [target]` | `cpp-perf-reviewer` | complexity, allocations, copies, hot paths, build cost and binary size, and evidence for speed claims |

The target is a branch, file, directory, commit range or pull request; without one they review
the uncommitted diff, or the branch's commits since `main`. Each returns blockers, warnings,
nitpicks and positives, with `file:line` for every finding.

The rule for every change to C++ code (the core under `src/`, the CLI, the
bindings under `bindings/`):

- The agent that wrote the change never reviews it. When the change is done, a separate, fresh
  agent (the `cpp-reviewer` subagent, or another session) runs `/cpp-review` on it.
- Run `/cpp-perf-review` the same way, with `cpp-perf-reviewer`, when the change touches a hot
  path (DSL parsing and patching, `resolve_view`, layout, rendering, canvas hit-testing, importers)
  or claims to be faster.
- The author fixes every blocker and warning, or says in the pull request why one does not
  apply, and asks for another round (`round 2 since <commit>; earlier findings: …`) when the
  fixes were not trivial. Only then is the pull request ready for the owner's review.
- The pull request description lists the review rounds and what was fixed.

## Reviewing TypeScript and JavaScript changes

Every change to TypeScript or JavaScript code (the web app, which is also the desktop app's front
end, the VS Code extension, the Confluence app, the end-to-end runner, the packages under `src/`,
the Node.js binding, the website and the scripts) gets an independent review, by the same rule as
C++:

- When the change is done, a fresh `ts-reviewer` agent runs
  [`/ts-review`](.claude/commands/ts-review.md) on it. The agent that wrote the change never
  reviews it. The targets are those of `/cpp-review`.
- The author fixes every blocker and warning, or says in the pull request why one does not apply,
  and asks for another round when the fixes were not trivial. Only then is the pull request ready
  for the owner's review.
- The pull request description lists the TypeScript review rounds and what was fixed, beside the
  C++ and DSL ones. A change that touches several of these gets each review.

## Reviewing changes to the DSL

The language is designed by the principles in [docs/dsl-principles.md](docs/dsl-principles.md).
Every change to it (the grammar, the parser, the lowering and its diagnostics, the printer and the
patcher, completions, editor grammars, what importers write, style keys, kinds and themes, and
`docs/dsl/`) gets an independent review against them:

- When the change is done, a fresh `dsl-reviewer` agent runs `/dsl-review` on it, as the C++
  reviewers do. The agent that wrote the change never reviews it.
- A change that goes against a firm rule (principles 1 to 5, and 9 from version 1.0.0) is a
  blocker unless the owner confirmed that exception for this change, and the pull request says
  so. Fix every blocker and warning, or say in the pull request why one does not apply.
- The pull request description lists the DSL review rounds beside the C++ ones.

## Formatting C++

Before committing a change to C++, run `npm run format:cpp` with the pinned
clang-format (`pipx install clang-format==$(cat .clang-format-version)`). It formats only the
lines changed since `origin/main`, so a pull request does not reformat code it does not touch;
`npm run lint:cpp` checks them, as CI does.

## Formatting TypeScript, JavaScript and the web files

Before committing a change to JavaScript, TypeScript, JSON, CSS or HTML, run `npm run format`.
Biome formats and lints them ([biome.json](biome.json)), and `tools/spacing.mjs` keeps blank
lines consistent; Prettier still formats Markdown and YAML. `npm run check` checks all of it, as
CI does. The README's Development section lists the rules.

## Building and testing in the cloud

The cloud container has CMake, Ninja, a C++20 compiler and Node 22. From the repository root:

```bash
cmake --workflow --preset core     # core, CLI and tests with ASan/UBSan
npm ci && npm run check && npm run typecheck && npm test
```

The C++ build downloads its pinned dependencies (miniz, lunasvg, googletest) from github.com, so
the session's cloud environment must allow `github.com` and `codeload.github.com`. The WASM
preset needs emsdk, and the web build needs the WASM module.

These need the owner's machines and cannot run in the cloud: the desktop app on macOS and
Windows, and anything that needs a signed-in account. Say in the pull request which of these the
change touches so they get checked locally before merging.
