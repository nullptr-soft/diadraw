# Releasing DiaDraw

DiaDraw's apps are published as GitHub Releases of the public repository,
[nullptr-soft/diadraw](https://github.com/nullptr-soft/diadraw/releases). Development happens in
the private repository; the public one receives its `main` through `tools/sync-public.mjs`, and the
release is built there by `.github/workflows/release.yml`.

## A release, step by step

1. **Bump the version** on a branch of the private repository and merge it into `main`. In the same
   change, bring [What is new](guide/releases.md) up to date: **After X.Y.Z** becomes the new
   version wherever the page says it, with the date under its heading:

   ```bash
   npm run version:bump -- patch   # or minor, major, X.Y.Z
   ```

2. **Sync to the public repository** and merge the pull request it opens there:

   ```bash
   node tools/sync-public.mjs --pr main main
   ```

   If private `main` moves on while that pull request is still open (a late fix, say), bring the
   pull request up to date instead of opening another one. `--update` takes its number or URL:

   ```bash
   node tools/sync-public.mjs -n --update 19 main   # preview: the changes and the new commit
   node tools/sync-public.mjs --update 19 main      # apply
   ```

   It adds one commit with the private changes since the pull request was last synced on top of
   its branch, pushes it without forcing (reviews and comments stay), and rewrites the pull
   request's title and description to list every private commit since the last sync. The public
   branch defaults to the pull request's base, so `main` at the end can be left out. If someone
   pushed to the pull request's branch since it was fetched, the push fails; run it again.

3. **Tag the release**, from an up-to-date private `main`:

   ```bash
   npm run release:tag -- --dry-run   # check first
   npm run release:tag
   ```

   This pushes `vX.Y.Z` to the public repository at its `main`. It refuses when the public
   `VERSION` differs from the checkout's (the sync is not merged yet), or when the tag already
   exists.

4. **Wait for the Release workflow** (Actions › Release on the public repository). It checks that
   the tag matches `VERSION`, then builds, tests and packages each platform and puts everything on a
   **draft** release with `SHA256SUMS` and notes generated from the merged pull requests.

5. **Review and publish the draft** on the Releases page. Nothing is public until then.

The draft waits for every package. A failed job can be re-run from the workflow run; the release
job then uploads the packages again to the same draft. To try the builds without releasing, run
the workflow by hand (Actions › Release › Run workflow): it builds the packages as workflow
artifacts and makes no release.

## What a release holds

The desktop app is the web app in Tauri (`src/apps/desktop`). The native macOS, GTK and WinUI apps
are retired ([the decision](decisions/the-desktop-app-is-the-web-app-in-tauri.md)) and are no
longer released.

| Platform | Files                                                 | What it is                                                        |
| -------- | ----------------------------------------------------- | ----------------------------------------------------------------- |
| macOS    | `DiaDraw-X.Y.Z-macos-universal.dmg`                   | the desktop app for Apple silicon and Intel                       |
| macOS    | `diadraw-X.Y.Z-cli-macos-universal.zip`               | the CLI                                                           |
| Linux    | `DiaDraw-X.Y.Z-linux-x86_64.deb`, `.rpm`, `.AppImage` | the desktop app; the AppImage runs on any distribution            |
| Linux    | `diadraw-X.Y.Z-cli-linux-x86_64.tar.gz`               | the CLI, built on Ubuntu 24.04                                    |
| Windows  | `DiaDraw-X.Y.Z-windows-x64-setup.exe`, `.msi`         | the desktop app's installers (per user, and per machine with MSI) |
| Windows  | `diadraw-X.Y.Z-cli-windows-x64.zip`                   | the CLI                                                           |
| Web      | `DiaDraw-X.Y.Z-web.zip`                               | the web app as static files, to serve from any web server         |

The web app is also live on the project's GitHub Pages site, which deploys on every push to the
public `main` (`.github/workflows/pages.yml`), independently of releases.

## Signing

Signing is optional, so a release works before the certificates are set up. The secrets go into
an environment named `release` on the public repository (Settings › Environments), which only tag
runs use; adding a required reviewer there makes every release wait for approval before the
signing jobs see the secrets.

**macOS.** Without a certificate the app is signed ad hoc, and Gatekeeper asks the user to allow it
in System Settings › Privacy & Security. With these secrets Tauri signs the app with the Developer
ID and notarizes it, the workflow signs, notarizes and staples the disk image, and the CLI is
signed and notarized too:

| Secret                       | Value                                                                           |
| ---------------------------- | ------------------------------------------------------------------------------- |
| `MACOS_CERTIFICATE_P12`      | `base64 -i cert.p12` of the "Developer ID Application" certificate with its key |
| `MACOS_CERTIFICATE_PASSWORD` | the .p12's password                                                             |
| `MACOS_SIGNING_IDENTITY`     | the identity's name, `Developer ID Application: Name (TEAMID)`                  |
| `APPSTORE_API_KEY_P8`        | `base64 -i AuthKey_XXXX.p8` of an App Store Connect API key (Developer role)    |
| `APPSTORE_API_KEY_ID`        | the key's id                                                                    |
| `APPSTORE_API_ISSUER_ID`     | the issuer id shown above the keys list                                         |

**Windows.** Without a certificate the installers are unsigned and SmartScreen warns before running
them. With one, Tauri signs the app and both installers:

| Secret                         | Value                                         |
| ------------------------------ | --------------------------------------------- |
| `WINDOWS_CERTIFICATE_PFX`      | base64 of the code-signing certificate (.pfx) |
| `WINDOWS_CERTIFICATE_PASSWORD` | its password                                  |

**Linux.** The packages are not signed; `SHA256SUMS` lists their checksums.

## Cloud sign-in

The desktop app signs in to Google Drive and OneDrive with the Desktop app client and the Microsoft
app of [their setup](cloud-storage-setup.md). Without these the release has no cloud sign-in:

| Name                                   | Kind     | Value                                       |
| -------------------------------------- | -------- | ------------------------------------------- |
| `DIADRAW_DESKTOP_GOOGLE_CLIENT_ID`     | variable | the Google Desktop app client's id          |
| `DIADRAW_DESKTOP_GOOGLE_CLIENT_SECRET` | secret   | its secret                                  |
| `DIADRAW_DESKTOP_ONEDRIVE_CLIENT_ID`   | variable | the Microsoft app's application (client) id |
