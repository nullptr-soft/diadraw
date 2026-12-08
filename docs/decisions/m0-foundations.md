# M0 · Foundations

- **npm workspaces.** `package.json` lists `packages/*` and `src/apps/*`; internal dependencies are
  `"*"`, which npm links to the workspace. (pnpm 12 until November 2026; npm needs no extra
  tool and runs the one dependency build script, `esbuild` for Vite, without an allow-list.)
- **Packages build to `dist/` with `tsc`; dependents use the built output.** Turborepo orders the
  builds. Simpler than TS project references or source-pointing export conditions; revisit if
  watch-mode across packages becomes painful.
- **Every package was `private` and `UNLICENSED` at first.** DiaDraw's own code is now under the
  MIT License (`LICENSE`); the packages stay `private` until they are published. Third-party code
  and assets keep their licences, listed in `docs/credits.md`, which `tools/gen/credits.mjs`
  generates from `tools/credits/components.json` and the npm lockfiles, so the website's Credits
  page and the apps' About dialogs (which read `src/host/data/credits.tsv`) come from one source.
