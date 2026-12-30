# DoorMutex 🚦

*A mutex for your door.*

[![CI](https://github.com/padalton/doormutex/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/padalton/doormutex/actions/workflows/ci.yml?query=branch%3Amain) [![Release](https://img.shields.io/github/v/release/padalton/doormutex)](https://github.com/padalton/doormutex/releases/latest) [![OpenSSF Best Practices](https://www.bestpractices.dev/projects/18253/badge)](https://www.bestpractices.dev/projects/18253) [![REUSE status](https://api.reuse.software/badge/github.com/padalton/doormutex)](https://api.reuse.software/info/github.com/padalton/doormutex) [![OSHWA certified: AT000010](https://img.shields.io/badge/OSHWA%20certified-AT000010-brightgreen)](https://certification.oshwa.org/at000010.html)
[![Software: Apache-2.0](https://img.shields.io/badge/software-Apache--2.0-blue)](LICENSES/Apache-2.0.txt) [![Hardware: CERN-OHL-S-2.0](https://img.shields.io/badge/hardware-CERN--OHL--S--2.0-blue)](LICENSES/CERN-OHL-S-2.0.txt) [![Docs: CC BY-SA 4.0](https://img.shields.io/badge/docs-CC%20BY--SA%204.0-blue)](LICENSES/CC-BY-SA-4.0.txt)

<p><img src="docs/images/light-stairwell.jpg" alt="The first DoorMutex light on a white stair railing: a black miniature traffic light, the green lamp lit, the e-ink sign below it showing Herein (come in), until Wednesday 08:00, nothing planned" height="320"> <img src="docs/images/light-stairwell-side.jpg" alt="The same light seen from the side: three visored lamps, the enclosure held on the railing post by its magnet side plate" height="320"> <img src="docs/images/web-now.png" alt="The web app: Do not disturb until 14:00, camera in use, with override buttons and a preview of the e-ink sign" height="320"></p>

*The first light, held by magnets on the stair railing since 2026-12-15 – green, and “Herein” (come in) on the e-ink sign – and the web app.*

**A traffic light for my basement office.** From the hallway the family can see whether it's worth coming downstairs:
🔴 **red** = meeting, please don't disturb · 🟡 **yellow** = working, come in if it's important · 🟢 **green** = come in · ⚫ **off** = not in the office.

The state is detected automatically (microphone/camera, Google Calendar, working hours, screen lock) and can be overridden at any time from a KDE widget, a Stream Deck or the web UI. Open source & open hardware: software, firmware, PCB (KiCad) and a 3D-printed enclosure (OpenSCAD).

<p><a href="https://certification.oshwa.org/at000010.html"><picture><source media="(prefers-color-scheme: dark)" srcset="docs/images/oshwa-AT000010-white.svg"><img src="docs/images/oshwa-AT000010.svg" alt="OSHWA certification mark: OSHW AT000010" height="44"></picture></a></p>

*Certified open source hardware: the light, version 1.0, is [AT000010](https://certification.oshwa.org/at000010.html) in the directory of the Open Source Hardware Association.*

> **Status: in development (as of 2026-12-30).** The software is in use and has [releases](https://github.com/padalton/doormutex/releases): [`hub/`](hub/) (with web UI), [`companion/`](companion/), [`plasmoid/`](plasmoid/), [`streamdeck/`](streamdeck/). The first light is built and in use since 2026-12-15: PCB v1 ([`hardware/`](hardware/)) in its printed [`enclosure/`](enclosure/), running the [`firmware/`](firmware/) that grew up on a breadboard. A second one is in use as well. It is a first print, the battery life on a good cell is an estimate (3–4 weeks, [see below](#energy-budget)), and the light sensor needs a [light guide](enclosure/README.md#light-guide) and a calibration per light. This README is the project definition and feature set – where a section describes the plan and not what exists, it says so. The repo is public from day one so anyone can follow the project as it grows.
>
> More documents: [Breadboard prototype & parts list](docs/breadboard.md) · [Wiring the breadboard](docs/wiring.md) · [Firmware](firmware/README.md) · [PCB v1](hardware/README.md) · [Enclosure](enclosure/README.md) · [Development setup](docs/dev-setup.md) · [Google Calendar](docs/google-calendar.md) · [iPhone & Shortcuts](docs/apple-shortcuts.md) · [Android](docs/android.md) · [Stream Deck](docs/stream-deck.md) · [Hub](hub/README.md) · [API (OpenAPI)](api/openapi.yaml) · [Translating](TRANSLATING.md) · [Releasing](RELEASING.md) · website: [doormutex.org](https://doormutex.org/)

## Signals

One traffic light, three chambers, just like on the road: red on top, yellow in the middle, green at the bottom. The position tells the meaning, even without telling the colours apart.

| Light | State | Meaning | E-ink sign (example) |
|---|---|---|---|
| 🔴 red | `dnd` | Meeting – please don't come in | "Meeting · until 14:30" |
| 🟡 yellow | `working` | Working – only if it's important | "Working · next meeting 15:00" |
| 🟢 green | `free` | Come in! | "Free · next appointment tomorrow 09:00" |
| ⚫ off | `away` | Not in the office (PC locked or off) | "Not in the office" |

**Phases**, modelled on the Austrian road traffic regulations (StVO § 38):

| Light | Phase | When |
|---|---|---|
| 🟢 blinking | **Last call** | before a meeting, coming from green – "quick, I'm in a meeting soon" |
| 🔴 / 🟡 alternating | **Last call from yellow** | before a meeting, coming from yellow. The StVO has no such signal, and blinking yellow is taken by the fault |
| 🔴 + 🟡 | **Ending soon** | before a meeting ends and yellow or green follows. In the StVO, red+yellow means: stop, green is coming |
| 🟡 blinking | **Fault** | hub or Wi-Fi gone, data too old, or the companion went silent without signing off. Blinking yellow means "caution" in the StVO |
| off + "battery empty" | **Battery empty** | cut-off threshold reached |

**Timing:** by default the phases follow the StVO – green blinks four times, yellow shows ≈ 3 s before red, red+yellow ≈ 1–2 s before green. That's authentic, but over in seconds. A switch per phase (config and web UI) turns it into a real warning with a lead time instead, e.g. 3 or 5 minutes.

### E-ink sign

A small e-ink display sits below the light. It shows **absolute times instead of a countdown** ("until 14:30" rather than "23 min left"). So the content only changes when the state changes: no motion sensor needed, no power while idle.

<p><img src="docs/images/eink-video-call-en.png" alt="E-ink sign: Do not disturb, until 15:00, video call, free from 15:00" width="200"> <img src="docs/images/eink-message-de.png" alt="E-ink sign in German with a message and the battery" width="200"> <img src="docs/images/eink-fault-en.png" alt="E-ink sign: fault, the PC companion is not responding" width="200"></p>

1.54″, 200 × 200 pixels, black and white – rendered by the hub (frames from the tests, actual size). E-ink has no colour, so the status is a big word plus a symbol: ⛔ do not disturb, 🕓 working, ✓ come in, ☾ not here, ⚠ fault. The light already shows the colour; the sign adds the small print, readable right in front of the light.

Content: status, until when, the reason (event kind such as "video call", never a title) or the message, the next free time, the time of the last change and the battery. The frame only changes when its content does, so the panel isn't refreshed for nothing. English and German (per profile, setting `eink_language`).

## Feature set

The target, sorted by priority. Not all of it exists yet – the [roadmap](#roadmap) and the component READMEs say where things stand.

### Must – v1

- **Traffic light hardware:** three chambers (red/yellow/green), ESP32-C6, Wi-Fi + MQTT, 18650 cell with safe charging electronics, USB-C for charging *and* permanent power
- **E-ink sign:** until when, what's next, reason, battery
- **Enclosure as a miniature traffic light** (OpenSCAD) with a removable wall mount
- **Automatic detection:**
  - microphone or camera in use → red
  - Google Calendar → red or yellow, by rules
  - working hours (incl. Austrian public holidays) → yellow
  - PC locked → off
  - otherwise → green
- **Manual override with duration:** from 15 min to "until end of work day", "until the next automatic change" or indefinite; "auto" resets
- **KDE Plasma widget** (panel and desktop): see the detected state and its reason, override with a time, pomodoro
- **Desktop notification** on every state change
- **A window** for the companion's settings and state (Electron, English and German, a package of its own), see the [companion](companion/README.md#the-window)
- **Run a command** when the status changes, e.g. to turn the PC's lights red – off by default, see the [companion](companion/README.md#run-a-command-when-the-status-changes)
- **Last call** and **failsafe** (see Signals)
- **Home Assistant via MQTT discovery:** state, state-change event, current slot, next free slot, battery
- **Hub as a Docker container** in the homelab

### Should

- **Ending soon** phase (red+yellow)
- **Stream Deck XL** as a control panel
- **Flashing and Wi-Fi setup in the browser** (ESP Web Tools + Improv), OTA updates
- **Automatic brightness** via light sensor, night dimming
- **Battery runtime estimate** in HA
- **Profiles:** several people and lights on one hub, each with its own rules, calendars and tokens
- **Room mode** for people without a PC companion – a teenager's room, the parents' bedroom or living room: controlled by phone (web app, Apple Shortcuts), web UI or Home Assistant, and through HA by voice via Alexa or Google Home (see [Profiles & room mode](#profiles--room-mode))

### Could

- **Matter over Wi-Fi** (uncertified, without the logo): Apple Home, Google Home, Alexa and HA directly, next to MQTT. Matter has no traffic-light device type, so each state becomes an on/off endpoint (mutually exclusive)
- Generic **webhook signals**, e.g. for Claude Code (see below)
- **ESPHome example config** for builds on mains power ("bring your own lamp")
- **Prometheus metrics** and a Grafana dashboard (meeting statistics)
- **Wi-Fi 6 TWT** on the ESP32-C6 for longer battery life, if the router supports it
- Companion for Windows/macOS, GNOME extension – not on the author's own list, pull requests are welcome
- "Tell me when free" push (ntfy) – for families who don't just text anyway

### Won't – on purpose

| Idea | Why not |
|---|---|
| A second light at the basement door | The decision is made at the top of the stairs – one light is enough |
| Knock button / back channel | The family texts on WhatsApp anyway |
| Dedicated control desk ("signal box") | Stream Deck XL + widget cover it |
| Motion / mmWave sensor on the device | The LEDs stay on (visible from the hallway) and the e-ink only changes with the state. An mmWave sensor (~70–80 mA) would drain the battery in 1–2 days |
| ESP-NOW / Thread / Zigbee | Wi-Fi is good everywhere, MQTT broker and HA exist – Wi-Fi is simpler |
| Countdown on LEDs | too much power – the e-ink shows absolute times |
| Work/private detection via folder paths, VPN etc. | doesn't fit: everything runs on one machine, paths are personal |
| Ready-made HA automations | entities + triggers only; everyone builds their own automations |
| RGB LEDs (WS2812) | real single colours, position encodes meaning; WS2812 draw current even when "off" |

## Architecture

```mermaid
flowchart LR
  subgraph desk["Desk (KDE Plasma)"]
    comp["Companion<br/>mic · camera · lock<br/>notifications"]
    widget["Plasma widget<br/>state · override · pomodoro"]
    deck["Stream Deck XL<br/>OpenDeck plugin"]
  end
  subgraph lab["Homelab (Docker)"]
    hub["Hub<br/>rule engine · API · web UI<br/>e-ink rendering"]
    mqtt[("MQTT broker")]
    ha["Home Assistant"]
  end
  gcal["Google Calendar"] --> hub
  comp -->|signals + heartbeat| hub
  hub -->|state changes| comp
  widget <--> hub
  deck <--> hub
  hub <--> mqtt
  mqtt <--> ha
  mqtt <-->|Wi-Fi| light["🚦 Traffic light at the stairs<br/>ESP32-C6 · e-ink · 18650"]
  ha -.->|your own automation| hue["Hue stair light"]
```

**Principle: smart hub, dumb light.** The hub decides everything – state, phase, blink pattern, e-ink content – and publishes it via MQTT. The light only displays, reports telemetry and switches to "fault" by itself when the hub goes quiet.

| Component | Tech | Job |
|---|---|---|
| Hub | Go, Docker, SQLite | Rule engine, calendar, working hours, REST/SSE API, web UI, MQTT + HA discovery, e-ink rendering |
| Companion | Go, systemd user service | Microphone/camera (PipeWire), screen lock, desktop notifications, OAuth helper |
| Plasma widget | QML (Plasma 6) | State, override, pomodoro |
| Stream Deck plugin | Go, Elgato SDK protocol | Control panel on the Stream Deck XL (OpenDeck, Elgato app) |
| Firmware | C, ESP-IDF | Wi-Fi power saving, MQTT, LEDs, e-ink, battery |
| Project homepage | static site (Hugo) on Cloudflare Pages, [doormutex.org](https://doormutex.org/), in its own repository [doormutex-site](https://github.com/padalton/doormutex-site) | Required for Google's OAuth branding (description, privacy policy, terms); it also carries the OAuth redirect relay and the wiring videos. The web flasher (ESP Web Tools needs HTTPS) is still to come. No backend, no user data |
| PCB | KiCad, generated by scripts | ESP32-C6, charger, cell protection, fuel gauge, LED drivers and the socket for the e-paper module – assembled by JLCPCB |
| Enclosure | OpenSCAD (plain, Manifold backend) | Miniature traffic light, magnet foot/side plate, later a removable wall mount |

Home Assistant is not a separate component: the hub announces its entities via MQTT discovery and HA picks them up.

**Why Go?** One static binary per component, tiny Docker images, good libraries for MQTT, D-Bus and Google APIs – and the companion can later be cross-compiled for Windows/macOS.

**API first:** the OpenAPI spec in [`api/openapi.yaml`](api/openapi.yaml) is the contract between hub, companion, widget and Stream Deck plugin. A test keeps spec and router in sync.

| Endpoint | Purpose |
|---|---|
| `GET /api/v1/status` | current state incl. reason, slot, next free slot |
| `GET /api/v1/timeline?from=…&to=…` | planned slots from calendar, working hours and timers |
| `PUT` / `DELETE /api/v1/override` | set an override (status + duration or end) / clear it |
| `PUT` / `DELETE /api/v1/pomodoro` | start / stop a pomodoro timer (work phase red by default; setting `pomodoro_work_status` or `work_status` per request for yellow) |
| `POST /api/v1/signals/companion` | companion heartbeat (microphone, camera, lock) and goodbye before shutdown/suspend |
| `POST` / `DELETE /api/v1/signals/{source}` | webhook signals with TTL |
| `GET /api/v1/events` | live updates (Server-Sent Events) |
| `GET /api/v1/profiles`, `GET /api/v1/me` | profiles the token may see, with their state; the token's name, role and profiles |
| `GET` / `POST /api/v1/tokens`, `DELETE /api/v1/tokens/{name}` | list, create and revoke API tokens, e.g. to pair a phone (needs a full token for all profiles) |
| `GET` / `PUT /api/v1/settings` | light per calendar event kind, warning timing (saved, overrides the config) |
| `PUT` / `DELETE /api/v1/message` | e-ink message |
| `GET /api/v1/eink.png`, `GET /api/v1/eink.bin` | the e-ink frame as a preview image / packed for the panel (5000 bytes, SSD1681 layout), with ETag |
| `GET /api/v1/calendar`, `GET /api/v1/history` | calendar account health, recent status changes |
| `POST /api/v1/calendar/accounts/{account}/login`, `…/login/complete` | Google sign-in for a calendar account, started by the companion or the web UI |

## State logic

Every source contributes a *claim*: status, priority and validity. The best valid claim wins.

| Prio | Source | Result | Details |
|---|---|---|---|
| 1 | Microphone or camera in use | `dnd` | counts after ≥ 10 s (debounce), holds for 2 min (reconnects, chat after the call) |
| 2 | PC locked, shut down or suspended | `away` | the companion signs off; silence without a goodbye is a fault (see below) |
| 3 | Manual override (widget, Stream Deck, web UI, phone, HA) or pomodoro | any | always ends: after a duration, "until the event ends", "until end of work day", "until the next automatic change" – or explicitly indefinite |
| 4 | Calendar event | by event kind | see [Google Calendar](#google-calendar) |
| 5 | Working hours | `working` | weekly plan, public holidays, extra days off |
| 6 | Webhook signals (optional) | usually `working` | with TTL |
| 7 | Default | `free` | – |

- **Microphone/camera beat everything,** including a manual override: a spontaneous Slack or Teams call turns the light red at once. The override isn't cleared and applies again after the call.
- **Microphone/camera beat the lock screen:** nobody locks the PC by hand during a call. But in a meeting where you only listen, you don't touch the mouse, and after a few minutes the screen locks itself. It stays red anyway.
- **Locking beats the override:** a nerd only locks the PC when leaving the desk. The override isn't cleared either; after unlocking it applies again while it's still valid.
- **Heartbeats:** the companion reports every 30 s and signs off on shutdown, suspend and lock (logind). If it is silent for 90 s *without* signing off (crash, killed), the light shows a fault (yellow blinks) until the end of the work day, then off.
- **Public holidays and days off** only remove the working hours. Calendar events still count: PC on with meetings on a holiday → red as usual (holiday workers, self-employed); PC on without events → green; PC off → off.
- **Failsafe on the light:** hub offline (MQTT Last Will) or state too old → yellow blinks.
- **Planning ahead:** the hub knows the future (calendar + working hours). From it, it computes the current slot, the next change and the next free slot – for the e-ink, the widget and HA.
- **Unknown end:** a call without a calendar entry or a locked screen has no known end. Then `until` and `next_free` are `null` instead of a guess. If a calendar meeting is running during a call, the call is assumed to end with the meeting.

## Profiles & room mode

One hub, several **profiles** – one per person and light. Each profile has its own rules, calendars, working hours, MQTT topics and API tokens. A token only controls its own profile: the teenager's phone can't switch the office light.

**Room mode** is a profile without a PC companion and usually without a calendar. It is for everyone who isn't the nerd in the basement: a teenager's room, the parents' bedroom or living room.

- **Controls:** phone, web UI and Home Assistant – and through HA by voice via Alexa or Google Home.
- **No companion required:** the light shows what was set last; when that ends, it falls back to the profile's default (e.g. off).
- **The e-ink shows a short message** ("Gaming until 21:00").
- **The office profile can also run without a companion,** controlled only via HA (light and message) – for setups where the companion can't run.

**Configuration** (see [`hub/config.example.yaml`](hub/config.example.yaml)):

```yaml
profiles:
  - id: office
    mode: office # companion, calendar, working hours
  - id: teen
    name: Teen room
    mode: room # no companion, no working hours, off by default
```

```bash
doormutex-hub token create teen-phone teen               # works only for profile "teen"
doormutex-hub token create widget                        # all profiles, choose with ?profile=
doormutex-hub token create couch teen office --read-only # only looks, never switches
```

The API serves the token's first profile without any extra parameter, so the same client works for every profile. `GET /api/v1/profiles` lists the profiles a token may see, `GET /api/v1/me` its role. A **read-only** token sees the state, the timeline, the history and the event stream, and nothing else – for a phone on the couch or a display in the kitchen. Tokens can also be created in the web UI: *Settings → Add a phone* shows a QR code for the phone.

Room mode needs the hub, too. For people *without* a homelab (no Docker, no HA) there is no hosted service and no HA add-on for now – to be revisited with the firmware, e.g. a standalone web UI on the light (see the [decision log](#decision-log), 2026-10-30).

## Signal sources

### Companion (Linux)

Implemented in [`companion/`](companion/) – install as a systemd user service, see its README.

- **Microphone:** PipeWire capture streams (`media.class = Stream/Input/Audio`) in state "running". Ignored:
  - level meters (pavucontrol, the Plasma volume applet)
  - recordings of outputs (monitor sources, e.g. screen recording)
  - apps on a configurable ignore list
  - apps excluded for the microphone only, picked from the list of those that used it lately (`doormutex-companion apps`)
- **Camera:** open `/dev/video*` devices and PipeWire video streams.
- **Screen lock:** logind `LockedHint` of the user's graphical session (a systemd user service has no session of its own).
- **Goodbye:** before suspend and shutdown (logind delay inhibitor) and when the service stops; silence without a goodbye is a fault.
- **Notifications** on every state change, with the reason ("🔴 microphone in use – Firefox") and, while an override is set, the quick action "Back to automatic". A "wrong detection" action is planned.
- **Reference setup:** CachyOS, KDE Plasma 6 (Wayland), PipeWire.

### Google Calendar

- **Connection:** Google Calendar API (near real time, provides `eventType`, attendees and conference links). The calendar's secret iCal address (simpler, but sometimes heavily delayed) is planned as an alternative and not implemented yet.
- **Several Google accounts per profile,** e.g. private and work: each account has its own sign-in and refresh token, and any number of calendars per account.
- **Mirrored blockers:** in the reference setup HubSpot's "book a meeting" page reads the private calendar, so an Apps Script copies work events into it as blockers (the day job comes first). With both accounts connected the hub would see every work meeting twice. The script therefore marks its copies (`extendedProperties.private`), and the hub ignores marked copies when the source account is connected. If the work account can't be connected (e.g. the employer blocks third-party apps), the script can write the event kind into the mark instead, and the hub reads the kind from the copy.
- **Event kinds and default lights** – the light per kind can be changed in the web UI:

  | Kind | Detected via | Default |
  |---|---|---|
  | Video call | Google Meet: `conferenceData` (`hangoutsMeet`); Zoom, Teams, Webex, Jitsi: conference add-on or link in location/description | 🔴 `dnd` |
  | Focus time | `eventType: focusTime` | 🟡 `working` |
  | Out of office, timed | `eventType: outOfOffice` | 🔴 `dnd` – in the reference setup private appointments are blocked as OOO in the work calendar. If the PC is locked, the light is off anyway |
  | Out of office, all day | `eventType: outOfOffice`, all-day | day off (vacation): no working hours that day |
  | Other event | – | 🟡 `working` – e.g. a phone call on the mobile, which the companion can't see |
  | Tentative | invitation answered "maybe" or not answered yet (`responseStatus` `tentative` / `needsAction`) | 🟡 `working`, whatever the kind – or "like the kind", or ignored |
  | Ignored | working location, birthdays, other all-day events, events marked "free", declined events | – |

- **Overlapping events:** the strictest status wins (`dnd` before `working`), not the one that started last.
- **Calendar and microphone/camera complement each other:** a call known from the calendar gives the last call ahead of time; microphone/camera catch spontaneous calls and always win.
- **Focus time and out of office only exist in Google Workspace accounts** and only on primary calendars – in a private Gmail calendar there are plain events only.
- **Privacy:** location and description are only read to find video links; titles and contents are never stored or shown. Before connecting a work account, check the employer's IT policy.
- **Set-up:** [docs/google-calendar.md](docs/google-calendar.md) – OAuth client, sign-in from the web UI (*Settings → Calendar accounts*, through the redirect relay on doormutex.org) or with `doormutex-companion google login <account>` (browser on the desktop, no copy and paste; `doormutex-hub google login` for headless set-ups), mirrored copies. Refresh tokens are stored encrypted. `GET /api/v1/calendar` shows the health of every account.

#### Google sign-in for self-hosters

Two separate problems:

1. **Long-lived tokens.** While an OAuth app is in "Testing", refresh tokens expire after 7 days. To **publish** the app, the Google Auth Platform requires a complete branding page: homepage, privacy policy, terms of service and an authorized domain. The homepage must describe the app; a bare login page is not enough. For verification by Google you must also prove that you own the domain (Search Console). → **Without a real project homepage there is no long-term operation.**
2. **Redirect.** Every installation runs its hub under a different address, usually without public HTTPS. Web clients need an HTTPS redirect to a public domain. Desktop clients are the exception: they may redirect to loopback (`127.0.0.1`). Google does not allow the device flow ("enter a code on another device") for calendar scopes.

**Plan:**

- **Project homepage with its own domain** ✅ – [doormutex.org](https://doormutex.org/) (Cloudflare Pages, source in [doormutex-site](https://github.com/padalton/doormutex-site)): description, screenshots, privacy policy, terms of service, the redirect relay and the [web flasher](https://doormutex.org/flash/).
- **Stage 1 – for the reference build** ✅: an own OAuth client whose branding points to the project homepage. It has been published ("In production") since November 2026, so the 7-day limit is gone for every sign-in since, and Google verified it on 2026-12-03 – branding and data access: no warning at sign-in any more, no cap of 100 users. (An own client that is published but not verified still gets both.)
- **Stage 2 – for everyone else:** a **shared project OAuth client**, verified by Google. `calendar.events.readonly` is a "sensitive" scope, not a "restricted" one: it needs a justification and a demo video, but no paid security assessment – that is the verification stage 1 has now passed. What is left is handing a verified client out to every installation (below). After that, nobody needs their own Google Cloud console.
  - **Sign-in via the companion:** client type "desktop app", loopback redirect to `127.0.0.1`. Google explicitly does not treat the client secret of installed apps as a secret, so it may live in open-source code.
  - **Sign-in via the web UI without companion:** a **redirect relay** on the homepage, modelled on `my.home-assistant.io` – ✅ built for own clients (a second, "web application" client next to the desktop one). Google redirects to `https://doormutex.org/oauth/`; the static page forwards code and `state` only to the hub this browser started the sign-in from, which it stored locally before (a new hub needs a confirmation). The target never comes from the callback's URL parameters, otherwise the relay would be an open redirect. Still open for the shared client: web clients need the client secret for every token refresh in the hub, so it would be in every installation. To be checked before stage 2 starts.
- **Fallback without OAuth** (planned, not implemented yet): the calendar's secret iCal address – without `eventType` and attendees, and Google sometimes updates the feed with a long delay.

### Working hours

Weekly plan (e.g. Mon–Fri 08:00–17:00), public holidays per country (Austria built in), extra days off from the config, vacation and absence from the calendar.

### Webhooks (optional) – e.g. Claude Code

Any tool can set a claim with a TTL via `POST /api/v1/signals/<name>`. Example of a Claude Code hook in `~/.claude/settings.json`:

```json
{
  "hooks": {
    "UserPromptSubmit": [
      {
        "hooks": [
          {
            "type": "command",
            "command": "curl -fsS -m 2 -X POST \"$DOORMUTEX_URL/api/v1/signals/claude\" -H \"Authorization: Bearer $DOORMUTEX_TOKEN\" -d '{\"status\":\"working\",\"ttl\":\"30m\"}' || true"
          }
        ]
      }
    ]
  }
}
```

> Only a partly reliable work signal: sessions often stay open for days, run over SSH on servers, and long output gets read without a new prompt. Hence optional.

## Controls

### KDE Plasma widget

Implemented in [`plasmoid/`](plasmoid/) – on the [KDE Store](https://store.kde.org/p/2380911) (*Add Widgets → Get New Widgets*), with the companion packages, or with `kpackagetool6`, see its README.

<p><img src="docs/images/widget-panel.png" alt="Widget in the panel with its right-click menu" width="221"> <img src="docs/images/widget-popup.png" alt="Widget popup: do not disturb until 14:00, camera in use, override and pomodoro buttons" width="411"> <img src="docs/images/widget-and-light.jpg" alt="The light held in front of a screen with the widget: both show green, the widget says Herein (come in) until Thursday 08:00, the e-ink sign Come in until Thu 08:00" width="320"></p>

- **Panel:** a mini traffic light as icon (the active lamp lights up), tooltip with reason and "until".
- **Right-click menu:** "open web UI", "auto", quick overrides.
- **Popup:**
  - detected state with source ("microphone in use", "calendar: meeting until 14:30")
  - override: red / yellow / green / off for 15 min, 30 min, 1 h, 2 h, until the event ends, until end of work day, until the next automatic change, or indefinite
  - "auto" clears the override
  - pomodoro, e.g. 25/5 or 50/10 (work phase red, break green – yellow work phase as a setting in the web UI or per start in the widget)
  - day bar: today's slots as a coloured bar
- Works in the panel and on the desktop; distributed via the [KDE Store](https://store.kde.org/p/2380911) ("Get New Widgets").
- **Other desktops:** the web UI can be installed as a PWA; a GNOME extension would be a nice community project.

### Stream Deck XL

Implemented in [`streamdeck/`](streamdeck/) – one plugin for [OpenDeck](https://github.com/nekename/OpenDeck) on Linux and Elgato's app on Windows/macOS, a native Go binary (no Node.js). Install the release's `doormutex-X.Y.Z.streamDeckPlugin` (OpenDeck: *Plugins → Install from file*).

<p><img src="docs/images/streamdeck-opendeck.png" alt="OpenDeck with the DoorMutex keys: red lamp lit, yellow and green dark; status &quot;Do not disturb until 09:28&quot;; pomodoro &quot;Work 24:22&quot;; a small traffic light with the Auto ring" width="600"></p>

- **Lamp keys** (red, yellow, green, off): lit when the light shows that lamp, blinking phases blink along. Pressing one sets the status for the key's duration (15 min … until the next automatic change), pressing the set lamp again returns to automatic; a ring and "until 14:30" mark it.
- **Automatic:** a small traffic light with the current pattern, ringed while the light runs automatically; pressing clears the override.
- **Status:** the status in words and until when; pressing opens the web UI.
- **Pomodoro:** starts/stops, shows the time left in the work or break block.
- Free keys stay available for other things. Ideas for later: mic/camera, next free time, battery.
- Without the plugin (e.g. StreamController): "run command" keys calling `doormutex-companion set red 30m` etc. – see [docs/stream-deck.md](docs/stream-deck.md).

### Web UI

<p><img src="docs/images/web-now.png" alt="Web UI: now, with the override buttons and the e-ink preview" width="480"> <img src="docs/images/web-settings.png" alt="Web UI: settings" width="260"></p>

Served by the hub at `http://<hub>:8080/` – plain HTML/CSS/JS embedded into the binary (no build step, no CDN, strict CSP), installable as a web app (PWA). It only uses the public API with the token entered on the device; `/#token=…` sets up a phone in one tap.

- **Now:** the light (incl. blinking phases), reason, until when, what's next; override with a duration (15 min … until the next automatic change / until changed) or *auto*; e-ink message with a live preview of the sign; pomodoro
- **Day:** today's planned slots as a bar and a list
- **Settings:** light per calendar event kind and for tentative invitations, warning timing (StVO or a lead time), pomodoro colour, language of the e-ink sign, calendar account health with Google sign-in, phones and tokens (with an admin token: create with a QR code, revoke), language of this device
- **Languages:** English and German; the browser's language is picked automatically and can be changed per device. More languages: [TRANSLATING.md](TRANSLATING.md)
- **History:** recent status changes
- **Profiles:** a selector when the token may see several profiles

Later: working hours, profiles, device health (battery, Wi-Fi, firmware).

### Phone (iPhone and Android)

The web app and the phone's own automation tools cover both platforms without a native app – no Apple developer account, no app store. For Android there is a native app as well, for what a web app can't do: home-screen widgets. Step-by-step: [iPhone](docs/apple-shortcuts.md) · [Android](docs/android.md).

- **Web app:** the web UI can be added to the home screen and then opens like an app. On iOS plain HTTP in the home network is enough; **Android's Chrome installs web apps only over HTTPS** – a reverse proxy with an internal hostname and a DNS-challenge certificate does it (example in the Android guide). Installed on Android, a long-press on the icon offers *Red*, *Green* and *Automatic* (app shortcuts).
- **iPhone – Apple Shortcuts:** a shortcut calls the hub API with the profile's token. That gives Siri ("traffic light red"), the Action Button and home-screen widgets – and automations such as "when the *Do Not Disturb* focus turns on → light red".
- **Android – native app with widgets:** [doormutex-android](https://github.com/padalton/doormutex-android) shows every light on the home screen, read-only by default, paired by QR code from the web UI, without Play Services or a cloud. It is in a closed test on Google Play.
- **Android – HTTP Shortcuts, MacroDroid/Tasker:** the open-source app *HTTP Shortcuts* puts API calls on home-screen icons, widgets and **Quick Settings tiles**; MacroDroid or Tasker switch the light with the phone's Do Not Disturb or a mode such as "Gaming". Voice via Google Assistant / Google Home goes through Home Assistant scripts.

## Home Assistant & MQTT

The hub only creates entities via MQTT discovery (one device per profile, device-based discovery) – everyone builds their own automations. Entity IDs contain the profile, e.g. `sensor.doormutex_office_status` or `sensor.doormutex_teen_status`.

| Entity | Type | Content |
|---|---|---|
| `sensor.doormutex_office_status` | enum | `free`, `working`, `dnd`, `away` – attributes: reason, detail, phase, light, since, until, message |
| `event.doormutex_office_status_changed` | event | every state change (from → to, reason) – the trigger for your own automations |
| `sensor.doormutex_office_slot_start` / `…_slot_end` | timestamp | current slot |
| `sensor.doormutex_office_next_free_start` / `…_next_free_end` | timestamp | next free slot |
| `sensor.doormutex_office_battery` | % | battery level, plus `…_battery_voltage` (announced by the light itself, its own HA device linked to the profile) |
| `binary_sensor.doormutex_office_charging` | binary | charging, plus `…_usb_power` (announced by the light itself) |
| diagnostics | – | Wi-Fi signal, light fault, firmware version, online; *Identify* and *Restart* buttons (light) |
| `select.doormutex_office_override` | select | `auto`, `free`, `working`, `dnd`, `away` – control from HA, e.g. for room mode or by voice via Alexa/Google Home. A status stays until `auto` – in office mode with the companion only until the next automatic change (screen locked, meeting, end of work day); without the companion (HA-only, room mode) HA or the web UI is in charge and it stays until changed |
| `text.doormutex_office_message` | text | short message for the e-ink (one line, ≤ 64 characters) |

| Topic | Content |
|---|---|
| `doormutex/<profile>/state` | retained JSON (see below), same document as `GET /api/v1/status` |
| `doormutex/<profile>/event` | `status_changed` events for the HA event entity (not retained) |
| `doormutex/<profile>/override/set` | command from HA: `auto`, `free`, `working`, `dnd`, `away` |
| `doormutex/<profile>/message/set` | command from HA: e-ink message, empty clears it |
| `doormutex/hub/online` | `online` / `offline`, retained; `offline` is the hub's Last Will → failsafe on the light |
| `doormutex/<profile>/display` | retained e-ink frame rendered by the hub, 5000 bytes like `GET /api/v1/eink.bin`; only sent when it changes; without battery (the light draws its own) |
| `doormutex/device/<id>/telemetry` | retained JSON from the light: battery, voltage, charging, USB, RSSI, light, fault, firmware, profile and the battery it draws on its sign – the hub puts that into the web preview ([firmware/README.md](firmware/README.md#mqtt)) |
| `doormutex/device/<id>/online` | `online` / `offline` – the light's Last Will |
| `doormutex/device/<id>/cmd` | `identify`, `restart`, `ota` (the latest release), `ota <version>`, `ota <https address>` |

```json
{
  "status": "dnd",
  "phase": "ending_soon",
  "light": "red_yellow",
  "reason": "calendar",
  "detail": "video_call",
  "since": "2026-10-28T14:00:00+01:00",
  "until": "2026-10-28T14:30:00+01:00",
  "next": { "status": "working", "reason": "work_hours", "since": "2026-10-28T14:30:00+01:00", "until": "2026-10-28T17:00:00+01:00" },
  "next_free": { "start": "2026-10-28T17:00:00+01:00", "end": "2026-10-29T08:00:00+01:00" },
  "updated": "2026-10-28T14:25:03+01:00"
}
```

`light` is one of `off`, `red`, `yellow`, `green`, `green_blink`, `red_yellow`, `red_yellow_alternate`, `yellow_blink`.

### Bring your own lamp – example

The Hue motion sensor at the top of the stairs triggers while the traffic light shows red or yellow → the stair light blinks four times in the matching colour:

```yaml
alias: Stairs – traffic light warning via Hue
mode: single
triggers:
  - trigger: state
    entity_id: binary_sensor.stairs_motion
    to: "on"
conditions:
  - condition: state
    entity_id: sensor.doormutex_office_status
    state: ["dnd", "working"]
actions:
  - variables:
      # Hue yellow looks greenish – orange reads as traffic-light yellow
      colour: "{{ 'red' if is_state('sensor.doormutex_office_status', 'dnd') else 'orange' }}"
  - action: scene.create
    data:
      scene_id: stairs_before
      snapshot_entities: [light.stair_light]
  - repeat:
      count: 4
      sequence:
        - action: light.turn_on
          target: { entity_id: light.stair_light }
          data: { color_name: "{{ colour }}", brightness_pct: 100, transition: 0 }
        - delay: { milliseconds: 600 }
        - action: light.turn_off
          target: { entity_id: light.stair_light }
          data: { transition: 0 }
        - delay: { milliseconds: 400 }
  - action: scene.turn_on
    target: { entity_id: scene.stairs_before }
```

## Hardware

<p><img src="docs/images/breadboard-v1.jpg" alt="Breadboard prototype, stage 1: ESP32-C6 DevKit, three LEDs with MOSFETs, VEML7700 light sensor and the 1.54-inch e-paper showing Working until 19:41" width="300"> <img src="docs/images/breadboard-v2.jpg" alt="Breadboard prototype, stage 2, seen from above: the light on an 18650 cell, green lamp lit, the e-paper showing Come in until 19:00 with the battery at 64 %; beside the breadboard the cell holder, protection module, charger and buck-boost, below it the second DevKit of the power logger" width="300"></p>

*The breadboard prototype ([parts](docs/breadboard.md), [wiring](docs/wiring.md)). Left, stage 1 on USB: the light shows the hub's state – here yellow, "Working until 19:41" on the e-ink sign. Right, stage 2 on the 18650 cell (2026-12-03): green, "Come in · until 19:00", with the battery level the light draws into the sign's footer.*

```mermaid
flowchart LR
  usb["USB-C 5 V"] --> chg["Charger with power path<br/>NTC · safety timer"]
  cell["18650 · 1S1P<br/>replaceable"] --- prot["Cell protection<br/>over-charge/-discharge · short<br/>reverse polarity · PTC"]
  prot --- chg
  chg -->|SYS| reg["Buck-boost 3.3 V"]
  chg -->|SYS| uvlo["Supervisor<br/>off below 3.0 V"]
  uvlo -->|enable| reg
  reg --> mcu["ESP32-C6-MINI-1"]
  chg -->|SYS| led["LED driver<br/>3 × MOSFET"]
  mcu -->|PWM| led
  led --> lamps["🔴 🟡 🟢<br/>1–2 LEDs per chamber"]
  mcu -->|SPI| epd["E-ink 1.54″"]
  mcu -->|I²C| gauge["Fuel gauge"]
  mcu -->|I²C| als["Light sensor"]
  usb -->|USB Serial/JTAG| mcu
```

PCB v1 as it was ordered – the parts with their LCSC numbers, the layout and the review are in [hardware/README.md](hardware/README.md). The breadboard prototype uses ready-made modules with the same or related chips.

| Block | PCB v1 | Why |
|---|---|---|
| MCU | ESP32-C6-MINI-1 | Wi-Fi 6 (TWT), BLE, native USB for flashing, LP core |
| Charger | BQ24074 | Power path: on USB the system runs directly from the supply and the cell becomes a UPS. Plus NTC input, safety timer, input over-voltage protection |
| Cell protection | DW01A + FS8205A, PTC fuse | over-charge, over-discharge, over-current/short |
| Reverse polarity | P-MOSFET (DMP2035U) | in case the cell is inserted the wrong way |
| Under-voltage cut-off | voltage supervisor (TPS3840) on the buck-boost's enable | below 3.0 V everything is off, protects the cell during long storage |
| 3.3 V | buck-boost TPS63802 | stable 3.3 V over the whole cell range, also during Wi-Fi current peaks |
| Fuel gauge | MAX17055 with a sense resistor (breadboard: MAX17048) | counts charge instead of guessing from the voltage: state of charge in % + discharge rate → runtime in HA |
| Light sensor | VEML7700 | automatic brightness, night dimming |
| LED driver | 3 × N-MOSFET (AO3400A), PWM via LEDC | SMD LEDs directly on the PCB, two places per chamber, one fitted. The LEDs sit on LP GPIOs so the LP core could blink them in deep sleep |
| LEDs | XINGLIGHT XL-2012 (0805) in red, yellow and green; on the breadboard 5 mm LEDs with ~623 / 590 / 522 nm | single colours like a real traffic light; dimmed in operation |
| E-ink | 1.54″ b/w, 200 × 200, SSD1681: the Waveshare module (V2) on its 8-pin cable | the module brings its own driver circuit, the board only carries the socket |
| USB-C | 5.1 kΩ CC resistors, ESD protection (USBLC6) | charging, permanent power, flashing |
| Buttons | boot, reset, info | info is meant to show battery/IP, long press = setup mode (not in the firmware yet) |

### Battery & safety

The light runs on a single 18650 cell. Use a new cell from a known manufacturer, bought from a seller you trust; the reference build runs on Panasonic cells. The protection circuitry is mandatory, not optional:

| Protection against | Implementation |
|---|---|
| Over-charge | charger IC with proper CC/CV (4.2 V), plus the protection IC as a second line (~4.3 V) |
| Over-discharge | three stages: firmware shuts down at ~3.3 V and shows an empty battery on the e-ink → hardware cut-off at ~3.0 V → protection IC at ~2.5 V |
| Over-current / short | protection IC + resettable fuse (PTC) |
| Temperature | NTC at the cell – charging only between 0 and 50 °C (the charger IC's fixed thresholds) |
| Reverse polarity | P-MOSFET |
| Endless charging | safety timer in the charger IC |

**Cell check before use:**

- Check the wrap, above all at the positive terminal: a damaged wrap is a short-circuit risk, and such a cell does not go into the light.
- No dents, bulges or corrosion.
- Don't charge cells that fell below ~2 V.
- Take a cell out of use for good when it is damaged, swells or gets hot, and hand it in at a battery collection point.
- Only one cell per device (1S1P). No parallel cells with different states of charge.

### Energy budget

An estimate from before the prototype:

| Consumer | Assumption | mAh/day |
|---|---|---|
| Wi-Fi connected + light sleep while you're in the office | 2–5 mA × 10 h | 20–50 |
| LEDs (one chamber, dimmed via light sensor) | 2–8 mA × 10 h | 20–80 |
| Away mode: deep sleep, poll every 2 min | 14 h | 5–20 |
| E-ink, sensors, quiescent currents | – | 1–3 |
| **Total** | | **≈ 45–150** |

With ~2,000 mAh of usable capacity that's **≈ 2–6 weeks** per charge; with what the first full discharge showed (below), **about 3–4 weeks** is the figure to expect. With two cells in rotation (one in the light, one in the charger) a swap takes 30 seconds.

**First measurement** (2026-11-27, breadboard on the cell, [INA228 power logger](docs/breadboard.md#power-logger-ina228)): about 9–10 mA from the cell with Wi-Fi connected and one lamp lit. Over a 10-hour office day that is roughly 100 mAh – inside the estimate.

**First full discharge** (PCB v1, 2026-12-17 to 2026-12-29, holidays included): **12 days** on a worn 3000 mAh cell that took only about 1300 mAh when it was charged again. The light was awake for about 118 hours, at about 7 mA by its fuel gauge, and asleep for about 174. Scaled to a good 3000 mAh cell that is **about 3–4 weeks** – an estimate, until the run is repeated on new cells (Samsung INR18650-35E, 3500 mAh, are ordered).

The Wi-Fi figures are based on [Espressif's measurements](https://docs.espressif.com/projects/esp-idf/en/v6.0/esp32/api-guides/low-power-mode/low-power-mode-wifi.html): around 2–3 mA in light sleep, measured on the classic ESP32 in a shielded room. A real home network will be worse.

**Levers if that's not enough:**

- **LED brightness** is the biggest single item; a dark hallway needs little.
- **Wi-Fi 6 with TWT**, if the router supports it.
- **Longer poll interval** in away mode.
- **Plan B: a USB cable from the basement.** Thanks to the power path the light then runs on the power supply and the cell becomes a UPS – no redesign.

### Manufacturing

- **KiCad**, 4 layers, with a solid ground plane right below the parts – the lesson from the breadboard, where a poor ground contact let the Wi-Fi start reset the chip in a loop. Schematic and layout are generated by scripts from one netlist ([hardware/README.md](hardware/README.md#pcb-v1)).
- **JLCPCB with assembly:** parts from the LCSC catalogue, "basic parts" where possible (extended parts cost a setup fee).
- **Production files from a script** ([`hardware/tools/export_jlc.py`](hardware/tools/export_jlc.py)): Gerber zip, BOM and placement file in JLCPCB's format. They are written to `hardware/production/` and not kept in the repository – the tag `pcb-v1.0-ordered` reproduces what was ordered. Not built in CI yet. The [bill of materials](hardware/README.md#bill-of-materials) for people – every part with its maker, part number and data sheet – is [`hardware/bom.csv`](hardware/bom.csv).
- **Manual work afterwards:** solder the e-paper socket and the 18650 holder (two solder tabs any soldering iron can do – JLCPCB [does not reflow it](hardware/README.md#check-before-ordering)), plug in the e-paper module's cable, insert the cell.
- **Antenna:** keep the ESP32-C6 module area clear: no ground and no cell underneath.
- **Rough costs:** see [Costs](#costs).
- **First came the breadboard prototype** from ready-made modules ([parts list](docs/breadboard.md)). The parts arrive in a few days, the PCB takes weeks. The firmware ran before the PCB existed, and what the breadboard showed went into the schematic.

### Costs

Rough estimate before the schematic, as of 2026-10-29, incl. shipping and 20 % VAT – with the real figures of the first PCB order, which came out about three times the estimate.

**Development up to the first PCB:**

| Item | approx. € |
|---|---|
| Breadboard stage 1 (incl. transparent PETG) | 80–105 |
| Breadboard stage 2 (battery) | 40–55 |
| Shipping (DigiKey free from €75; Amazon) | 15–20 |
| Dark grey/black filament for the enclosure, if not at hand | 20–25 |
| **before ordering the PCB** | **≈ 150–200** |
| first JLCPCB order – estimated for 5 PCBs, 2 assembled, + e-ink panel | 90–130 |
| **first JLCPCB order as invoiced:** PCB v1, 5 boards, 4 of them assembled | **324** |
| cell holders and e-paper sockets to solder by hand, 4 each (reichelt, incl. shipping) | 36 |
| optional: Nordic PPK2 – or an INA228 logger for ~€16 (see [parts list](docs/breadboard.md#power-logger-ina228)) | 114 / 16 |

**PCB v1 as invoiced** (2026-11-27, in € as JLCPCB converted it):

| Item | € |
|---|---|
| 1 bare board (4 layers, ENIG) | 11.19 |
| 4 assembled boards, 61.03 each | 244.13 |
| shipping, DHL Express with duties and taxes prepaid (DDP) | 26.98 |
| discount | −22.35 |
| import taxes + the carrier's disbursement fee | 56.76 + 7.63 |
| **total** | **324.34** |

That is **€81 per assembled board**, and about **€90** with the cell holder (€6.86) and the e-paper socket (€0.38) from reichelt and their shipping. With the e-paper module (~€18) a light's electronics come to roughly €108, before the cable, filament, screws and magnets.

The estimate assumed a simpler board. v1 has 4 layers and ENIG, parts on both sides (JLCPCB's *Standard* assembly), and 27 of its 43 part types were extended ones when it was ordered. Express shipping and import taxes alone are €91.

**Finished light per unit – the estimate of 2026-10-29** (assembled PCB, panel, filament, screws; cell from stock). Not re-quoted with the real BOM; going by v1, the figures are too low:

| JLCPCB order size | PCB per unit | Light in total |
|---|---|---|
| 2 assembled (single build) | ~€45–50 | **~€60–75** |
| 5 assembled (with friends) | ~€25 | **~€40–50** |
| 30+ (group order/kit) | ~€13–15 | **~€25–35** |

At small quantities the fixed costs per order dominate: setup fee, ~$3 per "extended part", shipping, import. The parts themselves cost only ~$10–14 per board.

**Levers:**

- basic instead of extended parts where possible
- drop the fuel gauge (voltage via ADC)
- phototransistor instead of VEML7700
- **Lite variant** without battery: off-the-shelf C6 board + e-ink module + LEDs on a USB power supply, ~€25–35 plus filament, same enclosure
- **"Bring your own lamp"** via HA/Hue needs no hardware at all

## Firmware

**ESP-IDF in C.** Battery operation with a permanent connection needs automatic light sleep and fine control over Wi-Fi power save, which ESPHome can't do. For mains-powered builds there is an [ESPHome example config](firmware/esphome/doormutex-mains.yaml).

**Status:** [`firmware/`](firmware/README.md) runs on the breadboard, on USB (stage 1) and on the cell (stage 2): LEDs with the hub's StVO phases, e-ink sign, light sensor brightness, Wi-Fi/MQTT with a connection watchdog, Improv, console, fuel gauge and charger status, and the light's own device in Home Assistant. It also runs on PCB v1, in two lights since December 2026, with [away mode](firmware/README.md#away-mode) (twelve days on the cell), [updates over the air](firmware/README.md#updates-over-the-air) (download from GitHub's release, refusals and rollback ran) and the "battery empty" shutdown (one cell has run empty and the light came back with USB). Still to do: the info button. In the table, *Active* and *USB* run today.

| Mode | When | Behaviour |
|---|---|---|
| Active | you're in the office | Wi-Fi stays connected (light sleep + power save), permanent MQTT connection → a state change reaches the light in ~1 s |
| Away | the status is `away` (PC locked, outside working hours …) and the light runs on its cell | LEDs off, deep sleep, a look every 2 min (configurable). After unlocking, the light comes back on within that interval. On USB power it stays connected |
| Battery empty | below the cut-off threshold | "battery empty" on the e-ink, then off |
| USB | power supply connected | no power saving needed, the cell is charged or held |

- **LEDs** via LEDC hardware PWM: dimming, blinking, red+yellow. The output keeps running in light sleep (`LEDC_SLEEP_MODE_KEEP_ALIVE`; the right clock source on the C6 is still to be verified). Brightness compensates for the falling cell voltage.
- **E-ink:** shows the frame rendered by the hub (`display` topic or `GET /api/v1/eink.bin` with `If-None-Match`): 200 × 200, rows top to bottom, 25 bytes per row, leftmost pixel in the most significant bit, 1 = white – written as-is into the SSD1681 black/white RAM. The light only refreshes the panel when a new frame arrives (a full refresh, about 1.4 s; partial refresh is not implemented) and draws its battery level into the free corner at the bottom right. It fetches the offline screen (`?screen=offline`) once and keeps it in flash for when the hub is gone.
- **Failsafe:** if the Last Will reports the hub "offline", the connection is down for more than 2 minutes, or the state's `until` is long past without a new state, yellow blinks. (The hub publishes only on change, so an old `updated` alone is fine.) If the connection stays down, a watchdog restarts Wi-Fi after 5 minutes and the chip after 15 minutes (doubling up to 4 h); what it saw comes along in the telemetry afterwards.
- **Telemetry:** battery, charging state, RSSI, firmware. The device announces itself in HA via MQTT discovery.
- **Setup in the browser:** [ESP Web Tools](https://esphome.github.io/esp-web-tools/) flashes over USB-C (Chrome/Edge, Web Serial) and hands over the Wi-Fi credentials via Improv. Then you enter the MQTT broker on the USB console (`set mqtt_url …`) – a device web page may follow. The flasher page is at **[doormutex.org/flash](https://doormutex.org/flash/)**, with the firmware of the latest release for both boards; `idf.py` and `esptool` work as well ([firmware/README.md](firmware/README.md#build)).
- **OTA:** triggered via MQTT (a button in Home Assistant), images from GitHub Releases – one per board, and the light refuses another board's –, automatic rollback if the new firmware never hears from the hub. In use on PCB v1 since 2026-12-16 ([firmware/README.md](firmware/README.md#updates-over-the-air)).

## Enclosure

```
   ┌─────────────┐
   │  ╭───────╮  │  ← visor
   │  │  RED  │  │
   │  ╰───────╯  │
   │  ╭───────╮  │
   │  │YELLOW │  │
   │  ╰───────╯  │
   │  ╭───────╮  │
   │  │ GREEN │  │
   │  ╰───────╯  │
   ├─────────────┤
   │ e-ink sign  │  ← additional sign
   └──────┬──────┘
        USB-C
```

- **Form:** miniature traffic light with three chambers and visors, the e-ink sign below. Dark grey or black like the original.
- **Requirement:** the colour must be recognisable over **5 m** in subdued daylight (indoors, no window nearby).
- **Compact with classic proportions.** The e-ink panel sets the width: 1.54″ is approx. 32 × 37 mm, with a frame that's **~45 mm**. Every chamber is square, and so is the sign – like a real signal head with an additional sign. All dimensions approx.:

  | Part | Size (W × H × D) | Note |
  |---|---|---|
  | Chamber (3×) | 45 × 45 mm | lens Ø ~30 mm, 1–2 LEDs behind it |
  | Sign | 45 × ~50 mm | e-ink 1.54″ |
  | Roof | 45 × ~5 mm | |
  | **Enclosure total** | **~45 × 190 × 38 mm**, ~60 mm deep with visors | one PCB as the back wall, 18650 standing behind it; ~150 g PETG + 45 g cell |

  That was the plan. The model as it is: 45 × 206 × 45 mm for PCB v1 (the sign grew to 66 mm for the e-paper module's cable, and the cell holder needs the depth), 45 × 192 × 45 mm for the breadboard modules.

- **Visibility, calculated:**
  - **Size:** a 30 mm lens at 5 m subtends ~21 arcminutes. A real 200 mm traffic light at 100 m is only ~7. Our light looks three times as large as a real one at 100 metres.
  - **Brightness:** one LED at 5 mA (~0.3–0.5 lm) behind 7 cm² of diffuser gives roughly 100–150 cd/m². That stands out clearly indoors; 20 mA is about four times brighter. One LED per chamber is enough on paper, the light sensor does the rest.
  - **Verification:** the breadboard test with 5 mm LEDs and lens test prints confirms it.
- **Printing:** at ~190–206 mm the enclosure fits the MK3S (250 × 210 mm) in one piece. Visors, lenses, back cover and wall mount are separate parts.
- **PCB as the back wall:** 41 × 191.5 mm in v1, the LEDs sit directly behind the chambers. No cables, no extra boards. Larger than 100 × 100 mm costs only a few dollars more at JLCPCB.
- **Mounting:** at ~200 g adhesive strips hold. On a staircase with kids, screws or cable ties are still the sturdier choice. **Magnets** for steel: in the foot (standing on a steel newel post) and optionally in a side wall (on a steel railing or handrail, at eye level) – details and holding-force estimate in [hardware/README.md](hardware/README.md#magnet-mount).
- **Larger variants** via parameters. With 2.13″ (approx. 59 × 29 mm) the enclosure becomes ~70 mm wide and ~240 mm tall – tight on the MK3S. With 2.9″ (approx. 79 × 37 mm) it becomes ~100 mm wide and ~365 mm tall; it must be split into chambers, and 72 mm lenses need LED rings.
- **Lenses in transparent PETG**, printed as separate flat parts, 1.2 mm thick (the best of 0.8, 1.0 and 1.2 mm in a print test), with a diffuser structure on the inside. Plus:
  - a white reflector cone behind the lens
  - light-tight walls so red doesn't bleed into yellow

  The pattern of the diffuser structure is still to be compared in a test print. No stronger LEDs needed.
- **Optimised for FDM and the Prusa MK3S**, i.e. simple geometry that prints easily:
  - every part has a flat side for the bed and prints **without supports**
  - overhangs at most 45°, bridges at most ~10 mm, horizontal holes as teardrops
  - chamfers instead of fillets at the bed (no elephant-foot issues)
  - wall thicknesses as multiples of the line width (0.45 mm → 1.35 / 1.8 mm)
  - tolerances as parameters, calibrated by a test print: ~0.2 mm for sliding fits, ~0.1 mm for press fits
  - screws (M2.5/M3) into printed bosses or heat-set inserts, otherwise snap fits
  - single extruder: lenses are separate parts, text and logo via colour change at a layer (M600)
- **Back:** battery compartment behind the PCB, USB-C at the bottom (charging in place from a power bank works too), window for the light sensor (breadboard build: in the top wall, facing the room light; PCB build: a pinhole in the front face), buttons behind pin holes. The ESP32-C6 antenna sits at the top edge of the PCB with no cell behind it.
- **Removable wall mount** – a separate plate with
  - keyholes for screws,
  - a smooth surface for removable adhesive strips (tesa Powerstrips, Command),
  - slots for cable ties.

  The light hooks in from above (dovetail + snap) and lifts off for charging or swapping the cell. Optionally a clamp for the stair railing, or **magnets** in the foot and side wall for steel railings (reference setup: a steel newel post at the end of a ~5 m hallway).
- **Parametric with plain OpenSCAD** (no libraries, so the Customizer and the MakerWorld configurator work without setup): scale, display size, mount type and tolerances are adjustable. BOSL2 only if the geometry ever needs it.
- **Model v0, two builds:** [`enclosure/`](enclosure/README.md) holds one model for the ready-made modules of the breadboard (45 × 192 × 45 mm, cell holder and modules on the back cover) and for PCB v1 (the default; 45 × 206 × 45 mm, the board behind the cones). Both have reflector cones with light-tight chamber walls, lenses clamped by the visors, the e-ink window, USB-C at the bottom, a magnet foot and an optional magnet side plate; ~118 g PETG for the breadboard build. CI renders every part to STL and checks for both builds that no part, module or component of the real board overlaps another.
- **Iteration:**
  1. tolerance test print ✅ – the [fit test plate](enclosure/README.md#fit-test) for fits, inserts, screws, magnet pockets and the lens seat; hook-in and snap wait for the wall mount
  2. lens light test – thickness ✅ (1.2 mm), pattern open
  3. enclosure v1 → photos → adjustments
- **Tooling:** a recent OpenSCAD with the Manifold backend (a snapshot/nightly if needed) – renders orders of magnitude faster.

## Security & privacy

- Everything runs locally. The only external connection is the Google Calendar API. A Google sign-in from the web UI also passes through the static relay page on doormutex.org – in your browser; no server there sees the hub or a token.
- The companion only sends yes/no signals and app names, never audio or video.
- Event titles stay in the hub. E-ink, MQTT and HA only see categories such as "meeting".
- One API token per client (companion, widget, Stream Deck, webhooks), stored hashed. A token can be limited to one profile (a teenager's phone); tokens without a profile are admin tokens for all profiles.
- Google refresh tokens are stored encrypted (AES-256-GCM, key from `DOORMUTEX_SECRET_KEY` or a key file kept out of the database backups); the client secret and the tokens never leave the hub – not even during sign-in through the companion.
- MQTT with user and password, TLS optional. Commands on MQTT (HA `select`/`text`) rely on the broker's ACLs.
- Found a vulnerability? [SECURITY.md](SECURITY.md) says how to report it privately.

## Open source

```
doormutex/
├── api/          OpenAPI spec – the contract between all components
├── hub/          Go – rule engine, API, web UI, MQTT, HA discovery, e-ink rendering
├── companion/    Go – Linux daemon: PipeWire, lock, notifications, OAuth
├── plasmoid/     QML – KDE Plasma 6 widget
├── streamdeck/   Stream Deck plugin (Elgato SDK protocol; the Go code is in companion/)
├── firmware/     C – ESP-IDF; esphome/ with an example config for mains-powered builds and the power logger
├── hardware/     KiCad – PCB v1: schematic, layout and production files, generated by the scripts in tools/
├── enclosure/    OpenSCAD – enclosure, magnet foot/side plate, fit test; later the wall mount
├── packaging/    AUR package template, version stamping and third-party licence notices for the releases
└── docs/         guides (breadboard, wiring, calendar, phones, Stream Deck, development setup), images
```

In repositories of their own: the project homepage [doormutex-site](https://github.com/padalton/doormutex-site) (doormutex.org) and the Android app [doormutex-android](https://github.com/padalton/doormutex-android).

- **CI/CD (GitHub Actions):**
  - hub: tests (incl. MQTT integration against a throwaway Mosquitto), lint, Docker build ✅, multi-arch image (amd64/arm64) on GHCR: `:edge` from main, `:X.Y.Z`/`:latest` from release tags ✅
  - releases from a tag `vX.Y.Z` with [GoReleaser](.goreleaser.yaml) ✅: hub and companion for Linux amd64/arm64, companion as `.deb`/`.rpm`/`.pkg.tar.zst`, its window as the same and as an AppImage ([`packaging/window.sh`](packaging/window.sh)), checksums signed keyless (Sigstore) – see [RELEASING.md](RELEASING.md)
  - AUR package [`doormutex-companion-bin`](packaging/aur/) from the release files: the workflow is ready, but the package is **not on the AUR yet**: the AUR has paused the registration of new accounts (as of 2026-12-03), and the release job skips the upload until there is an account with a key
  - widget as `.plasmoid` for the [KDE Store](https://store.kde.org/p/2380911) ✅ (release asset; the upload stays manual)
  - Stream Deck plugin package ✅ (release asset, built on every pull request)
  - firmware: host tests, ESP-IDF build for both boards and a check of the ESPHome config ✅; from 0.4.0 on every release carries the images – per board the app for updates over the air, one merged image for a first flash, and the parts the [web flasher](https://doormutex.org/flash/) writes ([`packaging/firmware.sh`](packaging/firmware.sh)); the site takes them from the release when it is built ✅
  - enclosure: STL for every part, preview images and the collision check for both builds ✅
  - PCB: schematic, layout and production files come from the scripts in [`hardware/tools/`](hardware/tools/), run locally – not in CI yet. The [bill of materials](hardware/bom.csv) is checked against the design ✅
  - licences: `reuse lint` ✅ (and, for `main`, the [REUSE API](https://api.reuse.software/info/github.com/padalton/doormutex) outside this repository), third-party notices match the dependencies ✅
- **Licences** – real open source, and the hardware is certified by the Open Source Hardware Association: version 1.0 of the light is [AT000010](https://certification.oshwa.org/at000010.html) in its directory since 2026-12-17. The [bill of materials](hardware/README.md#bill-of-materials) and the list of [what is open and what is bought](hardware/README.md#what-is-open-and-what-is-bought) are what the certification asks for besides the licences. Per path in [`REUSE.toml`](REUSE.toml), texts in [`LICENSES/`](LICENSES/), checked with `reuse lint`:
  - software and firmware: [Apache-2.0](LICENSES/Apache-2.0.txt)
  - hardware and enclosure: [CERN-OHL-S-2.0](LICENSES/CERN-OHL-S-2.0.txt)
  - docs and photos: [CC BY-SA 4.0](LICENSES/CC-BY-SA-4.0.txt)
- **Third-party licences:** all dependencies so far are permissive (Go modules: BSD-3, MIT/Apache-2.0, Paho under EPL-2.0/EDL-1.0; ESP-IDF: Apache-2.0; KiCad libraries: CC BY-SA with an exception for designs; the enclosure uses no library). Shipping binaries or devices only requires including their notices, and the release files do: every archive and package, the Stream Deck plugin and the container image carry a `LICENSE-THIRD-PARTY.txt` with the licence texts of what is linked into the binaries, written by [`packaging/notices.go`](packaging/notices.go) and checked in CI. To keep it that way: no GPL e-paper drivers (e.g. GxEPD2) in the firmware, and fonts under the OFL.
- **How it is developed:** by a software developer with many years of experience, using AI as a tool – agentic development, not vibe coding. The idea, the feature set and every decision come from a human; the [decision log](#decision-log) records each one with its reason. Tests and CI for every component, the API contract and the data-sheet review of the circuit are part of that.
- **Best practices:** the project holds the [OpenSSF Best Practices badge](https://www.bestpractices.dev/projects/18253) at the *passing* level since 2026-12-16; the entry there answers every criterion with where to find it in this repository.
- **Contributing:** issues and pull requests are welcome – for example a companion for Windows or macOS, which the project does not have. [CONTRIBUTING.md](CONTRIBUTING.md) says how; a vulnerability goes the private way in [SECURITY.md](SECURITY.md).
- **How it differs:** busylights (Luxafor, Kuando), PresenceLight and countless "on air" lamps mostly show "in a call yes/no" at the desk. This one is for the family: a traffic light you can see from a distance, with times, a rule engine with many sources and a failsafe, Linux first, and battery-capable open hardware.

## Roadmap

| Milestone | Content |
|---|---|
| **M0 – software core** | Hub, review rules, profiles + room mode, Google Calendar, web UI, companion, Plasma widget ✅ (#1–#8, landed on `main` with #10). Review decisions: `next_change` override, tentative events, encrypted tokens, sign-in through the companion, English/German, Android guide (#11). A Hue lamp via HA stands in for the light → 1–2 weeks of family testing without new hardware |
| **M1a – breadboard** | [Prototype from ready-made modules](docs/breadboard.md): firmware, LEDs + lens test, e-ink ✅ (stage 1, 2026-11-14), battery operation ✅ (stage 2, 2026-11-27). A first current measurement is done; the first full discharge ran on PCB v1 ([12 days on a worn cell](#energy-budget)) |
| **M1b – PCB + enclosure v1** | KiCad schematic + layout + review ✅, JLCPCB order ✅ (2026-11-27), tolerance test print ✅, [bring-up](hardware/README.md#bring-up-of-the-first-board) and the first light in its printed enclosure ✅ (2026-12-15). Open: the runtime on a good cell, more light for the light sensor, a second print with the corrected screw holes |
| **M2 – polish** | current measurement and optimisation (light sleep, away mode, TWT), e-ink layouts ✅, Stream Deck plugin ✅, web flasher ✅, OTA ✅ |
| **M3 – release** | CI ✅, KDE Store ✅, Docker image ✅, releases with packages ✅, OSHWA certification ✅ ([AT000010](https://certification.oshwa.org/at000010.html), 2026-12-17); open: AUR (waits for its registration to reopen), Printables/MakerWorld |

## Open questions

1. **Railing for the magnet mount:** is the steel magnetic (a fridge magnet sticks)? Stainless steel railings often aren't. Profile and size of the newel post and the handrail (round/square, mm) – the foot and the side wall follow their shape.
2. **Warning patterns:** red/yellow alternating for "last call from yellow" and StVO timing – check on the breadboard whether they read well from the end of the hallway.
3. **Wi-Fi:** which access point will the light use? TWT needs Wi-Fi 6 (see [hardware/README.md](hardware/README.md#wi-fi-unifi)).
4. **LED balance on the PCB:** on the breadboard the Würth yellow gives a third of the red and a sixth of the green at the same current (datasheets: 1500 / 5000 / 10000 mcd); 47 Ω and per-colour levels even it out. PCB v1 carries the **XINGLIGHT XL-2012** (0805, 120°): red `XL-2012SURC-FJ` (C7371909) and yellow `XL-2012UYC-FJ` (C7371908) 240–600 mcd, green `XL-2012UGC` (C965815) 300–800 mcd at 20 mA, green V<sub>F</sub> max 3.4 V – about 1 : 1 : 1.3 on paper. (The other candidate, Everlight 67-21, is closer at 1 : 1 : 1.1, but its green needs up to 4.3 V forward voltage, too much straight from the cell.) The spread within one type is up to ~2.5×, and JLCPCB places whatever bin is on the reel – so how even the three look is open until the boards are here. The per-colour levels stay in the firmware; making them settable from Home Assistant is still to do.

Answered since: the project domain and homepage (doormutex.org, see [Google sign-in for self-hosters](#google-sign-in-for-self-hosters)).

## Risks

| Risk | Mitigation |
|---|---|
| Real battery life (home network broadcasts, LED brightness) | measure early on the dev board; plan B (USB) is built in |
| LEDC output in light sleep on the C6 | verify early; fallback: LED driver IC with its own PWM |
| Damaged or counterfeit cells | new cells from a known manufacturer and a seller you trust; check every cell before use ([Battery & safety](#battery--safety)) |
| False alarms from microphone detection | ignore list, and `doormutex-companion apps` to exclude an app's microphone; a "wrong detection" action in the notification is planned |
| Google OAuth is fiddly | [step-by-step guide](docs/google-calendar.md); sign-in from the web UI; the iCal address as a fallback is planned |
| Parts not available at JLCPCB/LCSC | note alternatives in the schematic |
| Plugin doesn't run cleanly in OpenDeck | it does, on a Stream Deck XL; the Windows and macOS builds for Elgato's app are untested |
| Work Google Workspace blocks third-party OAuth apps | not an issue in the reference setup (the owner is the Workspace admin); for others: mirroring script with kind marks (see Google Calendar) or, once built, the iCal address |
| Selling hardware later (e.g. Kickstarter) | open licences allow it. The real effort is regulatory: CE (EMC, Radio Equipment Directive incl. its cybersecurity requirements for connected devices), RoHS, WEEE and battery registration, new certified cells, UN 38.3 for shipping. A USB-powered variant without battery avoids a large part of it. A DIY kit is no way around it – kits sold to consumers count as products too. What works without CE: bare PCBs, or buyers ordering assembled boards from the published files at JLCPCB themselves (built for own use) |

## Decision log

| Date | Decision | Reason |
|---|---|---|
| 2026-10-27 | Project start as a brainstorm | – |
| 2026-10-28 | One light at the top of the stairs instead of two | that's where the decision is made |
| 2026-10-28 | Wi-Fi + MQTT instead of ESP-NOW/Thread | Wi-Fi is good everywhere, broker and HA exist |
| 2026-10-28 | LEDs stay on while you're in the office; no motion sensor | visible from the hallway |
| 2026-10-28 | E-ink with absolute times instead of an LED countdown | power; no sensor needed |
| 2026-10-28 | 18650 cell + USB-C with power path | cells at hand; plan B permanent power without redesign |
| 2026-10-28 | No knock button, no dedicated control desk | WhatsApp; Stream Deck + widget |
| 2026-10-28 | HA: entities + triggers only | everyone builds their own automations |
| 2026-10-28 | Claude Code hooks only optional | unreliable as a work signal |
| 2026-10-28 | Assembled PCB (JLCPCB), enclosure in OpenSCAD | no SMD soldering possible; preference |
| 2026-10-28 | Go (hub/companion), C/ESP-IDF (firmware) | single binary + Docker; full control over power saving |
| 2026-10-29 | Lenses in transparent PETG | looks most real, little light loss |
| 2026-10-29 | Enclosure only slightly larger than the electronics, optimised for FDM | compact, easy to print, simple geometry |
| 2026-10-29 | First prototype on a breadboard, PCB afterwards | modules arrive in days, the PCB in weeks; measurements feed the schematic |
| 2026-10-29 | Google: project homepage with its own domain; first an own client, later a shared verified project client (companion loopback + redirect relay à la Home Assistant) | Google requires homepage, privacy policy and terms to publish; in Testing tokens expire after 7 days |
| 2026-10-29 | Project homepage on GitHub Pages, no backend (hosting changed below) | OAuth branding, docs, web flasher, redirect relay |
| 2026-10-30 | Homepage as a Hugo site in its own repository [doormutex-site](https://github.com/padalton/doormutex-site), hosted on Cloudflare Pages at doormutex.org; still static, no backend | its strict Content Security Policy and the other response headers come from a `_headers` file |
| 2026-10-29 | E-ink 1.54″ instead of 2.9″, compact light ~45 × 190 mm | 5 m recognition works with 30 mm lenses; prints in one piece, one LED per chamber, one PCB; cheaper. (Briefly considered: a large 100 × 365 mm light with 2.9″ – three print parts, LED rings, more power) |
| 2026-10-29 | Repo public from day one | people should be able to follow the project as it grows |
| 2026-10-29 | Everything on GitHub in English | open source / open hardware for an international audience |
| 2026-10-29 | Hub: SSE instead of WebSocket for live updates | one-way stream is enough, works through every proxy, trivial in QML/TypeScript/curl |
| 2026-10-29 | Hub: pure-Go SQLite (modernc), distroless static image (~26 MB) | no cgo, easy multi-arch builds |
| 2026-10-29 | Hub: API tokens created via CLI (`doormutex-hub token create`), stored as SHA-256 | no default password; tokens are 256-bit random |
| 2026-10-29 | Hub: unknown slot ends stay `null` (call without calendar entry, locked screen); a call during a calendar meeting is assumed to end with the meeting | honest instead of guessed times on the e-ink and in HA |
| 2026-10-29 | Hub: unclassified calendar events count as `dnd` by default (superseded below) | mirrored events lose attendees; red is the safer guess |
| 2026-10-29 | Hub: last call only from green, ending soon only if yellow or green follows (last call extended below) | follows the StVO meaning (red+yellow → green is coming) |
| 2026-10-29 | Hub: override and focus timer replace each other | one manual source at a time is easier to understand |
| 2026-10-29 | Hub: HA device-based discovery with `default_entity_id`; battery/charging come from the light itself | stable entity IDs; each device announces what it measures |
| 2026-10-29 | Hub: e-ink rendering not part of M0, `display` topic reserved | the display (1.54″) and firmware come later |
| 2026-10-29 | Review: microphone/camera beat everything, including a manual override | spontaneous Slack/Teams calls must turn red at once |
| 2026-10-29 | Review: locking the PC beats override and calendar → off; the override isn't cleared | a nerd only locks the PC when leaving the desk |
| 2026-10-29 | Review: the companion signs off on shutdown/suspend/lock; silence without goodbye = fault (yellow blinks) until end of work day | blinking yellow means "out of order" in the StVO; a PC that is off is normal |
| 2026-10-29 | Review: phases use StVO timing by default, a switch per phase gives a lead time (e.g. 3/5 min) | authentic by default, useful as a warning when wanted |
| 2026-10-29 | Review: last call from yellow = red/yellow alternating | the StVO has nothing for it; blinking yellow is the fault |
| 2026-10-29 | Review: several Google accounts per profile (private + work); the HubSpot mirroring script stays and marks its copies, the hub ignores them | conference data and event types arrive intact; no double events |
| 2026-10-29 | Review: event kinds → light, editable in the web UI. Defaults: video call (Meet, Zoom, Teams …) red, focus time yellow, timed OOO red, all-day OOO day off, other events yellow | private appointments are blocked as OOO in the work calendar; phone calls aren't visible to the companion |
| 2026-10-29 | Review: holidays only remove working hours; calendar events still count | holiday workers and self-employed |
| 2026-10-29 | Review: focus timer renamed to pomodoro, work phase red | avoids confusion with Google focus time (yellow) |
| 2026-10-29 | Review: companion required by default; profiles can run without it, controlled via phone, web UI or HA | the office needs the companion; other rooms don't |
| 2026-10-29 | Review: profiles and room mode (teenager, parents); phone via web app + Apple Shortcuts, no native app | no Apple developer account; voice via HA → Alexa/Google Home |
| 2026-10-29 | Goal for the licence: no commercial redistribution by others (superseded below) | keeps the option to sell it later |
| 2026-10-29 | Licence: real open source (OSI + OSHWA) after all; selling it yourself stays possible | OSHWA certification is worth more for marketing than a non-commercial clause |
| 2026-10-29 | Overlapping calendar events: the strictest status wins | the M0 engine lets the latest start win, so a yellow event could interrupt a red meeting |
| 2026-10-29 | Licences confirmed: Apache-2.0 (software, firmware), CERN-OHL-S-2.0 (hardware, enclosure), CC BY-SA 4.0 (docs); REUSE-compliant | real open source, OSHWA certification for marketing |
| 2026-10-29 | Matter over Wi-Fi as an additional interface, uncertified and without the logo | Apple Home, Google Home and Alexa without HA; certification is expensive |
| 2026-10-29 | mDNS name `doormutex[-<name>].local` | English project name, several lights per network |
| 2026-10-29 | Project renamed from the working title office-traffic-light to **DoorMutex** | the old name already existed on GitHub and was too narrow for room mode; a mutex lets only one into the critical section |
| 2026-10-30 | Implemented the review rules in the hub (PR m1-rules). Fault is reported as status `away` with phase `fault`; calendar kind `meeting` became `video_call` | `away` keeps HA automations simple (nobody to disturb is known); the kind name matches the README table |
| 2026-10-30 | Profiles: one service per profile, profile chosen by the token or `?profile=`; MQTT topics and HA devices per profile (`doormutex/<profile>/…`, `sensor.doormutex_<profile>_…`); HA control via `select` (indefinite override – refined below, `auto` clears) and `text` (message) | the same client works for every profile; a teenager's token can't touch the office |
| 2026-10-30 | Google Calendar: own HTTP client against the Calendar API (no Google SDK), `x/oauth2` with PKCE; scope `calendar.events.readonly`; titles are not even requested; login via loopback or pasting the redirect address; accounts fail independently (last good events are kept) | small dependency footprint, testable with `httptest`; works when the hub runs in Docker on another machine |
| 2026-10-30 | Web UI: plain HTML/CSS/JS embedded with `go:embed`, no npm, strict CSP, service worker never caches the API; runtime settings (light per event kind, phase timing) saved in the hub and override the config | nothing to build or install, nothing loaded from outside the hub; the settings belong where people change them |
| 2026-10-30 | Companion: separate Go module, polls `pw-dump` every 2 s instead of a PipeWire client library, camera also via `/proc/*/fd`, logind via D-Bus (`godbus`), heartbeat on change and every 30 s | no cgo, no PipeWire headers; `pw-dump` costs a few milliseconds; V4L2 apps (Zoom, Chrome) don't show up in PipeWire |
| 2026-10-30 | Plasma widget: plain QML with `XMLHttpRequest`, reads the SSE stream from a streaming request and polls as a fallback; token in the Plasma config | no compiled plugin, installs with `kpackagetool6`; KWallet decided against (below) |
| 2026-10-30 | Confirmed: a fault is `status: away` + `phase: fault` (no fifth status); red+yellow 2 s; amber (3 s yellow) also in lead-time mode, after the lead-time warning | review of the overnight report |
| 2026-10-30 | New override mode `next_change`: ends as soon as the automatic status changes. HA's `select` uses it when the profile requires the companion; without the companion (HA-only, room mode) HA or the web UI is in charge and the status stays until changed | with the companion the PC knows best; HA should only bridge until the next real change |
| 2026-10-30 | MQTT commands rely on the broker's ACLs – fine for now | the broker is in the home network and needs a login |
| 2026-10-30 | Room mode without a homelab: keep it simple for now – no hosted service, no HA add-on; the hub is needed | revisit with the firmware (standalone web UI on the light) |
| 2026-10-30 | Google: 7-day token expiry in "Testing" accepted until the project homepage exists; refresh tokens encrypted at rest (AES-256-GCM) | security matters for open source; a database backup alone doesn't reveal the tokens |
| 2026-10-30 | Google sign-in through the companion with a loopback redirect, no pasting: the hub keeps verifier, secret and token, the companion only relays the code; `doormutex-hub google login` stays for headless set-ups | the browser runs on the desktop, the hub in Docker elsewhere |
| 2026-10-30 | Tentative invitations ("maybe", not answered) are yellow by default, whatever the kind; setting: a status, like the kind, or ignore | a maybe isn't a commitment – but it isn't free time either |
| 2026-10-30 | Pomodoro work phase red by default, yellow as a setting (web UI) and per start (widget) | flexible without changing the default |
| 2026-10-30 | Profile-scoped tokens may change their own profile's settings; tokens without a profile are admin tokens for all profiles | the teenager configures their own light, never the office |
| 2026-10-30 | Widget token in the Plasma config like other widgets, no KWallet | simple; the token only controls the light |
| 2026-10-30 | Languages: English primary, German maintained; JSON catalogs (web app, companion) and gettext (widget), Weblate-ready; community translations via pull requests ([TRANSLATING.md](TRANSLATING.md)) | most of the family speaks German; the formats work with Weblate when needed |
| 2026-10-30 | Android first-class next to the iPhone, still without a native app: installable web app (needs HTTPS → reverse proxy) with app shortcuts, HTTP Shortcuts for widgets and Quick Settings tiles, MacroDroid/Tasker for Do Not Disturb, voice via HA | most of the family uses Android; no store, nothing per platform to maintain |
| 2026-10-30 | Mounting by magnets for steel: in the foot (newel post) and optionally a side wall (railing, eye level); anti-slip pad, fall protection | the reference spot is a steel stair-railing post at the end of a ~5 m hallway |
| 2026-10-30 | E-ink 1.54″ only needs to be readable right in front of the light | the colour is read from 5 m, the text up close |
| 2026-10-30 | Reference cells: Panasonic 18650 | protection circuitry is mandatory for every cell |
| 2026-10-30 | Packaging in layers: GoReleaser builds the GitHub releases (archives, `.deb`/`.rpm`/`.pkg.tar.zst`, `.plasmoid`, signed checksums); the AUR package `doormutex-companion-bin` only downloads those files; the widget goes to the KDE Store as the release's `.plasmoid` | one build for every distribution, Arch/CachyOS users get updates through their AUR helper, Plasma users through Discover; the AUR and the store add almost no work per release |
| 2026-10-30 | Companion CLI controls (`set`, `status`, `pomodoro`); Stream Deck plugin stays Elgato SDK (OpenDeck on Linux), run-command keys until then | shortcuts and Stream Deck work today without a plugin; one plugin codebase for every OS |
| 2026-10-30 | E-ink rendered by the hub in pure Go (embedded Go fonts, BSD-3-Clause; no system fonts, no grey levels): status word + symbol, until when, reason or message, next free time, time of the last change, battery; golden-image tests | deterministic frames → the ETag only changes with the content and the panel isn't refreshed for nothing; the light stays dumb |
| 2026-10-30 | E-ink frame format: 5000 bytes in the SSD1681 black/white RAM layout (MSB = left, 1 = white); `GET /api/v1/eink.bin` with ETag and retained on `doormutex/<profile>/display` (no longer reserved); PNG preview for the web UI | the firmware writes it to the panel as-is; HTTP for polling in away mode, MQTT in active mode |
| 2026-10-30 | Battery on the e-ink: the light draws it itself into the free bottom-right corner of MQTT frames; HTTP also takes a `battery` parameter (preview) | the hub only knows the battery from telemetry; a level change shouldn't need a new frame from the hub |
| 2026-10-30 | Footer time = when the content last changed, no 15-minute "last updated" refresh; the hub's own outage is shown by an offline screen the light keeps in flash | a frame changing every 15 min costs refreshes; the light knows best when it lost the hub |
| 2026-10-30 | E-ink language per profile (`eink_language`, English default, German); the sign uses the web UI's words ("Do not disturb", "Bitte nicht stören"), wrapped in the header | the sign has no browser to ask; same words on the light, the phone and the widget |
| 2026-10-30 | Firmware skeleton: ESP-IDF v5.5, pure-C core (`dm_core`) unit-tested on the host, IDF components for LEDs, network, setup, power, e-ink; CI builds esp32c6 in the `espressif/idf` container | logic testable without hardware; the breadboard only has to prove the drivers |
| 2026-10-30 | Light failsafe: hub Last Will, connection down > 2 min, or `until` > 2 min past without a new state → yellow blinks; an old `updated` alone is no fault | the hub publishes only on change, but always when `until` is reached |
| 2026-10-30 | Setup: Improv over USB (ESP Web Tools) for Wi-Fi, a text console on the same port for MQTT/profile; settings in NVS | no device web page needed for the first version; works from any serial terminal |
| 2026-10-30 | The light is its own HA device (battery, voltage, charging, USB, signal, fault, identify/restart), linked to its profile's hub device; entity IDs `doormutex_<profile>_…` | several lights (office, teen) don't collide |
| 2026-10-30 | Breadboard pins: LEDs on GPIO 2/3/6 (LP GPIOs), I²C 22/23, e-ink 18–21/10/11; strapping pins and 0/1 (32 kHz crystal) kept free – to be verified | first assignment for the prototype, lands in the schematic afterwards |
| 2026-10-30 | ESPHome example for mains-powered builds: same topics, patterns and failsafe | the easy path for anyone without a battery |
| 2026-10-30 | Enclosure v0 for the breadboard modules in plain OpenSCAD (no BOSL2), Manifold backend; CI renders all parts in a pinned `openscad/openscad` container and fails on warnings or overlapping parts/modules | no library to install for the Customizer/MakerWorld; the fit check catches parameter changes that make parts collide |
| 2026-10-30 | Enclosure v0 details: 45 mm deep (modules), lenses flush in a seat and clamped by the visor ring (filament dowels), corner ribs take every screw (cover, foot, side plate), embedded magnets via print pause by default, light-sensor window in the top wall | supports-free printing and few parts; the sensor should see the room light, not the wall behind the light |
| 2026-11-02 | Breadboard order: DigiKey for the electronics, Opencircuit (NL) for buck-boost/holders/protection, Amazon.de (Waveshare) for the e-paper module and the enclosure bits; IRLB3813PBF replaces the obsolete IRLB8721PBF | no single EU shop had everything in stock; DigiKey ships DDP in ~2 days; Botland sells to private customers only in PL/DE |
| 2026-11-02 | No affiliate links in the repository or on the website; shop links are plain product links | a few euros per build are not worth a commercial imprint (full address) and would blur "no tracking, no ads" |
| 2026-11-04 | Hub: token roles `full` / `read` and profile lists; tokens also from the web UI with a QR code for pairing a phone | a phone that only shows the light shouldn't hold a key that can switch it ([#27](https://github.com/padalton/doormutex/issues/27)) |
| 2026-11-04 | A native Android app after all, for home-screen widgets: its own repository [doormutex-android](https://github.com/padalton/doormutex-android), read-only by default, paired by QR code, no Play Services, nothing leaves the home network. The web app and the shortcut guides stay | a glance at the home screen instead of opening a web app – a widget is what a web app can't offer ([#28](https://github.com/padalton/doormutex/issues/28)) |
| 2026-11-15 | Stream Deck plugin as a native Go binary speaking the Elgato SDK's WebSocket protocol, in the companion's module (`CodePaths` per platform), instead of TypeScript/Node.js | the OpenDeck Flatpak has no Node.js; one binary per platform still runs in Elgato's app; reuses the companion's hub client; keys drawn in Go, no assets to keep in sync |
| 2026-11-16 | The timeline reports `calendar_problem` (`login_expired`, `not_connected`, `unavailable`), also to read-only tokens; the web UI and the Android app warn in the day view. Stage 1 starts: doormutex.org gets terms of service so the reference build's OAuth client can be published | both accounts of the reference build hit the 7-day expiry unnoticed – without a calendar the day just looked free. A one-word summary reveals nothing about the accounts |
| 2026-11-16 | Google sign-in from the web UI through the redirect relay `https://doormutex.org/oauth/` with an optional second OAuth client ("web application"); each stored token records the client that issued it | the family's hub has no public address, and re-authenticating should not need the desktop companion; Google allows a desktop client only loopback redirects, and a refresh token only works with its own client |
| 2026-11-17 | Stage 2 parts from Amazon.de: TP4056 modules with DW01A + 8205A protection (only the protection is used) with 18650 holders, and a TPS63020 buck-boost module set to 3.3 V by solder jumper; the Opencircuit parts (Pololu S7V8F3, SparkFun holders) stay as the optional alternative | the Opencircuit order sat on backorder for over two weeks; the Amazon parts arrive in 2–4 days, and the TPS63020 is from the same TI family as the PCB's TPS63802 |
| 2026-11-23 | Connection watchdog on the light: restart Wi-Fi after 5 min offline, the chip after 15 min (doubling up to 4 h); the reset reason and the outage it saw go into the telemetry (`reset`, `outage`) | after an 11-minute network outage the breadboard light stayed disconnected for a day, blinking yellow while the hub was long back. The failsafe showed it correctly but nothing fixed it, and the cause was lost because opening the serial port reset the chip |
| 2026-11-27 | PCB v1 schematic and layout from one netlist (`hardware/tools/design.py`), JLCPCB parts imported by LCSC number (easyeda2kicad), routed with Freerouting; 4 layers, both sides assembled. Enclosure gets a PCB build: board behind the cones, sign 66 mm, e-paper module upside down | scripts make every step repeatable and reviewable as text; the ground plane is the lesson from the breadboard's reset loop; SMD LEDs on the front so nothing needs SMD soldering; the e-paper cable needs a straight path from the module's plug to the board |
| 2026-11-27 | Stage 2 runs on the breadboard: TP4056 protection, bq24074, MAX17048 and TPS63020 on an 18650; firmware with CHG/PGOOD pins and LED reference 5000 mV. Yellow LED on 47 Ω plus per-colour levels (74 / 100 / 53 %), `lamps` console command to balance them. INA228 power logger on the spare DevKit with ESPHome instead of our own firmware | the light draws ~10 mA from the cell with Wi-Fi up and one lamp lit. Two lessons for the schematic: a poor ground contact let the Wi-Fi start (300–500 mA) reset the ESP32-C6 in a loop – the PCB needs a solid ground plane and a bulk capacitor at the module; and LEDs of one series can still be far apart in brightness. ESPHome already supports the INA228 including its charge and energy counters |
| 2026-11-27 | Google: the reference build's OAuth client is published ("In production"), verification of the scope `calendar.events.readonly` is submitted | ends the 7-day expiry of the refresh tokens (stage 1); the verification takes away the warning at sign-in and the 100-user cap, and the shared project client (stage 2) needs it |
| 2026-12-03 | Google has verified the OAuth client: branding and data access | stage 1 is complete; with justification, demo video, homepage, privacy policy and terms in place it took Google less than a week |
| 2026-12-03 | The name is written **DoorMutex** – camel case – in texts and user interfaces. Lower case stays where it is an identifier: domain, repository, package and binary names, commands, MQTT topics, entity IDs. The copper wordmark on PCB v1 stays as it was ordered | two words joined into one; one spelling everywhere also helps people and search engines recognise it |
| 2026-11-27 | PCB v1 reviewed against the data sheets before the first order ([findings](hardware/README.md#review-before-the-first-order)): placement file with JLCPCB's bottom-side rotations and pad centres; the paths that carry current laid by hand on the outer layers and checked by a script (`check_power.py`); ground plane on the inner layer next to the parts; top-view light sensor; green LED on 100 Ω; the enclosure's collision check runs against every part of the real board | an autorouter connects everything but knows nothing about amps: 3.3 V reached the ESP32 through 0.37 Ω. And a position file in KiCad's convention would have had JLCPCB place every IC on the back turned by 180° |
| 2026-11-30 | PCB v1 ordered at JLCPCB on 2026-11-27 (tag `pcb-v1.0-ordered`): five boards, four assembled. The 18650 holder is soldered by hand – JLCPCB left it off the boards, it does not go through their 240 °C reflow ([details](hardware/README.md#check-before-ordering)) | the other way out, low-temperature solder paste for the whole board, costs more and weakens every joint, also those of the USB socket and the buttons; two solder tabs are less work than the e-paper socket, which is soldered by hand anyway |
| 2026-12-06 | Cell guidance: a new 18650 cell from a known manufacturer, bought from a seller you trust; the hardware and breadboard guides carry a safety note | the cell is the one part of the build that can hurt someone, so the guides and the [terms](https://doormutex.org/terms/) of the homepage say the same thing |
| 2026-12-06 | Release files carry the licences of their dependencies: one `LICENSE-THIRD-PARTY.txt` per Go module, written by `packaging/notices.go` from what the release binaries link, kept in the repository and checked in CI | the BSD, MIT and Apache licences ask for their text with every binary; with the file in the repository, a pull request that changes a dependency shows the licence it brings |
| 2026-12-06 | Enclosure, after the first slicer check: foot and side plate print with the shell side on the bed; the lens seat ends in a 45° cone instead of a flat ledge; in the PCB build the foot's tie groove lies behind the screws | contact face down, only the 0.5 mm rim of the pad recess touched the bed; the ledge of the lens seat needed supports in the fit test; the groove ran through both screw holes, a bridge with a hole in it and 1.15 mm of plate under the screw heads |
| 2026-12-06 | Magnets: Ø 15 × 3 mm N52 discs in the foot and the side plate, instead of Ø 12 × 3 mm N45. The foot's magnets move forward and outward | the smaller discs felt too weak; at their old place the pockets reached the USB slot of the PCB build |
| 2026-12-07 | Enclosure: the display window moves 3.2 mm along the module towards its plug (up in the PCB build, down in the breadboard build); the standoffs stay | held behind the first print, the module's holes fit but the window cut off the footer: the panel's active area is not centred on the Waveshare module's board. Measured on photos of the module, between 2.9 and 3.4 mm |
| 2026-12-07 | Enclosure: no chamfer around the back face; all other outer edges keep theirs | in the first print the back cover's corners came out badly and lifted: it prints with that face on the bed, and its screw holes sit in the corners, right at the chamfer. The other parts printed cleanly with their chamfers |
| 2026-12-10 | Enclosure: the visors' dowel holes go through the front wall; the visor ring still covers them | the first print fits (lenses, display window), but blind holes leave only the dowels to hold a visor. Open holes let a dowel be pushed out again and leave room to try glue or a screw from inside |
| 2026-12-10 | Enclosure: the modules' dimensions are measured values or come from their makers' drawings; the breadboard build's back cover is laid out again – DevKit lips at the top corners with the antenna between them, the upper posts on the module's shield can, pin holes and USB-C slot moved, the charger on Adafruit's hole pattern above the antenna | measuring the parts and reading Espressif's drawing and Adafruit's board file showed the first layout's guesses wrong: the antenna reaches 6.35 mm past the DevKit's edge, where the snap lip stood; BOOT and RESET sit 12.75 mm above the bottom edge, not 4; the charger is 33 mm wide, not 28. The PCB build's shell stays as printed: the e-paper module's holes and the window were right, and the dowels hold the visors |
| 2026-12-10 | Firmware for PCB v1, before the boards are here: the board's pins and parts in a defaults file of their own (`sdkconfig.defaults.pcb`), a MAX17055 driver next to the MAX17048's with the build saying which, the LEDs' supply following SYS, charging read from the cell's current, and the battery-empty shutdown (sign, MQTT `offline`, deep sleep; awake on a timer, the INFO button or the fuel gauge's alert) | the list in the hardware guide can be worked off without the board, so bring-up starts with firmware that at least builds and whose arithmetic is tested. The shutdown only acts where the charger's PGOOD is wired and never under a computer's USB: a breadboard without that pin cannot tell cell from supply, and deep sleep would take the console away |
| 2026-12-15 | The first PCB v1 is brought up and built into the first print: the first light, in use on the stair railing. Results in the [hardware guide](hardware/README.md#bring-up-of-the-first-board) | everything that was checked on the board worked without a change to it; the open points (battery life, empty cell, light sensor) need the light in use, not the bench |
| 2026-12-15 | Firmware: how far the light sensor may dim the lamps is a build setting (a quarter of the brightness setting by default); PCB v1 dims to 60 % at most and takes a factor of 25 for the sensor's pinhole. The first light runs at a brightness setting of 100 | in the enclosure the sensor reads about 1 lx where it read 30 lx open, and one SMD LED per lamp behind the lens was far too dim at what the firmware made of that. The factor is a rough figure; a wider hole or a light guide is still to try |
| 2026-12-15 | Enclosure: the e-ink screws' holes end 0.6 mm before the front face (3.2 mm deep) and a printed washer goes under screws that are still too long; the cover screws' holes go on below the heat-set inserts to 9 mm; the board goes in USB-C end first | assembling the first light: M2 × 6 screws stood on the bottom of their holes and left the module loose, M3 × 10 stood 3 mm proud of the cover, and the board only goes in at an angle with its socket first |
| 2026-12-15 | Firmware: away mode is a deep sleep with a look every two minutes (`away_poll`), on the cell only and only while the hub says `away` with nothing wrong; the light leaves the broker quietly and stays `online`, and after three looks without the hub's state it stays awake and blinks yellow | holding the Wi-Fi connection through the 14 hours nobody is in the office is the largest item left in the energy budget. The sign's picture and the access point are kept in RTC memory, so a look neither refreshes the panel nor scans all channels |
| 2026-12-15 | Firmware: updates over the air – `ota` fetches the release's image for the light's own board (`doormutex-firmware-<board>.bin`, no version in the name, so `releases/latest/download/…` works); the board is part of every image's project name and an image for another board is refused; releases carry the images, built by `packaging/firmware.sh` and covered by the signed checksums | a breadboard image on a PCB would connect, be confirmed by the hub's first state and then run with the wrong fuel gauge and LED supply – the rollback does not catch that |
| 2026-12-16 | Prepared for the OSHWA certification: a bill of materials for PCB v1 in the repository ([`hardware/bom.csv`](hardware/bom.csv)), written from the design and checked in CI, and a list of what is open and what is bought, with a data sheet for every bought part. The firmware counts as Apache-2.0 software although ESP-IDF's radio libraries come compiled | OSHWA asks for a public bill of materials and for telling the open parts from the others; the order's BOM was only ever written to a folder git ignores. The radio libraries are Espressif's, outside this project's control, and carry the Apache-2.0 licence themselves; the registry has boards with the same module family (BG000116, US002670 with an ESP32-C6) whose software is entered as GPL or MIT |
| 2026-12-16 | A security policy ([SECURITY.md](SECURITY.md): reports through GitHub's private vulnerability reporting, an answer within 14 days) and a contributing guide ([CONTRIBUTING.md](CONTRIBUTING.md)) | what a stranger needs to report a hole or send a change was spread over the README or missing; the OpenSSF Best Practices badge asks for both |
| 2026-12-16 | The project is entered at OpenSSF Best Practices and holds the *passing* badge ([project 18253](https://www.bestpractices.dev/projects/18253)); the badge is at the top of this README. The Scorecard is left out | the criteria are a checklist somebody else wrote, and going through it found two gaps (the release notes, the two guides); the badge says so to someone who does not read this far. A Scorecard rates things a one-person project cannot have, such as reviews by a second person |
| 2026-12-16 | The repository is registered at the REUSE API, which lints `main` itself; its badge is at the top of this README | “REUSE-compliant” was a claim only this repository’s own CI backed; now somebody else checks it and shows the result |
| 2026-12-16 | The OSHWA application for PCB v1 is filed; nothing in the repository carries the certification mark before OSHWA has answered with a number | the mark and the number belong to a certified design, and the review takes up to two weeks |
| 2026-12-16 | Badges at the top of this README: CI on `main`, the newest release, the two that others award (OpenSSF Best Practices, REUSE) and one per licence | a reader sees in one line whether it builds, what the current version is and under which licences it comes, without scrolling to the open-source section; the CI badge is the live state and is allowed to be red |
| 2026-12-17 | The light is certified open source hardware: OSHWA lists version 1.0 as [AT000010](https://certification.oshwa.org/at000010.html). The certification mark is in this README, in the [hardware README](hardware/README.md#licence) and on doormutex.org – as a file of the repository ([`docs/images/oshwa-AT000010.svg`](docs/images/oshwa-AT000010.svg), and one in white for dark backgrounds), made from OSHWA's template with the number drawn as outlines. The five boards of November 2026 do not carry the mark, and a changed board is registered anew before it does | the template embeds its font, which neither GitHub nor the website's content security policy loads; as outlines the mark looks the same everywhere. The boards were ordered before there was a number, and OSHWA asks for a registration per version |
| 2026-12-17 | Board: the generator prints OSHWA's certification mark with the revision's number on the back, right of the title block – OSHWA's own KiCad footprint, kept in `hardware/lib/oshwa.pretty/`, the number from `OSHWA_UIDS` in `gen_pcb.py`. v1.0 stays as it was ordered, without the mark; `export_jlc.py` writes no order for a revision that has no entry there | the next board is to carry the mark, and its number only exists once that revision is registered. The order step is where forgetting it would cost a batch of boards; a fork enters `None`, because the number is not its own |
| 2026-12-30 | Companion: one general setting, `on_status`, runs a command of the user's when the status changes; a hub that has not answered for 30 s counts as `default` | the first use is a PC whose lights glow red with the light (OpenRGB). A command keeps vendor code out of the companion and serves other uses too; it is started without a shell and gets nothing from the hub, so no calendar text can end up in it |
| 2026-12-30 | The battery life is given as 3–4 weeks per charge, marked as an estimate, until new cells have been measured | the one full discharge so far, 12 days, was on a cell that holds less than half of its label; quoting it as the light's runtime would be as wrong as quoting the best case of the budget |
| 2026-12-30 | Firmware: when the charger has finished, the light tells the MAX17055 that what is in the cell is all it holds; FullSOCThr is set to 80 % as the user guide wants | the gauge corrects a capacity it has too high only by a few percent per charge. A worn cell showed 54–64 % when it was full, and would have for many charges |
| 2026-12-30 | PCB v1: a 17 mm piece of clear 2 mm acrylic rod in the light sensor's pinhole, calibrated per light with `sensor_factor`; the firmware's default stays at 25, for the hole without a rod | the rod brings about 20 times the light to the sensor and fits the printed shell as it is. The first two lights needed 11.9 and 5.6, too far apart for a common default |
| 2026-12-30 | Companion: apps can be excluded from "microphone = red" (`doormutex-companion apps`), picked from a local history of the apps that used it; the camera still counts | a voice message or a chat while gaming needs no red light. The choice goes by name and program together, because many apps share a program (`electron`) or a library's name; it is per app, a call in an excluded app does not count either |
| 2026-12-30 | Companion: a desktop window ([`companion/ui`](companion/ui/)) with Electron, as a separate part; it only displays, the work is done by the companion over stdin and stdout | editing files and a command line are not for everyone. Electron brings its own browser engine and so looks and works the same on every distribution; WebKitGTK (Wails, Tauri) is much smaller, but differs per distribution and has trouble with NVIDIA. Separate, so that the companion stays small. No network port, because the window can set commands that the computer runs |
| 2026-12-30 | The window is packaged with its own Electron, pinned by checksum, as a package next to the companion's; the AppImage starts without Chromium's sandbox where the system forbids it to an AppImage | distributions have different Electron versions or none. The sandbox needs user namespaces or a setuid helper, and a mounted image can't hold one; the alternative on Ubuntu would be a window that does not open. The page is local and can't load anything from the network |
