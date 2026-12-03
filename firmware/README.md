# doormutex firmware

ESP-IDF (C) for the ESP32-C6 traffic light. **Smart hub, dumb light:** the hub publishes the state with the lamp pattern via MQTT; the light shows it, reports battery and signal, and blinks yellow by itself when it can't trust the hub any more.

> **Status: runs on the breadboard, on USB (stage 1) and on an 18650 cell (stage 2).** LEDs, e-ink, light sensor, Wi-Fi, MQTT, the hub's state, fuel gauge, charger status and Home Assistant work on an ESP32-C6-DevKitC-1 ([breadboard prototype](../docs/breadboard.md)). Away mode, the battery-empty shutdown and OTA are still to come, and so are the [changes for PCB v1](../hardware/README.md#before-the-firmware-runs-on-it). What's real and what's stubbed is listed [below](#status).

## Layout

```
firmware/
├── main/                  app_main: wiring, failsafe loop, telemetry; Kconfig (pins, timings)
├── components/
│   ├── dm_core/           pure C, no ESP-IDF APIs – host-tested
│   │                      state JSON, failsafe, lamp patterns, LED duty,
│   │                      Improv protocol, console/settings, HA discovery
│   ├── dm_lights/         LEDC PWM + blink timer
│   ├── dm_net/            Wi-Fi (power save), MQTT, SNTP
│   ├── dm_provision/      NVS settings; Improv + text console on USB
│   ├── dm_telemetry/      MAX17048 fuel gauge, charger pins
│   └── dm_eink/           SSD1681 panel – interface only
├── test/host/             unit tests (CMake + gcc, cJSON fetched)
├── esphome/               ESPHome: example for mains-powered builds, INA228 power logger
├── partitions.csv         4 MB: NVS + two OTA slots
└── sdkconfig.defaults     esp32c6, light sleep, USB console
```

## Build

With ESP-IDF v5.5 installed (v6.x doesn't build it: the `json` component the firmware uses is no longer part of ESP-IDF there):

```bash
cd firmware
idf.py set-target esp32c6 build
idf.py -p /dev/ttyACM0 flash monitor
```

Without installing anything except Docker – the same image CI uses:

```bash
docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp -e IDF_COMPONENT_MANAGER=0 \
  -v "$PWD:/project" -w /project/firmware espressif/idf:v5.5.6 \
  idf.py set-target esp32c6 build
```

Flash a Docker build from the host with `esptool` (`pip install esptool`) – or in the browser, see [Setup](#setup):

```bash
# in the container: idf.py merge-bin -o doormutex-esp32c6-merged.bin  (one image at offset 0)
esptool.py --chip esp32c6 write_flash 0x0 build/doormutex-esp32c6-merged.bin
```

CI builds every change and keeps the images as an artifact (*Actions → Firmware → doormutex-firmware-esp32c6*). The app image is about 1.1 MB of the 1.9 MB slot.

**Host tests** – no ESP-IDF needed:

```bash
cmake -S firmware/test/host -B build/host && cmake --build build/host && ctest --test-dir build/host
```

They cover the RFC 3339 parser, the state document (incl. the README example and unknown patterns), the failsafe, the blink timing (four green blinks in the StVO last call), LED compensation, Improv framing between log lines, the console and the HA discovery – with AddressSanitizer and UBSan.

## Pins (breadboard defaults)

ESP32-C6-DevKitC-1. All pins are in `idf.py menuconfig → doormutex → Pins`. They have proven themselves on the breadboard, and [PCB v1](../hardware/README.md#before-the-firmware-runs-on-it) keeps them – except e-ink RST and BUSY, which move to GPIO 14 and 15 there (the MINI module has no GPIO 10/11). Wiring diagrams: [docs/wiring.md](../docs/wiring.md).

| Function | GPIO | Note |
|---|---|---|
| Red / yellow / green (MOSFET gates) | 2 / 3 / 6 | LP GPIOs, so the LP core could blink them in deep sleep later. 10 kΩ gate pull-down keeps them dark during boot |
| I²C SDA / SCL | 22 / 23 | MAX17048 fuel gauge (0x36), VEML7700 light sensor (0x10) – STEMMA QT |
| E-ink DIN / CLK / CS / DC / RST / BUSY | 18 / 19 / 20 / 21 / 10 / 11 | Waveshare 1.54″ V2 (SSD1681) |
| Charger CHG / PGOOD | – (off); 7 / 17 in stage 2 | BQ24074: both open-drain, active low. Set them in menuconfig for the battery build ([wiring, step 12](../docs/wiring.md#step-12-charge-status)) |
| USB D− / D+ | 12 / 13 | native USB: flashing, console, Improv |

Kept free: 4, 5, 8, 9, 15 (strapping; 8 is the DevKit's RGB LED, 9 the BOOT button), 0/1 (32 kHz crystal for more precise light sleep), 16 (UART0 TX: boot messages; 17, UART0 RX, is free only in stage 1).

## Setup

1. **Flash and Wi-Fi in the browser:** ESP Web Tools flashes over USB (Chrome/Edge) and hands over the Wi-Fi credentials via Improv. *Next step: a manifest and a flasher page on the project homepage.* Until then, `idf.py flash` and Improv from [ESP Web Tools' test page](https://web.esphome.io/) work.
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
   | `show` | device ID, Wi-Fi, live values (lamp, ambient light and brightness, battery, e-ink panel), settings (password masked) |
   | `set KEY VALUE` | `mqtt_url` (`mqtt://`, `mqtts://`, `ws://`, `wss://`), `mqtt_user`, `mqtt_pass`, `profile`, `base_topic` (default `doormutex`), `discovery_prefix` (`homeassistant`), `ntp` (`pool.ntp.org`), `brightness` (1–100, default 40). No value = default. Applies after `restart` |
   | `identify` | lamps cycle red → yellow → green |
   | `lamps ryg`, `lamps all`, `lamps off` | test: the chosen lamps at full brightness with their per-lamp levels (no dimming or compensation) for five minutes – to balance the colours and to measure the LED currents |
   | `lamps auto` | end the test, back to the hub's pattern |
   | `restart`, `factory-reset` | the latter forgets settings and Wi-Fi |

   Settings live in NVS (namespace `doormutex`), Wi-Fi in the Wi-Fi driver's own NVS area.

## MQTT

The light subscribes to the hub's topics and has three of its own (`<id>` = `doormutex-` + the last three bytes of the MAC):

| Topic | Direction | Content |
|---|---|---|
| `doormutex/<profile>/state` | hub → light | retained state JSON; the light uses `light` (and `until` for the failsafe) |
| `doormutex/hub/online` | hub → light | `offline` (the hub's Last Will) → yellow blinks |
| `doormutex/<profile>/display` | hub → light | e-ink frame, 5000 bytes (200 × 200, 1 bit, rows, MSB = left), without the battery – the light draws its own into the footer |
| `doormutex/device/<id>/telemetry` | light → | retained: `battery` (%), `voltage` (V), `charging`, `usb`, `rssi`, `lux`, `light`, `fault`, `uptime`, `firmware`, `reset`, `outage` (see [connection watchdog](#connection-watchdog)), `profile`, `eink_battery` (the percentage drawn on the sign, `null` if none – the hub shows it in its preview) |
| `doormutex/device/<id>/online` | light → | `online` / `offline` (Last Will) |
| `doormutex/device/<id>/cmd` | → light | `identify`, `restart`, `ota <url>` (not implemented yet) |

**Home Assistant:** the light announces its own device (`homeassistant/device/doormutex_<mac>/config`), linked to its profile's hub device: battery, battery voltage, charging, USB power, Wi-Fi signal, illuminance, light fault, last restart (with the outage as attributes), and *Identify* / *Restart* buttons. Entity IDs follow the hub's scheme, e.g. `sensor.doormutex_office_battery`.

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
| Away (PC locked) | LEDs off, deep sleep, poll every 2 min | TODO |
| Battery empty | "battery empty" on the e-ink, then off (~3.3 V) | TODO |
| USB | no saving needed; the cell is charged or held | reported via PGOOD |

LED brightness: duty = brightness² (perceived brightness), scaled down by (3.0 V − V<sub>f</sub>) / (V<sub>cell</sub> − V<sub>f</sub>) above 3.0 V, so the light stays even as the cell drains (needs the fuel gauge).

**Ambient light:** with a VEML7700 the brightness setting applies to a normally lit room (about 200 lx); the light dims to a quarter of it in the dark and gets up to twice as bright in sunlight (capped at 100 %), on a logarithmic curve like the eye. Without the sensor the setting applies as is. The value goes to Home Assistant as *Illuminance*.

**Per-lamp level:** `menuconfig → doormutex → LEDs → Red/Yellow/Green level` evens out LEDs of different efficiency (default 100 %; the breadboard's LEDs want 74 / 100 / 53 %, see [wiring, step 3](../docs/wiring.md#step-3-leds-with-series-resistors)).

**E-ink orientation:** upright with the Waveshare module's connector at the bottom (its print readable); `menuconfig → doormutex → E-ink → connector at the top` turns the picture for the other way round.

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
| OTA rollback confirmation | ✅ the first state from the hub marks the image valid |
| E-ink (SSD1681) | ✅ on the breadboard: own driver from the datasheet, full refresh (~1.4 s) per new frame, panel in deep sleep between; partial refresh TODO |
| Battery on the e-ink sign | ✅ host-tested and on the breadboard (stage 2): the light draws its battery (level, bolt while charging, percentage) into the hub's footer, pixel for pixel like the hub's renderer – the pieces are generated from it (`hub/internal/eink/battery_c_test.go`), the host tests compare with frames the hub rendered. Redrawn only when the battery appears or disappears, charging starts or stops, or the percentage moves by 5 points |
| Light sensor (VEML7700) → brightness | ✅ on the breadboard: auto range, power-saving mode, brightness follows the room (below) |
| Away mode / deep sleep, battery-empty cut-off | ⏳ TODO |
| OTA download (`ota <url>`) | ⏳ TODO |
| Info button | ⏳ TODO |
| ESP Web Tools manifest + flasher page | ⏳ TODO |
| PCB v1: pins, MAX17055 driver, LED supply from SYS and the rest | ⏳ TODO – [the list](../hardware/README.md#before-the-firmware-runs-on-it) |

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
