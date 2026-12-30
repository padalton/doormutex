# Releasing

Software releases come from a tag `vX.Y.Z` on `main`. Everything else is automatic except the upload to the KDE Store. (The hardware is not released this way; the tag `pcb-v1.0-ordered` marks the board files as they went to JLCPCB.)

## Cut a release

```bash
git switch main && git pull
git tag -a v0.1.0 -m "doormutex 0.1.0"
git push origin v0.1.0
```

A tag with a suffix (`v0.2.0-rc1`) becomes a *pre-release* and is not pushed to the AUR.

**Release notes.** GoReleaser writes the list of changes, grouped by part of the project, without merges, docs and CI ([`.goreleaser.yaml`](.goreleaser.yaml)). Once the release is there, put a few sentences on top that say what is new for someone who uses it, and name every vulnerability the release fixes: `gh release edit vX.Y.Z --notes-file notes.md`, or the release's edit page.

## What CI does

| Workflow | Result |
|---|---|
| [`release.yml`](.github/workflows/release.yml) → GoReleaser ([`.goreleaser.yaml`](.goreleaser.yaml)) | GitHub release with changelog and:<br>• `doormutex-hub_X.Y.Z_linux_{amd64,arm64}.tar.gz` – binary, example config, compose file, licences<br>• `doormutex-companion_X.Y.Z_linux_{amd64,arm64}.tar.gz` – binary, example config, user units for `~/.local/bin` and `/usr/bin`, the widget, licences<br>• `doormutex-companion_X.Y.Z_linux_{amd64,arm64}.{deb,rpm,pkg.tar.zst}`<br>• `doormutex-companion-ui_X.Y.Z_linux_{amd64,arm64}.{deb,rpm,pkg.tar.zst,AppImage}` – the companion's window with Electron ([`packaging/window.sh`](packaging/window.sh))<br>• `doormutex-X.Y.Z.plasmoid` – the widget with the version in `metadata.json`<br>• `doormutex-X.Y.Z.streamDeckPlugin` – the Stream Deck plugin for OpenDeck and Elgato's app<br>• `doormutex-firmware-{pcb-v1,devkit}.bin` – the light's firmware per board, the app alone: what `ota` on the light downloads (no version in the name, so `releases/latest/download/…` always points at the newest)<br>• `doormutex-firmware-{pcb-v1,devkit}-merged.bin` – the same with bootloader and partition table, for a first flash at offset 0 with `esptool`<br>• `doormutex-firmware-{pcb-v1,devkit}-boot.bin` and `doormutex-firmware-otadata.bin` – bootloader with partition table, and blank OTA data: with the app, the three parts the web flasher on doormutex.org writes, so a light keeps its settings (ESP-IDF in Docker, [`packaging/firmware.sh`](packaging/firmware.sh))<br>• `checksums.txt` + `checksums.txt.sigstore.json` (keyless signature) |
| `release.yml` → AUR job | updates [`doormutex-companion-bin`](packaging/aur/) on the AUR – only if the repository secret `AUR_SSH_PRIVATE_KEY` exists, otherwise skipped with a notice. The secret is not set yet, so the package is not on the AUR: the AUR's registration of new accounts is paused (as of 2026-12-03) |
| [`image.yml`](.github/workflows/image.yml) | container image `ghcr.io/padalton/doormutex-hub:X.Y.Z`, `:X.Y`, `:latest` |

CI tests the GoReleaser configuration on every pull request with a snapshot build (*Release · snapshot*). Locally:

```bash
go run github.com/goreleaser/goreleaser/v2@latest release --snapshot --clean --skip=publish,sign
ls dist build
```

## Electron in the companion's window

The window ships a browser engine, so before a release bring it to the newest [stable version](https://releases.electronjs.org/): replace the version and both checksums in [`packaging/window/downloads.sha256`](packaging/window/downloads.sha256) with those from the release's `SHASUMS256.txt`. `packaging/window.sh 0.0.0-test` builds the packages, and CI starts the window from the `.deb`. Its licences are inside every package (`LICENSE.electron.txt`, `LICENSES.chromium.html`).

## Third-party licences

Every release file carries a `LICENSE-THIRD-PARTY.txt`: the licence texts of the Go modules linked into its binaries and of Go itself. The files are in the repository ([hub](hub/LICENSE-THIRD-PARTY.txt), [companion and Stream Deck plugin](companion/LICENSE-THIRD-PARTY.txt)) and are written by [`packaging/notices.go`](packaging/notices.go). After adding, removing or updating a dependency:

```bash
go run packaging/notices.go
```

CI (*Licences · third-party notices*) fails when the files do not match the dependencies, and so does the release workflow before it builds anything (`go run packaging/notices.go -check`). A new platform for a binary goes into the list at the top of `notices.go` as well.

## KDE Store (manual)

The store has no upload API, so after each release:

1. Download `doormutex-X.Y.Z.plasmoid` from the release.
2. The product page <https://store.kde.org/p/2380911> → *Edit* → *Files* → upload it, and set the version.

The first time: *Add Product* in the category *Plasma 6 Widgets*, licence Apache-2.0, link to this repository, a screenshot of the panel and the popup.

## AUR

The PKGBUILD in [`packaging/aur/doormutex-companion-bin/`](packaging/aur/doormutex-companion-bin/) is a template (`pkgver=0.0.0`); [`packaging/aur/update.sh`](packaging/aur/update.sh) fills in the version and checksums from `checksums.txt`. One-time setup and manual updates: [packaging/aur/README.md](packaging/aur/README.md).

## Verify a release

```bash
cosign verify-blob checksums.txt \
  --bundle checksums.txt.sigstore.json \
  --certificate-identity-regexp '^https://github.com/padalton/doormutex/\.github/workflows/release\.yml@refs/tags/v' \
  --certificate-oidc-issuer https://token.actions.githubusercontent.com
sha256sum --ignore-missing -c checksums.txt
```
