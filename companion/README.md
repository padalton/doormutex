# Companion (Linux)

The companion runs on the desktop and tells the hub what it can't know on its own: whether the **microphone** or **camera** is in use and whether the **screen is locked**. Before suspend and shutdown it **signs off**, so the hub can tell a PC that is off (light off) from a companion that crashed (blinking yellow). It also shows a **desktop notification** on every change of the light, and can [run a command](#run-a-command-when-the-status-changes) when the status changes.

Reference setup: CachyOS, KDE Plasma 6 (Wayland), PipeWire. Only yes/no and application names go to the hub – never audio or video.

## How it detects

| Signal | Source |
|---|---|
| Microphone | `pw-dump`: capture streams (`Stream/Input/Audio`) in state *running*. Not counted: recordings of outputs (monitor ports, `stream.capture.sink`), level meters (`stream.monitor`, "Peak detect"), apps on the ignore list (EasyEffects keeps the microphone open all the time) and [apps you excluded](#apps-that-dont-make-the-light-red) |
| Camera | PipeWire video capture streams, plus processes holding `/dev/video*` open (`/proc/<pid>/fd`), for apps that use V4L2 directly |
| Screen lock | logind `LockedHint` of the user's graphical session (set by the screen locker) |
| Suspend / shutdown | logind `PrepareForSleep` / `PrepareForShutdown` with a *delay* inhibitor: goodbye first, then the system continues. Stopping the service (logout) also signs off |

## Install

Pick one – all of them contain the companion, its systemd user unit and the Plasma widget. Release files: <https://github.com/padalton/doormutex/releases>.

| Way | Command |
|---|---|
| **Arch / CachyOS** | `sudo pacman -U doormutex-companion_X.Y.Z_linux_amd64.pkg.tar.zst` (release file). The AUR package `doormutex-companion-bin` is prepared, but the AUR accepts no new accounts at the moment (2026-12-03) |
| **Debian / Ubuntu** | `sudo apt install ./doormutex-companion_X.Y.Z_linux_amd64.deb` |
| **Fedora** | `sudo dnf install ./doormutex-companion_X.Y.Z_linux_amd64.rpm` |
| **openSUSE** | `sudo zypper install --allow-unsigned-rpm ./doormutex-companion_X.Y.Z_linux_amd64.rpm` (after 0.4.0; the packages before ask for one that openSUSE does not have) |
| **Any distribution, no root** | release archive `doormutex-companion_X.Y.Z_linux_amd64.tar.gz` → `~/.local/bin` (below) |
| **From source** | `go build -o doormutex-companion ./cmd/doormutex-companion` in `companion/` → `~/.local/bin` (below) |

The packages put the binary in `/usr/bin` and the unit in `/usr/lib/systemd/user/` (its `ExecStart` points to `/usr/bin`). For `~/.local/bin` use the unit `doormutex-companion.service` from this folder or from the top of the release archive (its `ExecStart` is `%h/.local/bin/…`):

```bash
install -Dm755 doormutex-companion ~/.local/bin/doormutex-companion
install -Dm644 doormutex-companion.service ~/.config/systemd/user/doormutex-companion.service
```

Then, for every way:

```bash
# config + token (create the token on the hub: doormutex-hub token create companion office)
install -Dm600 companion.example.yaml ~/.config/doormutex/companion.yaml   # packages: /usr/share/doormutex/companion.example.yaml
$EDITOR ~/.config/doormutex/companion.yaml
install -m600 /dev/null ~/.config/doormutex/token && $EDITOR ~/.config/doormutex/token

doormutex-companion check          # prints what it detects and asks the hub once
systemctl --user daemon-reload
systemctl --user enable --now doormutex-companion
journalctl --user -u doormutex-companion -f
```

Needs `pw-dump` (part of PipeWire) – nothing else.

Verify a download: `checksums.txt` of a release is signed keyless with Sigstore – see [RELEASING.md](../RELEASING.md#verify-a-release).

## Google Calendar sign-in

```bash
doormutex-companion google login private   # account names from the hub profile's calendar.accounts
doormutex-companion google login work
```

Opens the browser with Google's sign-in (`xdg-open`); Google redirects back to the companion on `127.0.0.1`, which hands the code to the hub. The hub keeps the client secret and stores the refresh token encrypted. Details: [docs/google-calendar.md](../docs/google-calendar.md).

## Controls from the command line

The companion's hub address and token also drive the light from scripts, KDE global shortcuts or Stream Deck "run command" keys:

```bash
doormutex-companion set red            # until the next automatic change
doormutex-companion set red 30m        # or 1h30m …
doormutex-companion set green event    # until the current event ends; also: workday, forever
doormutex-companion set auto           # back to automatic
doormutex-companion pomodoro 25        # 25/5 (50 → 50/10, or "45m 15m"); add "yellow" for a yellow work phase
doormutex-companion pomodoro stop
doormutex-companion status
```

**KDE shortcut:** *System Settings → Keyboard → Shortcuts → Add New → Command or Script* → `doormutex-companion set red 30m`.

## The window

[`ui/`](ui/) is a desktop window for everything the companion does on this computer: the light and what the companion sees right now, the microphone apps, the commands, the settings with a first set-up, the Google sign-in, and the service with its log. English and German are built in, chosen by the system or under *Settings → This window*; [other languages](../TRANSLATING.md) need one file. Calendar, working hours and profiles stay in the hub's web UI.

It is a download of its own (about 120 MB, it brings the browser engine of [Electron](https://www.electronjs.org)) and needs the companion, [installed](#install) in any of the ways above. Releases after 0.4.0 have it:

| Way | Command |
|---|---|
| **Arch / CachyOS** | `sudo pacman -U doormutex-companion-ui_X.Y.Z_linux_amd64.pkg.tar.zst` |
| **Debian / Ubuntu** | `sudo apt install ./doormutex-companion-ui_X.Y.Z_linux_amd64.deb` |
| **Fedora** | `sudo dnf install ./doormutex-companion-ui_X.Y.Z_linux_amd64.rpm` |
| **openSUSE** | `sudo zypper install --allow-unsigned-rpm ./doormutex-companion-ui_X.Y.Z_linux_amd64.rpm` |
| **Any distribution, no root** | `chmod +x doormutex-companion-ui_X.Y.Z_linux_amd64.AppImage`, then start it |

The packages add *DoorMutex* to the application menu; in a terminal it is `doormutex-companion-ui`. The AppImage runs without Chromium's sandbox where the system forbids unprivileged user namespaces (Ubuntu since 24.04); the `.deb` keeps it there. The window shows only its own page, which can't load anything from the network.

From the repository, with Electron installed (Arch: `electron`):

```bash
electron companion/ui                      # uses ~/.config/doormutex/companion.yaml
electron companion/ui -config test.yaml    # another config; leaves the service alone
```

- **It needs a companion of the same age.** It looks for `doormutex-companion` in `~/.local/bin` and in the `PATH` and skips one that is too old if there is another; `DOORMUTEX_COMPANION=/path/to/it` names another one.
- **No network port:** the window starts `doormutex-companion ui-backend` and talks to it over stdin and stdout, so no web page and no other computer can reach it. The page itself has no access to the system.
- **The token never goes to the window.** A new one is written to the token file (mode 0600), not to the config.
- **Your config stays yours:** only the lines of changed settings are rewritten, comments stay, and the version before is kept as `companion.yaml.bak`. Saving restarts the service, which reads its config only at the start; the light may go off for a moment.

## Apps that don't make the light red

A voice message or a chat while gaming needs no red light. The companion remembers which apps used the microphone lately; pick the ones that should not count:

```bash
doormutex-companion apps             # the list, latest first
#  1  2026-12-30 17:58  red      Element (electron)
#  2  2026-12-29 20:14  red      WEBRTC VoiceEngine (Discord)
doormutex-companion apps ignore 2    # by number, or by name: apps ignore discord
doormutex-companion apps allow 2     # counts again
```

- It works at once, without a restart. If the light is red already, the hub keeps it red for its usual time after the microphone (2 minutes by default).
- **Only the microphone** is excluded: with the camera on, the same app still makes the light red. The `ignore` list in `companion.yaml` excludes an app from both.
- **It is per app, not per use:** a call in an excluded app does not make the light red either. For an important one: `doormutex-companion set red 1h`.
- In a browser everything counts as the browser: excluding Firefox excludes every meeting in it.
- An entry is the app's name, its program or both as in the list. Many apps share the program `electron`, so don't exclude that one alone.
- The choice is in `~/.config/doormutex/ignore-microphone.txt`, one app per line. The history (the last 20 apps) is in `~/.local/state/doormutex/` and stays on this computer.

## Run a command when the status changes

Off by default. With `on_status` in `companion.yaml` the companion runs a command of yours whenever the status changes – here the PC's lights glow red while the light is red, and show a rainbow otherwise ([OpenRGB](https://openrgb.org)):

```yaml
on_status:
  dnd: [openrgb, -d, my case, -m, static, -c, FF0000, -d, my memory, -m, static, -c, FF0000]
  default: [openrgb, -d, my case, -m, rainbow, -d, my memory, -m, rainbow]
```

- **Keys:** `free`, `working`, `dnd`, `away`. `default` is for every status without its own entry, and for when the hub has not answered for 30 seconds. Without a `default` nothing runs in those cases.
- **A command is a list:** the program, then its arguments, each as its own entry (numbers in quotes). It is started directly, not by a shell: no `~`, `$VARIABLES` or pipes; put those in a script and name the script. Nothing from the hub is passed to it.
- **When it runs:** once at the start, then only when the command is a different one – from `free` to `working` with only a `default` nothing runs. After suspend it runs again. Red+yellow at the end of a meeting is still `dnd`.
- **One at a time,** for 20 seconds at most. If the status changes meanwhile, only the newest one counts. A command that fails (exit code other than 0) is repeated after 2, 5, 15 and then every 30 seconds, as long as its status lasts; the log has the reason.
- When the companion stops, the last command's effect stays.

`doormutex-companion check` says whether the programs are found, without running them. The service may have a shorter `PATH` than your terminal; a full path to the program always works.

**OpenRGB:**

- Keep its server running (`openrgb --server --server-host 127.0.0.1`, e.g. as a systemd user unit). With the server a command takes about 45 ms; without it `openrgb` searches the hardware itself each time, about 13 s.
- Always name the devices with `-d` (part of the name from `openrgb --list-devices` is enough). Without it the command goes to every device, keyboard and microphone included.
- Right after the server's start its devices are not there yet and `openrgb` fails with "Cannot find device"; the companion's retry covers that.
- Try each command in a terminal first: an unknown mode prints an error, but `openrgb` still ends with exit code 0, so the companion can't notice it.

## Development

```bash
go test -race ./...
golangci-lint run
node --test ui/test/*.test.js   # the window; needs no Electron
```

The tests use synthetic data only: a hand-written `pw-dump` document, a fake `/proc` tree, a fake hub. The D-Bus parts (`internal/desktop`) are thin wrappers; the logic around them (`internal/agent`) is tested with fakes.
