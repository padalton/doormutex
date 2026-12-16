# Contributing to DoorMutex

Issues and pull requests are welcome – a bug you hit, a translation, a companion for Windows or macOS (the project has none), a lamp or a railing the design does not fit yet.

## Questions, bugs, ideas

- **Bugs and ideas:** open an [issue](https://github.com/padalton/doormutex/issues). For a bug, say which part (hub, companion, widget, Stream Deck plugin, firmware, board, enclosure), which version, what you did, what happened and what you expected; logs help (`journalctl --user -u doormutex-companion`, the hub's container log, the light's console).
- **Security problems:** not in an issue – see [SECURITY.md](SECURITY.md).
- **Language:** English, please, in issues, pull requests, code and comments. The documentation is English; the apps are English and German, more languages are welcome ([TRANSLATING.md](TRANSLATING.md)).

For anything larger than a fix, open an issue first and say what you have in mind. The feature set is deliberately small ([Won't – on purpose](README.md#wont--on-purpose) lists what is left out), and it is better to learn that before the work than after.

## Pull requests

1. Fork the repository, make a branch from `main`, and open a pull request against `main`. Changes reach `main` only through pull requests.
2. One topic per pull request. Say in the description what changes and why, and what you tested – on real hardware or only in tests.
3. CI has to pass. It runs on every pull request and tests, lints, builds and renders every part of the project.
4. The maintainer reviews and merges. This is a spare-time project: an answer can take a few days.

### What a change needs

- **Tests.** New behaviour comes with tests, and a fixed bug with a test that fails without the fix – in the hub and the companion (`go test`), and in the firmware for everything that can run on the host (`firmware/test/host`: arithmetic, decisions, protocol parsing). What only a board can show is said in the pull request and in the docs as *not run on a board yet* until it has been.
- **No lint or compiler warnings.** `golangci-lint run` in `hub/` and `companion/`; the firmware's host tests build with `-Wall -Wextra -Werror` and run under the address and undefined-behaviour sanitizers.
- **The API contract.** A change to the hub's API changes [`api/openapi.yaml`](api/openapi.yaml) too; a test compares the spec with the router.
- **Documentation in the same pull request.** The READMEs say what exists and what does not; a change that makes a sentence untrue fixes the sentence. A decision with a reason gets a row in the [decision log](README.md#decision-log).
- **Generated files are generated.** The schematic, the board, the bill of materials and the board's parts in the enclosure model come from the scripts in [`hardware/tools/`](hardware/README.md#pcb-v1) – edit `design.py`, `gen_pcb.py` or `parts.py` and run them, not the results. The same goes for the widget's translations (`plasmoid/translate/update.sh`) and the third-party notices (`go run packaging/notices.go`).
- **Texts** shown to users go through the translation files, English and German.
- **Licences.** Every file needs one: `reuse lint` passes. New dependencies must have a permissive licence – no GPL code in the firmware or the binaries (see [third-party licences](README.md#open-source)).
- **Spelling.** *DoorMutex* in prose and user interfaces, `doormutex` in identifiers, paths and commands.

### Commit messages

A short subject line with the part in front, as the history has them – `Hub: …`, `Firmware: …`, `Enclosure: …`, `Docs: …`, `CI: …` – and the reason in the body where the subject does not say it.

## Building and testing

[docs/dev-setup.md](docs/dev-setup.md) lists the tools for every part and how to install them. The short version:

| Part | Test it |
|---|---|
| Hub | `cd hub && DOORMUTEX_INTEGRATION=1 go test -race ./... && golangci-lint run` (the integration test starts a throwaway Mosquitto in Docker; without the variable it is skipped) |
| Companion, Stream Deck plugin | `cd companion && go test -race ./... && golangci-lint run`; the plugin package: `streamdeck/build.sh` |
| Plasma widget | `kpackagetool6 -t Plasma/Applet -u plasmoid/package`, then `plasmoidviewer -a org.doormutex.trafficlight` |
| Firmware | host tests: `cmake -S firmware/test/host -B build/host && cmake --build build/host && ctest --test-dir build/host`; the images: [firmware/README.md](firmware/README.md#build) |
| Board | `python3 hardware/tools/export_bom.py --check` needs only Python; the other scripts need KiCad ([hardware/README.md](hardware/README.md#pcb-v1)) |
| Enclosure | `enclosure/render.sh` renders every part and checks fits, collisions and overhangs |
| Licences | `reuse lint` |

## Licence of your contribution

There is no contributor agreement to sign. By opening a pull request you agree that your contribution is licensed like the files it touches, as [`REUSE.toml`](REUSE.toml) says per path:

- software and firmware: [Apache-2.0](LICENSES/Apache-2.0.txt)
- hardware and enclosure: [CERN-OHL-S-2.0](LICENSES/CERN-OHL-S-2.0.txt)
- documentation and photos: [CC BY-SA 4.0](LICENSES/CC-BY-SA-4.0.txt)

Only contribute what you may license that way: your own work, or work whose licence allows it – and say where it comes from.
