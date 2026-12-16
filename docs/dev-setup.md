# Development setup

All tools needed for software, firmware, PCB and enclosure. The reference system is **CachyOS/Arch with KDE Plasma 6**; other distributions have the same packages under similar names.

> As of 2026-12-03. `--needed` skips whatever is already installed.

## At a glance

```bash
# 1. Packages from the official repos
sudo pacman -S --needed \
  go golangci-lint sqlite mosquitto jq github-cli reuse \
  docker docker-buildx docker-compose nodejs npm \
  plasma-sdk \
  git cmake ninja ccache gperf flex bison dfu-util libusb python esptool \
  kicad kicad-library kicad-library-3d jdk25-openjdk \
  prusa-slicer

# 2. Serial port without sudo (ESP32 over USB) – log out and back in afterwards
sudo usermod -aG uucp "$USER"

# 3. ESP-IDF v5.5 – the version CI builds with; v6.x does not build the firmware
mkdir -p ~/esp && git clone -b v5.5.6 --recursive https://github.com/espressif/esp-idf.git ~/esp/esp-idf
~/esp/esp-idf/install.sh esp32c6

# 4. OpenSCAD development version (Manifold backend)
paru -S openscad-git

# 5. PCB scripts: Freerouting and the JLCPCB part import
paru -S freerouting
pipx install easyeda2kicad

# 6. Stream Deck
flatpak install flathub me.amankhanna.opendeck

# 7. Go tools end up in ~/go/bin – put it on the PATH
echo 'export PATH="$HOME/go/bin:$PATH"' >> ~/.zshrc
```

## In detail

### Hub & companion (Go)

| Tool | Install | For |
|---|---|---|
| Go | `sudo pacman -S go` | hub and companion |
| golangci-lint | `sudo pacman -S golangci-lint` | linter, also runs in CI (config in `hub/.golangci.yml`) |
| SQLite | `sudo pacman -S sqlite` | `sqlite3` CLI to look into the hub database |
| Docker + Buildx + Compose | `sudo pacman -S docker docker-buildx docker-compose` | build and run the hub image; the MQTT integration test starts a throwaway Mosquitto container |
| Mosquitto | `sudo pacman -S mosquitto` | `mosquitto_sub`/`mosquitto_pub` for debugging. Don't enable the broker itself – it runs in the homelab |
| jq | `sudo pacman -S jq` | read API and MQTT JSON |
| oapi-codegen (optional) | `go install github.com/oapi-codegen/oapi-codegen/v2/cmd/oapi-codegen@latest` | generate clients from `api/openapi.yaml`; the hub itself uses hand-written handlers plus a spec/router sync test |

Arm64 images (e.g. for a Raspberry Pi in the homelab) are built by CI. To build them locally you also need `qemu-user-static-binfmt`.

Run the hub tests including the MQTT integration test:

```bash
cd hub
DOORMUTEX_INTEGRATION=1 go test -race ./...
golangci-lint run
```

### Plasma widget (QML)

| Tool | Install | For |
|---|---|---|
| plasma-sdk | `sudo pacman -S plasma-sdk` | `plasmoidviewer` – test the widget in its own window without restarting the panel |
| kpackagetool6 | ships with Plasma | install/update the widget: `kpackagetool6 -t Plasma/Applet -u plasmoid/package` |

### Stream Deck plugin (Go)

| Tool | Install | For |
|---|---|---|
| Go | see above | the plugin binary, `streamdeck/build.sh` |
| OpenDeck | `flatpak install flathub me.amankhanna.opendeck` | Stream Deck software for Linux, runs Elgato plugins |

The Stream Deck needs a udev rule to be accessible without root. The file and instructions are in the [OpenDeck README](https://github.com/nekename/OpenDeck); a Flatpak cannot install udev rules itself. Building and trying the plugin: [streamdeck/README.md](../streamdeck/README.md#build).

### Firmware (ESP-IDF, C)

| Tool | Install | For |
|---|---|---|
| Build dependencies | `sudo pacman -S --needed git cmake ninja ccache gperf flex bison dfu-util libusb python` | per Espressif's instructions for Arch |
| ESP-IDF v5.5 | `git clone -b v5.5.6 --recursive https://github.com/espressif/esp-idf.git ~/esp/esp-idf && ~/esp/esp-idf/install.sh esp32c6` | toolchain, `idf.py`. CI builds with `espressif/idf:v5.5.6`. Under v6.1 the build stops at once: the `json` component the firmware requires is no longer part of ESP-IDF |
| Docker instead | see [firmware/README.md](../firmware/README.md#build) | build with CI's image without installing ESP-IDF |
| ESPHome (optional) | `docker run … ghcr.io/esphome/esphome` or `pipx install esphome` | the mains-powered example and the INA228 power logger in `firmware/esphome/` |
| esptool | `sudo pacman -S esptool` | flash/read without the IDF environment |
| group `uucp` | `sudo usermod -aG uucp "$USER"` | access to `/dev/ttyACM*` without sudo |

Activate per shell: `. ~/esp/esp-idf/export.sh`. More convenient: an alias in `~/.zshrc`, e.g. `alias get_idf='. ~/esp/esp-idf/export.sh'`.

The AUR package `esp-idf` is currently flagged out of date, hence the direct git clone. Alternative: Espressif's installation manager (`paru -S eim-cli`).

If you measure current with the Nordic PPK2 (see [parts list](breadboard.md)), you also need *nRF Connect for Desktop* with the *Power Profiler* app, available as an AppImage from Nordic.

### PCB (KiCad)

| Tool | Install | For |
|---|---|---|
| KiCad 9 or 10 | `sudo pacman -S kicad kicad-library kicad-library-3d` | schematic, layout, 3D view – and `kicad-cli` and the `pcbnew` Python module for the scripts |
| Freerouting 2.x + Java 25 | `paru -S freerouting`, `sudo pacman -S jdk25-openjdk` | the autorouter behind `hardware/tools/route_pcb.py`; other paths via `JAVA` and `FREEROUTING_JAR` |
| easyeda2kicad | `pipx install easyeda2kicad` | imports a JLCPCB part (symbol, footprint, 3D model) by its LCSC number |

Schematic, board and production files are generated: the scripts and their order are in [hardware/README.md](../hardware/README.md#pcb-v1). There is no KiBot; of the board's scripts CI runs one, the check that the [bill of materials](../hardware/README.md#bill-of-materials) matches the design (`export_bom.py --check`, plain Python).

### Enclosure (OpenSCAD)

| Tool | Install | For |
|---|---|---|
| OpenSCAD (development version) | `paru -S openscad-git` (compiles for a while) or the nightly AppImage from [openscad.org/downloads](https://openscad.org/downloads.html#snapshots) | version 2021.01 from the repos and Flathub is too old: without the Manifold backend it renders orders of magnitude slower |
| PrusaSlicer | `sudo pacman -S prusa-slicer` | slicing for the MK3S, M600 colour changes |

The model is plain OpenSCAD – no library to install. In OpenSCAD set *Preferences → Advanced* backend to **Manifold**. `enclosure/render.sh` renders the STLs and previews headless with the same backend, as CI does.

### Repo & quality

| Tool | Install | For |
|---|---|---|
| GitHub CLI | `sudo pacman -S github-cli` | issues, PRs, releases, Actions logs |
| reuse | `sudo pacman -S reuse` | `reuse lint` – every file needs a licence, CI checks it |
| Node.js | `sudo pacman -S nodejs npm` | the wiring drawings (`node docs/wiring/wiring.mjs`) and the [wiring video](wiring/video/README.md) |

## Check that everything is there

```bash
go version && golangci-lint version
plasmoidviewer --version
. ~/esp/esp-idf/export.sh >/dev/null && idf.py --version
kicad-cli version
openscad --version
flatpak info me.amankhanna.opendeck | grep -i version
id -nG | grep -qw uucp && echo "uucp ok" || echo "uucp missing – log in again?"
```
