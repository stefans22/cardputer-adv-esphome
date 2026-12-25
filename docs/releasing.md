# Releasing

Releases are created automatically by [semantic-release](https://semantic-release.gitbook.io/) in the GitHub Actions
workflow `.github/workflows/release.yml` on every push to `main`. It reads the commit messages since the last tag,
decides the next version, writes it to the integration's `manifest.json`, commits that to `main` and creates the tag
`vX.Y.Z` and a GitHub release with generated notes. Nothing is published to npm.

## Commit messages

Commits follow [Conventional Commits](https://www.conventionalcommits.org/):

| Commit | Release |
|---|---|
| `fix: ...` | patch, e.g. 1.0.0 → 1.0.1 |
| `feat: ...` | minor, e.g. 1.0.1 → 1.1.0 |
| `feat!: ...` or a `BREAKING CHANGE:` footer | major, e.g. 1.1.0 → 2.0.0 |
| `docs:`, `refactor:`, `test:`, `ci:`, `chore:` | no release |

A scope is optional, e.g. `feat(search): ...`. Breaking changes for this project are anything that makes users edit
their `cardputer-remote.yaml` or set up the integration again, and a new protocol number (ADR 0012). The first release is `v1.0.0`.

## Making a release

1. Run `./scripts/check.sh --compile` and test on the device.
   To test an unreleased branch, push it and put its name after the `@` in the device's `cardputer-remote.yaml`.
   ESPHome caches a branch for a day; "Clean all" in the Device Builder fetches it again.
2. Push to `main`. The workflow decides whether a release is due; check the Actions tab and the Releases page.
3. Run `git pull` afterwards: the release has added a commit to `main`.

HACS offers the GitHub release as an update of the integration. Home Assistant shows the `version` from
`manifest.json`; never change it by hand. A ZIP asset with the version filled in (`zip_release` in HACS) would avoid the
commit, but then HACS could no longer install branches.

To test an unreleased branch of the integration, push it, call the action `update.install` for its HACS update entity
with the branch name as `version` and restart Home Assistant.

Users update the firmware by changing the version in their `cardputer-remote.yaml`; see
[setup.md](setup.md#5-updating).
