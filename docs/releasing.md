# Releasing

Releases are created automatically by [semantic-release](https://semantic-release.gitbook.io/) in the GitHub Actions
workflow `.github/workflows/release.yml` on every push to `main`. It reads the commit messages since the last tag,
decides the next version, creates the tag `vX.Y.Z` and a GitHub release with generated notes. Nothing is published to
npm and no files are committed back.

## Commit messages

Commits follow [Conventional Commits](https://www.conventionalcommits.org/):

| Commit | Release |
|---|---|
| `fix: ...` | patch, e.g. 1.0.0 → 1.0.1 |
| `feat: ...` | minor, e.g. 1.0.1 → 1.1.0 |
| `feat!: ...` or a `BREAKING CHANGE:` footer | major, e.g. 1.1.0 → 2.0.0 |
| `docs:`, `refactor:`, `test:`, `ci:`, `chore:` | no release |

A scope is optional, e.g. `feat(search): ...`. Breaking changes for this project are anything that makes users edit
their `cardputer-remote.yaml`, the Home Assistant package or labels. The first release is `v1.0.0`.

## Making a release

1. Run `./scripts/check.sh --compile` and test on the device.
   To test an unreleased branch, push it and put its name after the `@` in the device's `cardputer-remote.yaml`.
   ESPHome caches a branch for a day; "Clean all" in the Device Builder fetches it again.
2. Push to `main`. The workflow decides whether a release is due; check the Actions tab and the Releases page.

Users update by changing the version in their `cardputer-remote.yaml` (and copying the Home Assistant files, if the
release notes say so); see [setup.md](setup.md#5-updating).
