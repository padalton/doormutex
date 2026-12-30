# DoorMutex firmware

ESP-IDF (C) for the ESP32-C6 traffic light. **Smart hub, dumb light:** the hub publishes the state with the lamp pattern via MQTT; the light shows it, reports battery and signal, and blinks yellow by itself when it can't trust the hub any more.

> **Status: runs on the breadboard and on PCB v1.** LEDs, e-ink, light sensor, Wi-Fi, MQTT, the hub's state, fuel gauge, charger status and Home Assistant work on an ESP32-C6-DevKitC-1 ([breadboard prototype](../docs/breadboard.md)) and on the first [PCB v1](../hardware/README.md#bring-up-of-the-first-board) (2026-12-15). [Away mode](#away-mode) and [updates over the air](#updates-over-the-air) are new: on the PCB (2026-12-16) the light slept through a locked screen on its cell and was back 18 s after the unlock; it updated itself over Wi-Fi from GitHub's release in 21 s, refused the other board's image, and went back to the old firmware after an update that never heard from the hub. A night in away mode went as it should, with a broker that was out of reach for an hour in the middle of it. One cell has run empty (2026-12-29): the light stopped at 3.30 V and came back by itself with USB. What's real and what's stubbed is listed [below](#status).

## Layout

```
firmware/
├── main/                  app_main: wiring, failsafe loop, telemetry; Kconfig (pins, timings)
├── components/
│   ├── dm_core/           pure C, no ESP-IDF APIs – host-tested
│   │                      state JSON, failsafe, lamp patterns, LED duty,
│   │                      Improv protocol, console/settings, HA discovery,
│   │                      when to sleep in away mode, where an update comes from
│   ├── dm_lights/         LEDC PWM + blink timer
│   ├── dm_net/            Wi-Fi (power save), MQTT, SNTP
│   ├── dm_provision/      NVS settings; Improv + text console on USB
│   ├── dm_telemetry/      fuel gauge (MAX17048 or MAX17055), charger pins, light sensor
│   ├── dm_eink/           SSD1681 panel
│   └── dm_update/         update over the air: HTTPS download into the other app slot
├── test/host/             unit tests (CMake + gcc, cJSON fetched)
├── esphome/               ESPHome: example for mains-powered builds, INA228 power logger
├── partitions.csv         4 MB: NVS + two OTA slots
├── sdkconfig.defaults     esp32c6, light sleep, USB console; the breadboard's pins
└── sdkconfig.defaults.pcb PCB v1 on top of it: pins, MAX17055, LEDs from SYS
```

## Build

With ESP-IDF v5.5 installed (v6.x doesn't build it: the `json` component the firmware uses is no longer part of ESP-IDF there):

```bash
cd firmware
idf.py set-target esp32c6 build
idf.py -p /dev/ttyACM0 flash monitor
```

That is the image for the breadboard's DevKit, `build/doormutex-devkit.bin`. Every image carries the name of its board (`devkit` or `pcb-v1`, from the defaults files the build was configured with; `-D DM_BOARD=…` for a board of your own): an [update over the air](#updates-over-the-air) takes only an image for the board it runs on.

For **PCB v1**, with its own pins, fuel gauge and LED supply ([`sdkconfig.defaults.pcb`](sdkconfig.defaults.pcb)), in a build directory of its own:

```bash
idf.py -B build-pcb -D SDKCONFIG=build-pcb/sdkconfig \
  -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.defaults.pcb" set-target esp32c6 build
idf.py -B build-pcb -p /dev/ttyACM0 flash monitor
```

If the cell is not a 3000 mAh one, tell the light afterwards: `set cell_mah 2600` on the console, or *Cell capacity* in Home Assistant ([settings](#settings)).

Without installing anything except Docker – the same image CI uses:

```bash
docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp -e IDF_COMPONENT_MANAGER=0 \
  -v "$PWD:/project" -w /project/firmware espressif/idf:v5.5.6 \
  idf.py set-target esp32c6 build
```

**Both boards in one go**, as the release and CI build them – [`packaging/firmware.sh`](../packaging/firmware.sh) runs that image on a copy of `firmware/` and writes its files to `build/` at the top of the repository:

```bash
packaging/firmware.sh 0.4.0   # the version the images report
```

| File | |
|---|---|
| `doormutex-firmware-pcb-v1.bin`, `doormutex-firmware-devkit.bin` | the app alone – what an update over the air downloads |
| `doormutex-firmware-pcb-v1-merged.bin`, `doormutex-firmware-devkit-merged.bin` | bootloader, partition table and app in one image for offset 0 – for a first flash with `esptool`. It covers the settings (NVS, at 0x9000) with blank flash: a light that was set up forgets its Wi-Fi and MQTT |
| `doormutex-firmware-pcb-v1-boot.bin`, `doormutex-firmware-devkit-boot.bin` | bootloader and partition table alone, for offset 0 – ends where the settings begin |
| `doormutex-firmware-otadata.bin` | blank OTA data for offset 0xf000, the same for every board: start the app in the first slot |

The [web flasher](#setup) writes three parts – boot at 0, otadata at 0xf000, the app at 0x20000 – so that a light keeps its settings unless you ask it to erase them. With `esptool`: `write_flash 0x0 …-boot.bin 0xf000 doormutex-firmware-otadata.bin 0x20000 doormutex-firmware-pcb-v1.bin`. The script stops if the partition table moves one of these three addresses; the flasher page has them in its configuration.

Every [release](https://github.com/padalton/doormutex/releases) from 0.4.0 on has these files, covered by its signed `checksums.txt`; CI builds them for every change (*Actions → Firmware → doormutex-firmware*). Flash a merged image from the host with `esptool` (`pip install esptool`):

```bash
esptool.py --chip esp32c6 write_flash 0x0 build/doormutex-firmware-pcb-v1-merged.bin
```

The app image is about 1.2 MB of the 1.9 MB slot.

**Host tests** – no ESP-IDF needed:

```bash
cmake -S firmware/test/host -B build/host && cmake --build build/host && ctest --test-dir build/host
```

They cover the RFC 3339 parser, the state document (incl. the README example and unknown patterns), the failsafe, the blink timing (four green blinks in the StVO last call), LED compensation, Improv framing between log lines, the console, the HA discovery, when the light sleeps in away mode and where an update comes from – with AddressSanitizer and UBSan.

## Pins (breadboard defaults)

ESP32-C6-DevKitC-1. All pins are in `idf.py menuconfig → doormutex → Pins`. They have proven themselves on the breadboard, and [PCB v1](../hardware/README.md#before-the-firmware-runs-on-it) keeps them – except e-ink RST and BUSY, which move to GPIO 14 and 15 there (the MINI module has no GPIO 10/11). Wiring diagrams: [docs/wiring.md](../docs/wiring.md).

| Function | GPIO | Note |
|---|---|---|
| Red / yellow / green (MOSFET gates) | 2 / 3 / 6 | LP GPIOs, so the LP core could blink them in deep sleep later. 10 kΩ gate pull-down keeps them dark during boot |
| I²C SDA / SCL | 22 / 23 | fuel gauge (0x36: MAX17048 on the breadboard, MAX17055 on the PCB – `menuconfig → doormutex → Battery` says which), VEML7700 light sensor (0x10) |
| E-ink DIN / CLK / CS / DC / RST / BUSY | 18 / 19 / 20 / 21 / 10 / 11 | Waveshare 1.54″ V2 (SSD1681) |
| E-ink RST / BUSY on the PCB | 14 / 15 | the MINI module has no GPIO 10/11 |
| Fuel gauge ALRT / INFO button on the PCB | 4 / 5 | LP GPIOs with pull-ups on the board: both wake the light from the sleep of an empty cell |
| Charger CHG / PGOOD | – (off); 7 / 17 in stage 2 and on the PCB | BQ24074: both open-drain, active low. Set them in menuconfig for the battery build ([wiring, step 12](../docs/wiring.md#step-12-charge-status)) |
| USB D− / D+ | 12 / 13 | native USB: flashing, console, Improv |

Kept free: 4, 5, 8, 9, 15 (strapping; 8 is the DevKit's RGB LED, 9 the BOOT button), 0/1 (32 kHz crystal for more precise light sleep), 16 (UART0 TX: boot messages; 17, UART0 RX, is free only in stage 1).

## Setup

1. **Flash and Wi-Fi in the browser:** ESP Web Tools flashes over USB (Chrome/Edge) and hands over the Wi-Fi credentials via Improv. The flasher page is at **[doormutex.org/flash](https://doormutex.org/flash/)**: one button per board, the firmware of the latest release. A light that is set up keeps its settings unless you ask the dialog to erase it. **A board that has never been flashed** restarts every few seconds and takes its USB port with it: hold BOOT, press RESET briefly, let go of BOOT (download mode – the port then stays), install, and press RESET once when the installation has finished. Until the next step is done the sign stays blank and the lamps dark – the picture comes from the hub. `idf.py flash` or `esptool` and Improv from [ESP Web Tools' test page](https://web.esphome.io/) work as well.
2. **MQTT and profile on the console** – the same USB port, any serial terminal (`idf.py monitor`, `picocom /dev/ttyACM0`):

   ```
   set mqtt_url mqtt://192.168.1.10:1883
   set mqtt_user doormutex-light
   set mqtt_pass ••••••••
   set profile office
   restart
   ```

   | Command | |
   |---|---|
   | `show` | device ID, Wi-Fi, live values (lamp, ambient light and brightness, battery, e-ink panel, the update's status, the last restart), how much stack each task never used (`stack free`, in bytes – a small number is a crash waiting for its moment), settings (password masked) |
   | `set KEY VALUE` | `mqtt_url` (`mqtt://`, `mqtts://`, `ws://`, `wss://`), `mqtt_user`, `mqtt_pass`, `profile`, `base_topic` (default `doormutex`), `discovery_prefix` (`homeassistant`), `ntp` (`pool.ntp.org`): these apply after `restart`. Brightness and the other [settings](#settings) that depend on the place apply at once. No value = default |
   | `identify` | lamps cycle red → yellow → green |
   | `lamps ryg`, `lamps all`, `lamps off` | test: the chosen lamps at full brightness with their per-lamp levels (no dimming or compensation) for five minutes – to balance the colours and to measure the LED currents |
   | `lamps auto` | end the test, back to the hub's pattern |
   | `eink` | test: a picture on the sign that needs no hub – a border along the panel's edge, an arrow pointing up, a block in the bottom left corner. Again: its negative. `show` then says how the panel took it (`ok (refresh … ms)` or what went wrong) |
   | `ota`, `ota 0.4.1`, `ota https://…` | [update the firmware](#updates-over-the-air): the latest release, that version, or the image at that address. `show` says how it goes |
   | `nap`, `nap 60` | test: sleep now as in away mode, for 20 s or as long as said (5–3600), whatever the hub says and also on USB – the console is gone until the light wakes up |
   | `restart`, `factory-reset` | the latter forgets settings and Wi-Fi |

   Settings live in NVS (namespace `doormutex`), Wi-Fi in the Wi-Fi driver's own NVS area. Only what differs from the default is stored: a value nobody chose follows the firmware, also after an update.

### Settings

What depends on where a light hangs, on its lenses and on its cell can be changed while it runs – with `set` on the console or with the sliders and fields on the light's device in Home Assistant (*Configuration*). A change applies at once and survives restarts and updates. A light asleep in [away mode](#away-mode) takes a change from Home Assistant at its next look; the field shows the old value until then.

| Key | In Home Assistant | Range | Default | |
|---|---|---|---|---|
| `brightness` | Brightness | 1–100 % | 100 | of the lamps in a normally lit room. A light ships bright rather than dim: a lamp that is too weak looks broken before anybody finds the setting |
| `brightness_dark` | Brightness in the dark | 5–100 % | 50 | the share of `brightness` that is left in a dark room, with a [light sensor](#power). 100 = the sensor never dims |
| `level_red`, `level_yellow`, `level_green` | Red / Yellow / Green level | 5–100 % | 100 | evens out the colours: a lamp that looks too bright next to the others gets less. `lamps all` shows them side by side |
| `sensor_factor` | Light sensor factor | 0.1–100 | 1 (PCB v1: 25) | the sensor's reading × this = the light in the room, for a sensor behind a pinhole or a light guide; the 25 is for the open pinhole, with a [light guide](../enclosure/README.md#light-guide) calibrate each light. `show` prints the result |
| `away_poll` | Away: look every | 0, 30–3600 s | 120 | asleep this long between two looks in away mode; 0 = stay connected. Home Assistant's field takes anything below 30 as 30 |
| `cell_mah` | Cell capacity | 500–10000 mAh | 3000 | what is printed on the cell (PCB v1's fuel gauge; the breadboard's works from the voltage alone). Changing it makes the gauge start over: it estimates the charge from the voltage until it has seen the cell for a while |

A light that was set up with 0.4.0 or older keeps the brightness of 40 % it has stored from then – raise it once. The defaults are a board's build options (`menuconfig → doormutex`: *LEDs*, *Light sensor*, *Battery*). Pins, the LEDs' forward voltages, the failsafe's and the watchdog's timings and the voltage of an empty cell stay build options only.

## MQTT

The light subscribes to the hub's topics and has its own (`<id>` = `doormutex-` + the last three bytes of the MAC):

| Topic | Direction | Content |
|---|---|---|
| `doormutex/<profile>/state` | hub → light | retained state JSON; the light uses `light` (and `until` for the failsafe) |
| `doormutex/hub/online` | hub → light | `offline` (the hub's Last Will) → yellow blinks |
| `doormutex/<profile>/display` | hub → light | e-ink frame, 5000 bytes (200 × 200, 1 bit, rows, MSB = left), without the battery – the light draws its own into the footer |
| `doormutex/device/<id>/telemetry` | light → | retained: `battery` (%), `voltage` (V), `current` (mA into the cell, `null` without a sense resistor), `gauge` (what the MAX17055 works with inside, `null` with the MAX17048: `by_voltage` and `full_above` in %, `left_mah`, `full_mah`, `learned_mah` – attributes of the battery in Home Assistant, `show` prints them too), `charging`, `charger_fault`, `usb`, `rssi`, `lux`, `light`, `fault`, `uptime`, `firmware`, `reset`, `outage` (see [connection watchdog](#connection-watchdog)), `profile`, `eink_battery` (the percentage drawn on the sign, `null` if none – the hub shows it in its preview), `sleep` (seconds the light sleeps after this message in [away mode](#away-mode), 0 = awake), `ota` (the [update](#updates-over-the-air)'s status, `none` if there was none), `settings` (the [settings](#settings) above, as Home Assistant shows them) |
| `doormutex/device/<id>/online` | light → | `online` / `offline` (Last Will). Asleep in away mode the light stays `online` – it looks again within minutes; `sleep` in the telemetry says so |
| `doormutex/device/<id>/cmd` | → light | `identify`, `restart`, `ota` (the latest release), `ota <version>`, `ota <https address>`. Not retained: asleep in away mode the light misses them |
| `doormutex/device/<id>/set/<key>` | → light | a new value for one of the [settings](#settings), e.g. `…/set/brightness` `80`. Home Assistant sends it retained, so a sleeping light finds it at its next look; the light saves the value, clears the retained message and reports its settings. The way to the broker, the login and the profile cannot be set here – a light that could be sent to another broker by a message would be gone for good |

**Home Assistant:** the light announces its own device (`homeassistant/device/doormutex_<mac>/config`), linked to its profile's hub device: battery, battery voltage, battery current, charging, charger fault, USB power, Wi-Fi signal, illuminance, light fault, last restart (with the outage as attributes), sleeping, firmware update (its status), *Identify* / *Restart* / *Update firmware* buttons, and a number for each of the [settings](#settings). Entity IDs follow the hub's scheme, e.g. `sensor.doormutex_office_battery`.

## Lamp patterns and failsafe

| `light` | Lamps |
|---|---|
| `off`, `red`, `yellow`, `green`, `red_yellow` | steady |
| `green_blink` | green 500 ms on / 500 ms off – four blinks in the StVO last call (4 s) |
| `red_yellow_alternate` | red and yellow take turns every 500 ms |
| `yellow_blink` | yellow 500 / 500 – fault |

The hub schedules the phases (StVO: green blinks 4 s, yellow 3 s, red+yellow 2 s – or a lead time) and publishes each change; the light only renders. Every pattern starts with its lit step, so a change is visible at once.

**Failsafe** – the light blinks yellow on its own when:

| Reason (`fault` in telemetry) | When |
|---|---|
| `hub_offline` | the hub's Last Will arrived |
| `disconnected` | Wi-Fi or MQTT down for more than 120 s |
| `no_state` | no state 60 s after boot (dark until then: `booting`) |
| `expired` | `until` is more than 120 s in the past – the hub publishes at every change, so it's stuck (needs a synchronised clock) |
| `unknown_light` | a pattern this firmware doesn't know (newer hub) |

The hub publishes only on change, so the state's `updated` time can be hours old – that alone is no fault.

### Connection watchdog

The failsafe shows a lost connection; the watchdog also tries to fix it. Wi-Fi and MQTT reconnect by themselves (Wi-Fi with a back-off up to 60 s, MQTT every 5 s) – but once, after an 11-minute network outage, the breadboard light stayed disconnected for a whole day. So, while the light has Wi-Fi credentials and a broker but no connection:

| Offline for | The light … |
|---|---|
| 5 min, then every 5 min | restarts Wi-Fi |
| 15 min | restarts the chip – and keeps blinking yellow right away instead of staying dark for the boot grace period |
| each further restart in a row | waits twice as long (30, 60, 120 min), at most 4 h – a light whose network is really gone doesn't reboot every few minutes for days |

All times are in `menuconfig → doormutex → Failsafe`. Once connected, the interval starts at 15 min again.

What the watchdog saw survives the restart (RTC memory) and comes along in the telemetry until the next restart:

```json
"reset": "net_watchdog",
"outage": {"down": 900, "restarts": 1, "wifi": true, "ip": true, "mqtt": false, "wifi_reason": 0, "errno": 0,
           "mqtt_error": "ESP_ERR_ESP_TLS_CONNECTION_TIMEOUT"}
```

`reset` is also set after any other start (`power_on`, `software`, `panic`, `wdt`, `brownout`, `usb`, …), `outage` is `null` then. `wifi_reason` is the last Wi-Fi disconnect reason (`wifi_err_reason_t`, e.g. 200 = beacon timeout), `errno` the last MQTT socket error (e.g. 113 = connection aborted), `mqtt_error` why the last MQTT connect failed (esp-tls: DNS, timeout, closed …, or `connack N` if the broker refused). Restarting Wi-Fi itself doesn't overwrite `wifi_reason`. The console's `show` prints the same as `restart`.

The [ESPHome variant](#esphome-mains-power) has the same built in: `reboot_timeout` of `wifi` and `mqtt`, 15 min by default.

## Power

| Mode | Behaviour | Status |
|---|---|---|
| Active | Wi-Fi modem sleep (listen interval 3 beacons), automatic light sleep, permanent MQTT; LEDC keeps running in light sleep on the RC_FAST clock (`LEDC_SLEEP_MODE_KEEP_ALIVE`) | runs on the cell; first measurement about 9–10 mA at 4.0 V with one lamp lit ([power logger](../docs/breadboard.md#power-logger-ina228)). Not measured in detail yet |
| Away (the hub says `away`) | on the cell: lamps off, deep sleep, a look every 2 min – see [away mode](#away-mode) | on the PCB, on the cell, through a night: 0.11 % of the cell per hour by the fuel gauge. Needs the charger's PGOOD pin |
| Battery empty | on the cell alone and below 3.3 V (ten seconds in a row, and before Wi-Fi comes up after a start): an empty battery on the e-ink, MQTT `offline`, deep sleep. Awake again every 30 min, on the INFO button or when the fuel gauge's alert sees a charger lift the cell (PCB); the light starts with USB power or once the cell is back above 3.6 V | ran once on the PCB (2026-12-29), see [below](#status). Needs the charger's PGOOD pin, and never triggers while a computer is on the chip's USB port |
| USB | no saving needed; the cell is charged or held | reported via PGOOD |

LED brightness: duty = brightness² (perceived brightness), scaled down by (3.0 V − V<sub>f</sub>) / (V<sub>cell</sub> − V<sub>f</sub>) above 3.0 V, so the light stays even as the cell drains (needs the fuel gauge).

**Ambient light:** with a VEML7700 the brightness setting applies to a normally lit room (about 200 lx); the light dims to half of it in the dark (`brightness_dark` in the [settings](#settings); a quarter until 0.4.0) and gets up to twice as bright in sunlight (capped at 100 %), on a logarithmic curve like the eye. Without the sensor the setting applies as is. The value goes to Home Assistant as *Illuminance*.

**Per-lamp level:** `level_red`, `level_yellow` and `level_green` in the [settings](#settings) even out LEDs of different efficiency (default 100 %; the breadboard's LEDs want 74 / 100 / 53 %, see [wiring, step 3](../docs/wiring.md#step-3-leds-with-series-resistors)).

**E-ink orientation:** upright with the Waveshare module's connector at the bottom (its print readable); `menuconfig → doormutex → E-ink → connector at the top` turns the picture for the other way round.

### Away mode

While the hub's status is `away` the lamps are dark anyway. On the cell the light then stops holding its connection: it switches Wi-Fi off, goes into deep sleep and looks every two minutes what the hub says.

| | |
|---|---|
| Going to sleep | the status is `away` with the lamps off, nothing is wrong (no fault, the hub online), and has been so for 30 s – a screen locked for a moment costs nothing. Never on USB power or with a computer on the USB port, never while the sign refreshes, a lamp test or an update runs |
| A look | the chip starts, connects to the access point it knew (no scan of all channels; if that fails, it scans as usual), takes the hub's retained state and the sign's frame, and sleeps again 1.5 s after the state arrived. The sign is not refreshed if the frame is the one it shows |
| Somebody is back | the next look finds another status and the light stays awake: the lamp comes on at most `away_poll` seconds after the hub's change. Pressing INFO wakes the light for a look at once (PCB) |
| The hub does not answer | no state within 20 s: back to sleep. After three such looks in a row the light stays awake, blinks yellow like any light that lost its hub, and the [connection watchdog](#connection-watchdog) takes over. The hub's Last Will (`offline`) keeps it awake at the first look |
| In Home Assistant | the light stays `online` and reports about every five minutes; *Sleeping* is on. Commands (*Identify*, *Restart*, *Update firmware*) do not reach it while it sleeps; a changed [setting](#settings) waits for the next look |

`set away_poll 600` on the console, or *Away: look every* in Home Assistant, makes the looks rarer (30–3600 s); 0 keeps the light connected as before. The 30 s, the 20 s and the three looks are in `menuconfig → doormutex → Away mode`. What the light needs across the sleep – what the sign shows, the access point, the count of missed looks – lives in RTC memory.

On the PCB (2026-12-16): with the test command `nap` on USB, the light has its address and the hub's state 1.5 s after waking, the sign is not refreshed, and the broker sees neither `offline` nor a Last Will. On the cell, with the screen locked for four minutes: asleep 31 s after the hub's `away`, one look that went back to sleep, and awake with the red lamp at the next one, 18 s after the unlock; Home Assistant showed *Sleeping* and never *unavailable*. The night after (ten hours asleep, about 260 looks): a report at every second look, never *unavailable*, and 0.11 % of the cell per hour by the fuel gauge – about 2.7 % a day, which is more than the estimate in the [energy budget](../README.md#energy-budget) (5–20 mAh per day, from before the prototype) and still five weeks on a full cell. A look every two minutes is most of it; `away_poll` trades that against how soon the light notices that somebody is back. Not measured yet with the power logger: what one look costs.

**Leaving the broker:** before the radio goes off, the light waits until the broker's TCP has acknowledged the DISCONNECT (and the report before it), for 2 s at most. Without that, about one goodbye in ten was lost: the broker noticed the dead connection 90 s later, published the Last Will, and Home Assistant showed the light *unavailable* until the next look – twice in an evening with 0.4.0. Measured on the PCB (2026-12-17, `nap` on USB; the light notes each goodbye in RTC memory and logs it after the next start): the acknowledgement comes after 5–10 ms as a rule and after 1–1.5 s in about one case in ten. A fixed wait of 50 ms lost those, a wait of up to 500 ms still lost one in eight; with up to 2 s none was lost in about 45 goodbyes. Keeping the radio out of power save for the goodbye did not make the slow ones rarer.

### Updates over the air

`ota` – from Home Assistant (*Update firmware*), as an MQTT command or on the console – downloads an image over HTTPS into the other of the two app slots and restarts into it.

| Command | Image |
|---|---|
| `ota`, `ota latest` | `https://github.com/padalton/doormutex/releases/latest/download/doormutex-firmware-<board>.bin` |
| `ota 0.4.1` | `…/releases/download/v0.4.1/doormutex-firmware-<board>.bin` |
| `ota https://…` | the image at that address (up to 255 characters). Plain `http://` is refused |

- **The right board:** the light asks for its own board's file, and it reads the board from the image's header before it writes anything – an image for another board is refused (`failed: image is for devkit, this light is pcb-v1`). The same image as the one running is not installed again (`up to date (0.4.1)`).
- **Rollback:** the bootloader keeps the old firmware until the new one has received a state from the hub. If it never does – no Wi-Fi, no MQTT, a crash – the next restart goes back to the old firmware (the connection watchdog restarts the chip after 15 min offline at the latest), and the status says `rolled back from 0.4.1`.
- **Status:** `ota` in the telemetry, *Firmware update* in Home Assistant, `update` in the console's `show`: `none`, `downloading 0.4.1`, `installed 0.4.1, restarting`, `up to date (…)`, `rolled back from …` or `failed: …` with the reason.
- **Where from:** `menuconfig → doormutex → Where firmware updates come from` – the release page of a fork, for images of your own.
- Whoever may publish on the MQTT broker can make the light install an image. It checks the server's certificate against the public root CAs and the image's checksum, not who built it.

The light must be awake to hear the command: in away mode it sleeps – plug in USB, or send it while the status is not `away`.

**Wi-Fi 6 TWT** would let the radio sleep much longer, but needs a Wi-Fi 6 access point; with Wi-Fi 5 (e.g. UniFi AC) the beacon-based power save above is what's left.

## Status

| Part | State |
|---|---|
| State parsing, failsafe, patterns, LED duty | ✅ real, host-tested |
| LEDC driver, blink timer, identify | ✅ on the breadboard: all three lamps, StVO phases from the hub |
| Wi-Fi, MQTT (Last Will, chunked messages, reconnect), SNTP | ✅ on the breadboard (state, hub online, e-ink frame received) |
| Improv serial + console + NVS settings | ✅ on the breadboard (Improv from a script; not tried with ESP Web Tools yet) |
| HA discovery + telemetry | ✅ on the breadboard: the device and its entities appear in Home Assistant |
| MAX17048, charger pins | ✅ on the breadboard (stage 2): battery level, voltage, charging and USB power in Home Assistant |
| MAX17055 (PCB): a worn cell counts as full | ✅ on the PCB (2026-12-30). The gauge takes a charge for complete only if its estimate from the voltage (VFSOC) is above FullSOCThr; the firmware left that at the reset value of 95 %, the user guide wants 80 % for the EZ configuration. And it corrects a capacity it has too high only by a few percent per charge. A worn cell stood at 64 % after the charger had ended by itself. Now the light tells the gauge that the cell is full once USB is in and no current has flowed for a minute at 4.1 V or more: 62 s after the update it went from 64 % (1555 of 2427 mAh) to 99 % (1555 of 1555 mAh). A second light stayed at 58 % after its charge (4.15 V, no current): the gauge's estimate from the voltage was 78 %, and the light asked for the same 80 % as the gauge. It now asks for 70 %. With that firmware, installed while USB was still in, it went to 99 % (1742 of 1742 mAh) a minute after the restart; by then the estimate had crept up to 81 %, so a charge that ends between 70 and 80 % is still to be seen. Open: the same on a cell in good condition |
| MAX17055 (PCB): EZ configuration after a reset of the gauge, voltage, charge, current; charging from the current; CHG flashing as a charger fault | ✅ on the PCB, in use on two lights since 2026-12-15; a charger fault has not occurred yet |
| OTA rollback confirmation | ✅ the first state from the hub marks the image valid |
| OTA download (`ota`) | ✅ on the PCB, from an HTTPS server in the home network: 1.2 MB downloaded, installed and running 12 s after the command; the other board's image refused; the same image again: `up to date`; a missing image and a plain `http://` address refused with their reason. From GitHub's releases, with *Update firmware* in Home Assistant: 0.4.0 installed and reporting 21 s after the button |
| OTA rollback | ✅ on the PCB: a test image that never confirms itself was installed, refused to `nap` while on trial, and after a restart the bootloader started the firmware of before, which reports `rolled back from …` |
| E-ink (SSD1681) | ✅ on the breadboard: own driver from the datasheet, full refresh (~1.4 s) per new frame, panel in deep sleep between; partial refresh TODO |
| Battery on the e-ink sign | ✅ host-tested and on the breadboard (stage 2): the light draws its battery (level, percentage, and while charging a bolt that is white over the level and black over the empty part, so it shows at every level) into the hub's footer, pixel for pixel like the hub's renderer – the pieces are generated from it (`hub/internal/eink/battery_c_test.go`), the host tests compare with frames the hub rendered. Redrawn only when the battery appears or disappears, charging starts or stops, or the percentage moves by 5 points |
| [Settings](#settings) on the console and from Home Assistant | ✅ on the PCB (2026-12-17): the eight numbers appear in Home Assistant; a value sent over MQTT applies within the second, is saved, cleared from the broker and reported; a value sent while the light slept (`nap`) was taken 1.5 s after it woke; values out of range, and keys that are not for MQTT, are cleared and ignored; `set` on the console applies at once. On a second board the fuel gauge took a new cell capacity and the old one again (`MAX17055 configured: 2600 mAh`, then 3000), with the charge estimated anew each time. Open: a look on the cell that takes a value and goes back to sleep |
| Light sensor (VEML7700) → brightness | ✅ on the breadboard: auto range, power-saving mode, brightness follows the room (below) |
| Battery-empty shutdown | 🔨 host-tested logic and picture; on 2026-12-29 the first light ran its cell down on PCB v1: the last report said 3.30 V and 0 %, then it was silent, and with USB two hours later it started by itself and charged. Open: the picture, waking by the gauge's alert and the INFO button, the current while off |
| Away mode / deep sleep | ✅ on the PCB, on the cell, through a night (2026-12-16/17, ten hours asleep): asleep 31 s after `away`, a look every 2 min with a report at every second one, awake 34 s after the status changed, the sign untouched; pressing INFO woke it. By the fuel gauge the night cost 0.11 % of the cell per hour – 2.7 % a day, against 0.6 % per hour awake and connected. **A broker out of reach** happened by itself: from 03:00 the light had Wi-Fi and an address for 70 minutes, but no connection to the broker. After three looks without the hub it stayed awake and blinked yellow, the watchdog restarted it twice, and when the broker answered again it reported `net_watchdog` with what it had seen and was asleep 30 s later (0.6 % of the cell). Why the broker was out of reach is not known. On the evening before, in two hours asleep (about 55 looks), Home Assistant showed the light *unavailable* twice for 33 s – the DISCONNECT at the end of a look had not reached the broker when Wi-Fi went off. Since 0.4.1 the light waits for the broker's acknowledgement ([above](#away-mode)): none lost in about 45 goodbyes on USB. Open: a night on the cell with that, and a measurement of what a look costs |
| Info button | ⏳ TODO – today it only wakes the light: from the sleep of an empty cell, and in away mode for a look at once; `show` on the console prints its state |
| ESP Web Tools manifest + flasher page | ✅ [doormutex.org/flash](https://doormutex.org/flash/), with 0.4.0. On a preview of the page a PCB v1 was flashed twice: the settings survived, and the dialog offered the update for a light it recognised. A second PCB v1 that had never been flashed (2026-12-17): it restarted every few seconds until it was put into download mode with BOOT and RESET; then the page installed 0.4.0, RESET started it, and the dialog took the Wi-Fi. Open: the DevKit's button, other browsers than a Chromium on Linux |
| PCB v1: pins, MAX17055 driver, LED supply from SYS and the rest | 🔨 in `sdkconfig.defaults.pcb` and the code, built in CI – to be tried on the board; [the list](../hardware/README.md#before-the-firmware-runs-on-it) says what is left |

### Known issues

- **Opening the console can reset the chip:** the USB-Serial-JTAG port resets the C6 when RTS is set while DTR is not. `picocom` and `idf.py monitor` don't; a script that clears DTR first does (pyserial with `dtr = False` before `open()`) – and takes the log of whatever you wanted to look at with it. The `reset` field in the telemetry shows `usb` then.
- **Console silent after plugging USB in:** after a power-on by plugging the cable in, the console sometimes doesn't answer although the port is there and the light runs normally (Wi-Fi, MQTT, LEDs). Any reset from the PC brings it back (`esptool … chip-id`, or toggling RTS). A reset by the PC, flashing and `restart` don't show it. Keeping the chip awake at full clock for 5 s after boot did not help; still to be narrowed down.

## ESPHome (mains power)

[`esphome/doormutex-mains.yaml`](esphome/doormutex-mains.yaml) does the same on any ESP32 with three LEDs – without light sleep, e-ink or battery. Same topics, same patterns, same failsafe; brightness as a number in HA.

```bash
cd firmware/esphome
cp secrets.example.yaml secrets.yaml   # fill in
esphome run doormutex-mains.yaml
```
