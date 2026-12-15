# Breadboard prototype & parts list

The first hardware prototype is built from ready-made modules on a breadboard – no SMD soldering at all. The parts arrive within days; the PCB from JLCPCB takes weeks. What we measure here (current, brightness, pin assignment) feeds directly into the schematic – [PCB v1](../hardware/README.md) has been ordered since.

<p><img src="images/breadboard-v1.jpg" alt="Breadboard prototype, stage 1: ESP32-C6 DevKit, three LEDs with MOSFETs, VEML7700 light sensor and the 1.54-inch e-paper showing Working until 19:41" width="420"></p>

*Stage 1 running (2026-11-14): ESP32-C6-DevKitC-1 across two breadboards, three LEDs with MOSFETs, the VEML7700 light sensor and the Waveshare e-paper with the hub's sign. Wiring: [wiring.md](wiring.md).*

<p><img src="images/breadboard-v2.jpg" alt="Breadboard prototype, stage 2, seen from above: the light on an 18650 cell, green lamp lit, the e-paper showing Come in until 19:00 with the battery at 64 %; beside the breadboard the cell holder, protection module, charger and buck-boost, below it the second DevKit of the power logger" width="420"></p>

*Stage 2, on an 18650 cell since 2026-11-27 (photo: 2026-12-03). Left of the breadboard, from the top: the cell in its holder, the TP4056 protection module, the bq24074 charger and the TPS63020 buck-boost. On the breadboard the DevKit with the green lamp lit, the MAX17048 fuel gauge, the VEML7700 and the e-paper: "Come in · until 19:00 · nothing planned" and, in its footer, the battery at 64 %. The second DevKit at the bottom, on USB, reads the [power logger](#power-logger-ina228); its INA228 is at the left edge of the picture.*

> Parts as of 2026-10-29, shops and links checked on 2026-11-02; stage 2 sources updated on 2026-11-17. Prices are guidelines; check availability before ordering. Shop recommendations assume delivery to Austria.

> **Safety.** Stage 2 runs on a lithium-ion cell. Read [Safety for the battery build](#safety-for-the-battery-build-stage-2) before you order or wire anything for it.

## Two stages

| Stage | Power | Goal |
|---|---|---|
| **1 – firmware & optics** | USB-C from the PC | visibility at 5 m (one LED behind a 30 mm lens), Wi-Fi + MQTT, LEDs via LEDC PWM (also in light sleep – the biggest technical risk), e-ink with partial refresh, light sensor, lens test prints, module current measurement |
| **2 – battery** | 18650 via charger + protection | power path (plug/unplug USB while running), fuel gauge, over-discharge protection, real runtime, green LED at low cell voltage |

**Measuring:** the ESP32-C6-DevKitC-1 has jumper **J5**. Pull it and put an ammeter in its place to measure only the module current, without the board's USB chip and power LED. For the battery build there is a [power logger](#power-logger-ina228) that records the cell's current in Home Assistant.

**Tip for stage 1:** feed the LED rail from 3.3 V instead of 5 V. That is roughly the cell voltage just before cut-off, i.e. the worst case for the green LED (forward voltage ~2.7–3.0 V).

## Parts list

### Stage 1 – firmware & optics

| # | Part | Qty | Manufacturer no. / note | approx. € |
|---|---|---|---|---|
| 1 | **ESP32-C6-DevKitC-1** (8 MB flash) | 2 | Espressif `ESP32-C6-DEVKITC-1-N8` – one as a spare or for tests on mains power | 2 × 10 |
| 2 | **1.54″ e-paper module** b/w, 200 × 200, SPI, with driver board | 1 | Waveshare "1.54inch e-Paper Module", version **V2** / V2.1, SKU **12955** (12561 is the bare panel without driver board) (SSD1681 controller, as on the later PCB) | 12–15 |
| 3 | **VEML7700 light sensor**, STEMMA QT | 1 | Adafruit `4162` | 5 |
| 4 | **N-MOSFET**, logic level, THT | 3 (+2) | Infineon `IRLB3813PBF` (V<sub>GS(th)</sub> ≤ 2.35 V, fully on at 3.3 V for LED currents). The `IRLB8721PBF` named earlier is obsolete; `IRLB4132PBF` or `IRLZ44NPBF` work as well | 5–12 |
| 5 | **5 mm LEDs**, bright, wide viewing angle | 10 each | red ~625 nm, yellow/amber ~590 nm, green ~520 nm – one per chamber, the rest for brightness and lens comparisons | 5 |
| 6 | **Resistor assortment** E12, ¼ W | 1 | LED series resistors (47–330 Ω) and gate pull-downs (10 kΩ) | 5–10 |
| 7 | **Push buttons** 6 × 6 mm | 5 | info button, experiments | 1 |
| 8 | **Breadboard** 830 points | 2 | the DevKit is wide – with two boards side by side, contacts stay free on both sides | 2 × 5 |
| 9 | **Jumper wires** m-m and m-f | 1 set each | | 2 × 4 |
| 10 | **STEMMA QT cable** to pin header | 2 | Adafruit `4209` – for VEML7700 and later MAX17048 | 2 × 1 |
| 11 | **USB-C data cable** | 1 | if none is lying around | – |
| 12 | **Filament: transparent PETG** | 1 spool | for the lenses | 20–30 |

### Stage 2 – battery

| # | Part | Qty | Manufacturer no. / note | approx. € |
|---|---|---|---|---|
| 13 | **Charger with power path** | 1 | Adafruit `4755` ("Universal USB/DC/Solar Lithium Ion/Polymer charger – bq24074"), the same charger IC as on the PCB | 15–20 |
| 14 | **MAX17048 fuel gauge**, STEMMA QT | 1 | Adafruit `5580` | 6–8 |
| 15 | **1S cell protection** DW01A + 8205A | 2 | a TP4056 charger module **with** protection (pads `B+`/`B−` *and* `OUT+`/`OUT−`) – only its protection part is used – or a bare "1S 3.7 V Li-ion protection board". A bare 18650 cell has no protection circuit of its own | 2 × 1 |
| 16 | **18650 holder** with leads | 2 | single, not a double holder | 2 × 2 |
| 17 | **Buck-boost 3.3 V** | 1 | a TPS63020 module (1.8–5.5 V → 3.3 V; the same TI family as the PCB's TPS63802) or Pololu `S7V8F3` (2.7–11.8 V → 3.3 V). Feeds the DevKit via its 3V3 pin – then do *not* plug USB into the DevKit. Many TPS63020 modules ship set to 4.2 V: [set it to 3.3 V](#setting-a-tps63020-module-to-33-v) first | 5–15 |
| 18 | **NTC 10 kΩ** (B ≈ 3435) | 1 | optional, for charge temperature monitoring on the bq24074 | 1 |

### Optional – for precise measurements

| Part | Note | approx. € |
|---|---|---|
| **INA228 board** (Adafruit, 15 mΩ shunt) – the budget option | Sits in the cell's plus lead. The second DevKit reads it with ESPHome and Home Assistant records current, charge and energy. It won't show individual Wi-Fi beacons, but the INA228 integrates in hardware, so averages and mAh per day are right – enough for the energy budget. Built: [power logger](#power-logger-ina228) | ~16 |
| **Nordic Power Profiler Kit II** (`NRF-PPK2`) – the deluxe option | Measures from µA to 1 A at a high sample rate: every Wi-Fi beacon, every light-sleep cycle and every e-ink refresh individually | ~100 |

**Total:** stage 1 approx. €80–105 (incl. filament), stage 2 approx. €40–55, without PPK2.

## Where to order (delivery to Austria)

Checked on 2026-11-02: every link below opened the right product, stock and prices as of that day (incl. 20 % VAT unless noted). Stock changes quickly; Adafruit boards in particular are often sold out at the smaller shops. Links are plain product links – the project uses no affiliate links.

**Three orders cover stages 1 + 2 and the enclosure:**

| Shop | What | approx. € | Shipping to AT |
|---|---|---|---|
| **DigiKey** | all electronics except the items below | 102 | free from €75, ~2 days, duties and VAT prepaid (DDP) |
| **Amazon.de** | e-paper module (sold by Waveshare), stage 2 protection + cell holders + buck-boost, magnets, inserts, screws, silicone sheet, velcro | 85 | per seller, 2–4 days |
| Prusa (CZ) | PETG clear for the lenses; black PETG only if you have no black PLA or PETG | 26–53 | varies (check the cart) |
| *optional:* Opencircuit (NL) | the original stage 2 parts: Pololu buck-boost, SparkFun holders, protection boards | 26 | €11.50, free from €150; slow, see [below](#opencircuit--original-stage-2-parts-optional) |

Why not one shop: BerryBase had none of the Adafruit boards, the e-paper module or the cell holder in stock; DigiKey has no Waveshare displays and no cell protection boards, and the Pololu regulator there is a US marketplace item (customs on delivery, doesn't count towards free shipping).

### DigiKey

| # | Part | DigiKey no. | Qty | € each excl. VAT |
|---|---|---|---|---|
| 1 | [ESP32-C6-DevKitC-1-N8](https://www.digikey.at/de/products/detail/espressif-systems/ESP32-C6-DEVKITC-1-N8/17728861) | `1965-ESP32-C6-DEVKITC-1-N8-ND` | 2 | 7.99 |
| 3 | [VEML7700, Adafruit 4162](https://www.digikey.at/de/products/detail/adafruit-industries-llc/4162/9997696) | `1528-2891-ND` | 1 | 4.39 |
| 4 | [IRLB3813PBF](https://www.digikey.at/de/products/detail/infineon-technologies/IRLB3813PBF/2118485) | `IRLB3813PBF-ND` | 5 | 2.49 |
| 5 | [LED red 623 nm, Würth 151053RS03000](https://www.digikey.at/de/products/result?keywords=151053RS03000) | `732-5021-ND` | 10 | 0.20 |
| 5 | [LED yellow 590 nm, Würth 151053YS04500](https://www.digikey.at/de/products/result?keywords=151053YS04500) | `732-5022-ND` | 10 | 0.20 |
| 5 | [LED green 522 nm, Würth 151053GS03000](https://www.digikey.at/de/products/result?keywords=151053GS03000) | `732-5020-ND` | 10 | 0.20 |
| 6 | [Resistor kit, SparkFun 10969](https://www.digikey.at/de/products/result?keywords=sparkfun%2010969) (20 values × 25, incl. 47–330 Ω and 10 kΩ) | `1568-10969-ND` | 1 | 9.32 |
| 7 | [Push button 6 × 6 mm, TE 1825910-6](https://www.digikey.at/de/products/detail/te-connectivity-alcoswitch-switches/1825910-6/1632536) | `450-1650-ND` | 5 | 0.12 |
| 8 | [Breadboard 830, Adafruit 239](https://www.digikey.at/de/products/detail/adafruit-industries-llc/239/7244929) | `1528-239-ND` | 2 | 5.28 |
| 9 | [Jumper wires m-m, Adafruit 1957](https://www.digikey.at/de/products/detail/adafruit-industries-llc/1957/6827090) | `1528-1967-ND` | 1 | 1.73 |
| 9 | [Jumper wires m-f, Adafruit 1954](https://www.digikey.at/de/products/detail/adafruit-industries-llc/1954/6827087) | `1528-1964-ND` | 1 | 1.73 |
| 10 | [STEMMA QT to pins, Adafruit 4209](https://www.digikey.at/de/products/detail/adafruit-industries-llc/4209/10230003) | `1528-4209-ND` | 2 | 0.84 |
| 13 | [bq24074 charger, Adafruit 4755](https://www.digikey.at/de/products/detail/adafruit-industries-llc/4755/13231325) | `1528-4755-ND` | 1 | 13.27 |
| 14 | [MAX17048, Adafruit 5580](https://www.digikey.at/de/products/detail/adafruit-industries-llc/5580/16719287) | `1528-5580-ND` | 1 | 5.28 |
| 18 | [NTC 10 kΩ B 3435, Vishay NTCLE350E4103FLB0](https://www.digikey.at/de/products/detail/vishay-beyschlag-draloric-bc-components/NTCLE350E4103FLB0/12612895) | `56-NTCLE350E4103FLB0-ND` | 2 | 0.96 |

≈ €85 excl. / €102 incl. VAT. Stage 1 alone stays below the free-shipping threshold, so order both stages together. The LEDs are water-clear with a 30–45° beam – bright and directional, the diffuser lens spreads the light.

**All at once:** cart → *Mehrere hinzufügen* (bulk add), one line per part as `quantity, DigiKey no.` (if the form expects the columns the other way round, swap them):

```
2, 1965-ESP32-C6-DEVKITC-1-N8-ND
1, 1528-2891-ND
5, IRLB3813PBF-ND
10, 732-5021-ND
10, 732-5022-ND
10, 732-5020-ND
1, 1568-10969-ND
5, 450-1650-ND
2, 1528-239-ND
1, 1528-1967-ND
1, 1528-1964-ND
2, 1528-4209-ND
1, 1528-4755-ND
1, 1528-5580-ND
2, 56-NTCLE350E4103FLB0-ND
```

Or try the FastAdd link (fills the cart in one click; not tested from a browser yet): [add all to the DigiKey cart](https://www.digikey.at/classic/ordering/fastadd.aspx?part1=1965-ESP32-C6-DEVKITC-1-N8-ND&qty1=2&part2=1528-2891-ND&qty2=1&part3=IRLB3813PBF-ND&qty3=5&part4=732-5021-ND&qty4=10&part5=732-5022-ND&qty5=10&part6=732-5020-ND&qty6=10&part7=1568-10969-ND&qty7=1&part8=450-1650-ND&qty8=5&part9=1528-239-ND&qty9=2&part10=1528-1967-ND&qty10=1&part11=1528-1964-ND&qty11=1&part12=1528-4209-ND&qty12=2&part13=1528-4755-ND&qty13=1&part14=1528-5580-ND&qty14=1&part15=56-NTCLE350E4103FLB0-ND&qty15=2)

### Opencircuit – original stage 2 parts (optional)

| # | Part | Qty | € each |
|---|---|---|---|
| 17 | [Pololu S7V8F3 buck-boost 3.3 V (#2122)](https://opencircuit.shop/product/3.3V-Step-Up-Step-Down-Voltage-Regulator-2) | 1 | 15.10 |
| 16 | [SparkFun holder for one 18650, 15 cm leads (PRT-12899)](https://opencircuit.shop/product/battery-holder-1x18650-wire-leads) | 2 | 4.75 |
| 15 | [1S protection board 3.7 V](https://opencircuit.shop/product/3.7V-lipo-batterij-protection-board) (cuts off at 4.25 V / 2.45 V, ≤ 2 A) | 2 | 0.45 |

The Pololu regulator and the holders come from an external warehouse, listed as 5–7 days. In November 2026 an order sat on backorder for more than two weeks, which is why the [Amazon.de parts](#stage-2-on-amazonde) became the default. What still speaks for the Pololu: 11.8 V input headroom and no jumper to change. Wire the protection board between cell and the bq24074's battery input: cell on `B+`/`B−`, the charger on `P+`/`P−` (the pad names vary by board).

### Amazon.de

| Part | Pack | € |
|---|---|---|
| [Waveshare 1.54″ e-paper module V2 (sold by Waveshare)](https://www.amazon.de/dp/B0728BJTZC) | 1 | 18.14 |
| [Disc magnets Ø 15 × 3 mm, N52, nickel-plated](https://www.amazon.de/dp/B008YGBM86) – the size the enclosure's pockets take | 20 | 15.38 |
| [Disc magnets Ø 12 × 3 mm, N45](https://www.amazon.de/dp/B00PEAINV4) – bought first, too weak for the enclosure | 20 | 13.01 |
| [Heat-set inserts ruthex M3 × 5.7](https://www.amazon.de/dp/B08BCRZZS3) | 100 | 9.06 |
| [Screw box M2/M2.5/M3, countersunk hex socket](https://www.amazon.de/dp/B0DQTTBCB5) – M3 × 8 and × 10; M2 and M2.5 start at 6 mm: the M2.5 fit their standoffs, the M2 × 6 are too long for the e-ink module's and need [the printed washers](../enclosure/README.md#to-buy) | 874 | 7.86 |
| [Self-adhesive silicone sheet 1 mm, 3 × 20 × 20 cm](https://www.amazon.de/dp/B0F59PF6JK) | 3 | 8.05 |
| [Velcro straps 12 mm](https://www.amazon.de/dp/B077BCT9M1) | 30 | 7.04 |

Alternatives: magnets from [supermagnete.at](https://www.supermagnete.at/scheibenmagnete-neodym/scheibenmagnet-12mm-3mm_S-12-03-N) (10 for €5.40, €20 minimum order); the e-paper module from [OpenElab](https://openelab.io/de/products/waveshare-54inch-e-ink-display) (€11.50, may ship from China).

#### Stage 2 on Amazon.de

| # | Part | Pack | € |
|---|---|---|---|
| 15, 16 | [Diymore TP4056 USB-C modules with protection (DW01A + 8205A) and 18650 holders with leads](https://www.amazon.de/dp/B0GYYSZ71P) | 10 + 10 | 10.07 |
| 17 | [XL63020 / TPS63020 buck-boost module, set to 4.2 V on delivery](https://www.amazon.de/dp/B0G43G93KF) | 2 | 10.07 |

Checked on 2026-11-17. Both are third-party sellers with few reviews; the buck-boost listing has no product photo. Any TP4056 module works if it has the two extra chips (a 6-pin protection IC and the 8-pin 8205A dual MOSFET) and the pads `B+`/`B−` and `OUT+`/`OUT−` – the cheaper ones without protection only have two battery pads. Any TPS63020 module with a 3.3 V setting works too.

- **TP4056 module:** only its protection part is used. Cell on `B+`/`B−`, the bq24074 on `OUT+`/`OUT−` ([wiring, step 8](wiring.md#step-8-cell-holder-and-protection-board)). **Never plug USB into it** – two chargers on one cell. Its thresholds per the listing: 4.28 V over-charge, 3.0 V over-discharge, 3 A over-current.
- **TPS63020 module:** the input takes 1.8–5.5 V. That's enough here, because the bq24074 regulates its `OUT` to 4.4 V on USB. The output is chosen with solder jumpers – change it to 3.3 V before it gets near the DevKit (next section).

#### Setting a TPS63020 module to 3.3 V

The DevKit's 3V3 pin takes at most 3.6 V – 4.2 V destroys the ESP32-C6. The module has one solder jumper per voltage (3.3 / 4.2 / 5 V); exactly one may be closed.

1. **Look first.** Find the closed jumper: a solder blob across two pads, or a thin trace between them.
2. **Open the 4.2 V jumper.** A blob: flux on it, then soak it up with desoldering braid. A trace: cut it with a scalpel in several light strokes. The multimeter's continuity test must stay silent across the two pads.
3. **Close the 3.3 V jumper.** Flux on the pads, a little solder on the tip, touch both pads until they bridge.
4. **Measure before connecting.** A cell (or 3–5 V from a bench supply) on the input, the multimeter on the output: **3.3 V**. Only then wire it to the + rail.

The [wiring video](https://doormutex.org/video/wiring.mp4) shows these four steps animated, between stage 1 and stage 2.

**Tools** – this is the only fine soldering in the build: a temperature-controlled iron with a small tip (conical or ~1–2 mm bevel; USB-C irons such as the Pinecil or Miniware TS101 are enough), 0.5–0.6 mm solder, no-clean flux, desoldering braid 1.5 mm, a scalpel, tweezers and a multimeter. A cheap unregulated iron with a thick tip does headers fine but not this.

### Filament (Prusa)

[Prusament PETG Clear](https://www.prusa3d.com/product/prusament-petg-clear-1kg/) for the lenses and, if you have no black PLA or PETG at hand, [Prusament PETG Jet Black](https://www.prusa3d.com/product/prusament-petg-jet-black-1kg/) for the shell (PLA works too, see [enclosure → PETG or PLA](../enclosure/README.md#petg-or-pla)), 1 kg each (€32.99, on sale at the time of checking).

### Optional – measuring

| Part | Where | € |
|---|---|---|
| Nordic PPK2 | [DigiKey `1490-NRF-PPK2-ND`](https://www.digikey.at/de/products/result?keywords=NRF-PPK2) | 114 |
| Current sensor for the budget logger | [Adafruit INA228, DigiKey `1528-5832-ND`](https://www.digikey.at/de/products/result?keywords=adafruit%20INA228) (no bare INA226 board there; the INA228 is the more precise successor) | 16 |

### Shops that didn't make it

| Shop | Why not |
|---|---|
| Botland (PL) | sells to private customers only in Poland and Germany; elsewhere in the EU only to businesses |
| BerryBase (DE) | Adafruit boards, e-paper module and cell holder sold out at the time of checking; good for basics (breadboards, LEDs, resistors) if you order there anyway – €9.90 to AT, free from €200 |
| Kiwi Electronics (NL) | fallback for the bq24074 (Adafruit 4755) if DigiKey runs out |
| Mouser | doesn't ship Adafruit products to private customers in the EU |
| Pimoroni (UK) | customs since Brexit |

## Power logger (INA228)

How much the light really draws from the cell, as a curve and as mAh per day: an Adafruit INA228 (15 mΩ shunt) in the cell's plus lead, read by the spare DevKit running [ESPHome](../firmware/esphome/power-logger.yaml). The INA228 integrates charge and energy in hardware, so the counters include every Wi-Fi peak between two readings.

```
cell ─ TP4056 ─ OUT+ ──► VIN+ [INA228 15 mΩ] VIN− ──► bq24074 LIPO
```

| Connection | From | To |
|---|---|---|
| measuring path (thick leads, screw terminals) | TP4056 **OUT+** | INA228 **VIN+** |
| | INA228 **VIN−** | bq24074 **LIPO** |
| bus voltage | solder the **VBUS** jumper on the back closed (VBUS = VIN+) | |
| I²C, STEMMA QT cable | INA228 VIN / GND / SDA (blue) / SCL (yellow) | logger DevKit 3V3 / G / GPIO 22 / GPIO 23 |
| common ground | logger DevKit **G** | the light's GND (− rail) |

- **Only GND is shared.** The logger DevKit runs on its own USB supply; its 3V3 goes to the INA228 and nowhere else.
- **The plus lead, not the supply line:** in the battery lead the logger sees discharging (positive) and charging (negative), including the charger's own draw. Between the bq24074's OUT and the buck-boost it would miss both.
- **Check:** the logger's console prints voltage, current and charge every 10 s; in Home Assistant the device *DoorMutex power logger* shows up under *Discovered*. First reading of the breadboard light on the cell (Wi-Fi connected, one lamp lit): about 9–10 mA at 4.0 V.

```bash
cd firmware/esphome
cp secrets.example.yaml secrets.yaml   # Wi-Fi and OTA password
esphome run power-logger.yaml           # or: docker run … ghcr.io/esphome/esphome run power-logger.yaml
```

## Safety for the battery build (stage 2)

- Use a new cell from a known manufacturer, and check it before use (see [README → Battery & safety](../README.md#battery--safety)).
- The cell is **always** behind a protection board, also on the breadboard.
- Don't leave the first charge cycles unattended; put the build on a non-flammable surface (a tile).
- Breadboard contacts only handle ~1 A. Wire the battery path (cell → protection → charger) with terminals or soldered leads, not through the breadboard.

A wiring mistake or a damaged cell can start a fire. You build and run the prototype at your own risk; this guide comes without warranty, as its [licence](../LICENSES/CC-BY-SA-4.0.txt) says.

## Next

The pin assignment respects the C6 strapping pins and puts the LEDs on LP GPIOs. Wiring diagrams for both stages, step by step and as a video: [wiring.md](wiring.md).
