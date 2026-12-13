# Releases are built in the public repository

The apps are released as GitHub Releases of the public repository (nullptr-soft/diadraw), and the
workflow that builds them (`.github/workflows/release.yml`) runs there, started by a `vX.Y.Z` tag
that `npm run release:tag` pushes after the sync pull request is merged.

Why there rather than in the private repository or on the owner's Mac:

- The release's tag and its source then name the same public commit, so anyone can see what a
  release was built from.
- Actions minutes are free for public repositories, and the build needs macOS and Windows runners.
- No machine of the owner's has to be awake and set up for a release; the signing certificates are
  environment secrets of the public repository instead of keychain items.

The release is a draft until the owner publishes it, so a broken build or a wrong package never
reaches users by itself. Signing is optional: without certificates the macOS app is signed ad hoc and
there is no MSIX, so releases are not blocked on them (see [docs/releasing.md](../releasing.md)).

Revisit if the signing keys must not leave the owner's machines: the workflow would then leave the
macOS disk image unsigned and a local script would sign, notarize and upload it, as the release
tooling of the owner's other projects does.
