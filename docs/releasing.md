# Releasing

Releases are created automatically by [semantic-release](https://semantic-release.gitbook.io/) in the GitHub Actions
workflow `.github/workflows/release.yml` on every push to `main` or `beta`. It reads the commit messages since
the last tag, decides the next version, writes it to the integration's `manifest.json`, commits that to the branch and creates the tag
`vX.Y.Z` and a GitHub release with generated notes. Nothing is published to npm.

Before that, the workflow builds the firmware with the latest ESPHome; if this fails, there is no release. Together with
the local check, which uses the version from `flake.lock`, that covers an older and the current ESPHome.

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

The Marketplace (HACS before Home Assistant 2026.11) offers the GitHub release as an update of the integration. Home
Assistant shows the `version` from `manifest.json`; never change it by hand. A ZIP asset with the version filled in
(`zip_release` in `hacs.json`) would avoid the commit, but then branches could no longer be installed.

## Prereleases

A push to `beta` creates a prerelease like `v2.2.0-beta.1`, which only users with the "Pre-release" switch get offered.

1. Merge `main` into `beta`, then the branches to test, and push `beta`. Run `git pull` afterwards.
2. After the test run `git switch main && git pull && git merge --no-ff beta` and push. That makes the normal release
   (`v2.2.0`). Without `--no-ff` the last commit could be the `[skip ci]` commit of the prerelease, and no release starts.

A single branch can be tested without a release: push it and call the action `update.install` for the update entity of the
integration with the branch name as `version`.

Users update the firmware by changing the version in their `cardputer-remote.yaml`; see
[setup.md](setup.md#5-updating).
