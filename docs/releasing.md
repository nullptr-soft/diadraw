# Releasing DiaDraw

DiaDraw's apps are published as GitHub Releases of the public repository,
[nullptr-soft/diadraw](https://github.com/nullptr-soft/diadraw/releases). Development happens in
the private repository; the public one receives its `main` through `tools/sync-public.mjs`, and the
release is built there by `.github/workflows/release.yml`.

## A release, step by step

1. **Bump the version** on a branch of the private repository and merge it into `main`:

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
   `VERSION` differs from the checkout's (the sync is not merged yet), when the GTK app's AppStream
   metadata has no release for the version, or when the tag already exists.

4. **Wait for the Release workflow** (Actions › Release on the public repository). It checks that
   the tag matches `VERSION`, then builds, tests and packages each platform and puts everything on a
   **draft** release with `SHA256SUMS` and notes generated from the merged pull requests.

5. **Review and publish the draft** on the Releases page. Nothing is public until then.

The draft waits for the macOS, Linux, Windows and web packages; a failed Flatpak build only leaves
the Flatpak out, with a warning on the run. A failed job can be re-run from the workflow run; the release job then uploads the packages again
to the same draft. To try the builds without releasing, run the workflow by hand (Actions ›
Release › Run workflow): it builds the packages as workflow artifacts and makes no release.

## What a release holds

| Platform | Files                                               | What it is                                                      |
| -------- | --------------------------------------------------- | --------------------------------------------------------------- |
| macOS    | `DiaDraw-X.Y.Z-macos-universal.dmg`                 | the AppKit app for Apple silicon and Intel, macOS 13.3 or later |
| Linux    | `DiaDraw-X.Y.Z-linux-x86_64.tar.gz`, `.deb`, `.rpm` | the gtkmm app and the CLI, built on Ubuntu 24.04                |
| Linux    | `DiaDraw-X.Y.Z-linux-x86_64.flatpak`                | the gtkmm app on the GNOME 51 runtime, for any distribution     |
| Windows  | `DiaDraw-X.Y.Z-windows-x64.zip`                     | the WinUI app and the CLI, portable                             |
| Windows  | `DiaDraw-X.Y.Z-windows-x64.msix`                    | the installer package, when a signing certificate is set up     |
| Web      | `DiaDraw-X.Y.Z-web.zip`                             | the web app as static files, to serve from any web server       |

The web app is also live on the project's GitHub Pages site, which deploys on every push to the
public `main` (`.github/workflows/pages.yml`), independently of releases.

## Signing

Signing is optional, so a release works before the certificates are set up. The secrets go into
an environment named `release` on the public repository (Settings › Environments), which only tag
runs use; adding a required reviewer there makes every release wait for approval before the
signing jobs see the secrets.

**macOS.** Without a certificate the app is signed ad hoc, and Gatekeeper asks the user to allow it
in System Settings › Privacy & Security. With these secrets the app is signed with the Developer ID
and the hardened runtime, and the disk image is signed, notarized and stapled:

| Secret                       | Value                                                                           |
| ---------------------------- | ------------------------------------------------------------------------------- |
| `MACOS_CERTIFICATE_P12`      | `base64 -i cert.p12` of the "Developer ID Application" certificate with its key |
| `MACOS_CERTIFICATE_PASSWORD` | the .p12's password                                                             |
| `MACOS_SIGNING_IDENTITY`     | the identity's name, `Developer ID Application: Name (TEAMID)`                  |
| `APPSTORE_API_KEY_P8`        | `base64 -i AuthKey_XXXX.p8` of an App Store Connect API key (Developer role)    |
| `APPSTORE_API_KEY_ID`        | the key's id                                                                    |
| `APPSTORE_API_ISSUER_ID`     | the issuer id shown above the keys list                                         |

**Windows.** Windows installs only signed MSIX packages, so without a certificate the release has
the portable ZIP only. With one, the workflow runs `src/apps/winui/msix/pack.ps1` and signs the
package:

| Name                           | Kind     | Value                                                                            |
| ------------------------------ | -------- | -------------------------------------------------------------------------------- |
| `WINDOWS_CERTIFICATE_PFX`      | secret   | base64 of the code-signing certificate (.pfx)                                    |
| `WINDOWS_CERTIFICATE_PASSWORD` | secret   | its password                                                                     |
| `DIADRAW_MSIX_PUBLISHER`       | variable | the certificate's subject, e.g. `CN=…`, which the package's publisher must match |

**Linux.** The packages are not signed; `SHA256SUMS` lists their checksums.
