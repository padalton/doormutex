<!--
SPDX-FileCopyrightText: 2026 The DoorMutex contributors
SPDX-License-Identifier: CC-BY-SA-4.0
-->

# Enclosure v0

A parametric miniature traffic light in OpenSCAD, in two builds: for [PCB v1](#pcb-build) (the default) and for the **breadboard build** – ready-made modules from the [parts list](../docs/breadboard.md). Everything prints without supports on a Prusa MK3S (PETG, 0.4 mm nozzle). The renderings show the PCB build; the parts' notes, the shopping list and the assembly below describe the breadboard build, and what differs for the PCB is in the next section.

<p>
<img src="images/assembly.png" alt="Assembly from the front" width="240">
<img src="images/exploded.png" alt="Exploded view" width="240">
<img src="images/assembly-back.png" alt="Assembly from behind" width="240">
</p>

<p>
<img src="images/light-desk.jpg" alt="The first printed light lying on a desk, seen from the front: black shell, three lenses with concentric rings, the green one lit, the e-ink sign in its window showing Herein until Wednesday 08:00" width="240">
<img src="images/pcb-v1-in-shell.jpg" alt="The shell from behind with the back cover off: PCB v1 screwed in as the back wall of the chambers, an 18650 cell in its holder, the USB-C socket at the bottom edge between two heat-set inserts" width="240">
<img src="../docs/images/light-stairwell-side.jpg" alt="The light on a white steel stair railing, seen from the side: the visors over the three lamps, the side plate with its magnets against the railing post" width="240">
</p>

*The first light, 2026-12-15: the first print with the first board in it, and where it hangs – on the stair railing, held by the side plate's magnets.*

**Status: v0.** The PCB build has been printed once and holds the first light: lenses, visors, the e-paper module and the board fit, the display window lines up. What the assembly showed is in the model but has not been printed again: [the e-ink screws' holes](#to-buy), the cover screws' holes, and [how the board goes in](#assembly). The light sensor needs a [light guide](#light-guide) in its pinhole. The breadboard build has not been printed: its modules are in the model as measured on the parts or as their makers' drawings give them (see [below](#measured-and-still-to-verify)), and the back cover's layout follows from that – print it and try the modules on it before wiring anything.

## PCB build

`build = "pcb"` (the default) is for [PCB v1](../hardware/README.md#pcb-v1); `build = "breadboard"` keeps the module version described below.

- The board lies against the back of the reflector cones, held by four bosses of the front shell (M2.5 self-tapping, nylon at the top: the antenna is 11 mm away). The cones' back opening is 7 mm for the two SMD LEDs.
- The sign is 66 mm high (52 in the breadboard build): the e-paper module hangs upside down, its PH2.0 plug at the top, the board's socket above it. The cable turns over in the 9 mm between the plug and the chamber wall and lies behind the module. The light is 206 mm tall.
- A 2.4 mm pinhole in the front face, in the top corner of the green chamber, and behind it a hood around the light sensor on the board (2.35 mm tall), which keeps the lamps' light away from it. The hood ends 1 mm above the board. A piece of acrylic rod in the hole brings the light to the sensor, see [Light guide](#light-guide).
- USB-C in the middle of the bottom: the socket's mouth is 0.1 mm above the bottom wall, the recess for the plug ends 0.6 mm in front of it. A 2 mm hole through the bottom wall and the foot for a pin to press the INFO button; pin holes in the back cover for RESET and BOOT.
- The corner ribs (cover, foot and side screws) start behind the board.
- **The board sets the height.** From the USB-C socket's mouth (0.6 mm past the bottom edge) to the tip of the antenna (4.8 mm past the top edge) the board takes 196.9 mm of the 202.4 mm inside. The socket sits 0.1 mm above the bottom wall; the spare 5.4 mm are above the antenna, under the roof. `roof_h = 1` would make the light 202 mm tall and leave 1.4 mm there – not worth the antenna's clearance. A shorter light needs a new board: the lamps' pitch and the sign's height are the board's.
- **The board in the model is the real one:** [`hardware/tools/export_scad.py`](../hardware/tools/export_scad.py) writes every part of the KiCad board as a box (outline, height, side) into the marked block of `doormutex.scad` and fails if the model's board parameters (`pcb_holes`, `pcb_buttons`, `pcb_als` …) differ from the board. Run it after changing the placement; the collision check below then tests the shell against every one of them.

## Parts

| Part (`part=`) | Qty | Material | On the bed | Notes |
|---|---|---|---|---|
| `front` | 1 | PETG or PLA, dark grey/black | front face | shell with three reflector cones, chamber walls, display window, corner ribs for all screws |
| `back` | 1 | PETG or PLA, dark grey/black | outer face | back cover; carries DevKit, charger, fuel gauge, buck-boost, light sensor, cell holder, info button |
| `visor` | 3 | PETG or PLA, dark grey/black | ring | clamps the lens; fixed with two filament dowels |
| `diffuser` | 3 | transparent PETG | smooth side | 1.2 mm lens with concentric rings inside |
| `foot` | 1 | PETG or PLA, dark grey/black | shell side | 2 magnets, USB-C slot, groove for a cable tie |
| `side_plate` | 0–1 | PETG or PLA, dark grey/black | shell side | 4 magnets for a steel railing; `side_plate = "right"`, `"left"` or `"none"` |
| `eink_washer` | 0–4 | any | flat | 1.2 mm washer under the head of an e-ink screw that is too long for its hole – see [To buy](#to-buy) |
| `fit_test` | 1 | the shell material | lens seat | test piece for the fits – print it first, see [Fit test](#fit-test) |

`part="assembly"`, `"exploded"` and `"collisions"` are views and a check, not printable.

## To buy

| Item | Qty | Note |
|---|---|---|
| Neodymium disc magnets **Ø 15 × 3 mm, N52** | 2 (foot) + 4 (side plate) | other sizes: change `magnet_d` / `magnet_h`; the side plate has its own diameter (`side_magnet_d`, see [Door frame](#door-frame)). Ø 12 × 3 mm N45 discs, the first choice, felt too weak |
| Heat-set inserts M3, short (e.g. M3 × 5.7 mm, 4.0 mm hole) | 4 | or `cover_screw = "self_tap"` and plain M3 screws |
| M3 × 6 or × 8 countersunk | 4 | back cover. The cover takes 1.8 mm of the screw. In the first print the holes ended at the inserts (6.5 mm, about 5 once an insert is in): M3 × 6 fit, M3 × 10 stood 3 mm proud. The holes now go on to 9 mm |
| M3 × 10 countersunk | 2 + 2 | foot, side plate (cut their own thread in the ribs) |
| M2 × 4, or M2 × 6 countersunk with the four printed washers | 4 | e-ink module. The holes are 3.2 mm deep – there is only the front wall behind the standoffs – and the module's board takes 1.6 mm of the screw: a longer screw stands on the bottom of its hole and the module rattles. In the first print (holes 2.9 mm deep) M2 × 6 countersunk were 1 mm too long; with the washers they hold |
| M2.5 × 6 or × 8, two of them nylon | 4 | the board (PCB build); the bosses' holes are 8 mm deep and the board takes 1.6 mm. The nylon ones go to the top, next to the antenna; they cut no thread, so run a steel screw in and out first |
| M2.5 × 5 | 6–8 | charger, fuel gauge, light sensor (breadboard build only) |
| Rubber or silicone sheet, 0.5–1 mm | ~45 × 45 mm + 40 × 190 mm | anti-slip pad for the contact faces |
| Clear acrylic (PMMA) round rod, Ø 2 mm | 17 mm | [light guide](#light-guide) for the light sensor (PCB build) |
| Velcro strap, 10–12 mm | ~25 cm | holds the cell holder |
| 1.75 mm filament | 6 × 3 mm | dowels for the visors |
| 5 mm LEDs red / yellow / green | 1 each | from the breadboard kit |

## Print settings

- **Print time and filament** (PCB build, Prusa MK3S): **11 h 50 min and 134 g** of black PLA for all the black parts, the two magnet plates (foot and side plate) included; **37 min and 4 g** of transparent PETG for the three lenses.
- **Layer height 0.2 mm**, 4 perimeters (walls are 1.8 mm = 4 × 0.45 mm), 15–20 % infill. The shell prints front face down: smooth, sharp front, no supports. Front, back and side plate are exported with their length along X – 206 mm fit the 250 mm of the MK3S bed easily, the 210 mm in Y only without a skirt. Behind each lens pocket a 45° cone leads to the reflector, not a flat ledge; the lens stops on it flush with the front face.
- **Lenses:** transparent PETG, 100 % infill, smooth side on a smooth sheet. An extrusion multiplier of 112 % gave clear lenses in Prusament PETG Clear that still fit the seat. `lens_t` 1.2 won a print test of 0.8, 1.0 and 1.2 mm; try `diffuser_pitch` in a test print.
- **Embedded magnets** (`magnet_embed = true`, default): the foot and the side plate print with the shell side on the bed, so the recess for the pad is open at the top. The pockets end at **3.75 mm**: add a *pause* (M601) before the layer that closes them (the one at 4.0 mm with 0.2 mm layers). Check in the slicer preview that the pockets are still open in the layer below. Drop the magnets in and resume – no glue needed; the 0.6 mm skin of the contact face is printed over them. The magnets stick to the MK3S steel sheet through the 0.6 mm under them; that is harmless but makes removal a bit harder. N52 discs are rated to about 65 °C, and a PETG bed is hotter (85 °C). To be safe, turn the bed down to about 60 °C at the pause, print these two parts in PLA, or glue the magnets in afterwards (`magnet_embed = false`).
- With `magnet_embed = false` the pockets are open and the magnets go in with a drop of CA glue or epoxy.
- **Tolerances:** `tol` (sliding fits, default 0.1) and `press_tol` (LEDs, 0.05). Calibrate both with the [fit test](#fit-test) before the full shell – in the material you print the shell with.

### Fit test

`part="fit_test"`: a 118 × 71 mm plate plus a loose pin, about 1.5 h and 19 g at 0.2 mm (PrusaSlicer, MK3S speeds). Print it in the shell material with the same settings as the shell. Every hole is a step wider than the one before; the number next to it is engraved on the plate.

<img src="images/fit-test.png" alt="Fit test plate seen from above" width="480">

| Row | Numbers | Test | Take | Set |
|---|---|---|---|---|
| LED (front) | radial clearance 0.05–0.25 | push a 5 mm LED in from below | the tightest hole the LED goes into by hand and stays in | `press_tol` |
| pin | radial clearance 0.1–0.3 | the loose pin | the tightest hole the pin slides into without force | `tol` |
| bosses, left three | hole Ø 3.8 / 4.0 / 4.2 | press an M3 heat-set insert in with the soldering iron | straight, flush, no plastic bulging out at the top | `cover_hole_d` (insert) |
| bosses, right three | hole Ø 2.4 / 2.6 / 2.8 | screw an M3 screw in | goes in by hand without cracking the boss and holds firmly | `m3_hole_d` |
| small standoffs | hole Ø 2.0 / 2.2 / 2.4 | screw an M2.5 screw in | same as above | `m25_hole_d` |
| magnet pockets | radial clearance 0.1 / 0.15 / 0.2 | drop a 15 × 3 mm magnet into the pocket | falls in by itself, but doesn't rattle – that's what the print pause needs | `magnet_tol` |
| lens seat | `tol` | on the bed side; put a printed `diffuser` in once the PETG is there | the lens lies flat in the seat with a little play | `tol` |

The defaults come from a PLA fit test on a Prusa MK3S (0.2 mm layers): LED 0.05, pin 0.1, inserts 4.0 (all three sizes worked at 270 °C), M3 2.8, M2.5 2.4, magnets 0.15 (0.1 works but needs a precise drop; tested with Ø 12 mm discs, before the change to Ø 15 mm). Another printer or filament: print the plate once and set your own values.

The magnet pockets also test the holding force: with a magnet in, hold the plate with the bottom (0.6 mm skin) against the railing.

### PETG or PLA

Everything except the lenses can be printed in PLA as well:

- **Heat:** PLA softens from ~55 °C. Indoors that is no problem – the DevKit, the dimmed LEDs and even charging at 1 A stay far below. Keep a black PLA shell out of direct sunlight, e.g. behind a window in summer.
- **Screws:** PLA is more brittle. The M3 screws of the foot and the side plate cut their own thread into the corner ribs – tighten them by hand only. Heat-set inserts melt into PLA easily (~200 °C on the soldering iron).
- **Magnets:** the print pause works the same.
- **Lenses stay transparent PETG.** Clear PLA prints cloudier and yellows over time; PETG lets noticeably more light through.

## Assembly

1. Push the three LEDs into the cones from behind until the flange sits on the cone; bend the leads.
2. Screw the e-ink module onto its standoffs behind the window (M2 – [the length matters](#to-buy)). The module must not move when the screws are tight.
3. Insert the lenses from the front (rings inwards), put two dowels into each visor, press the visors on. In the first print the dowels alone hold the visors well. The dowel holes go through the front wall: a dowel can be pushed out again from inside, and glue or a small screw from inside can be tried instead.
4. Melt the inserts into the four corner ribs.
5. Mount the modules on the back cover:
   - DevKit with the component side towards the cover, USB-C at the bottom: it snaps under the two lips at its top corners, the antenna between them;
   - charger with its DC jack and USB-C socket pointing up, fuel gauge, light sensor (on the bracket, sensor facing up to the window in the top wall);
   - buck-boost on a foam pad in the marked frame, info button in its frame;
   - cell holder with a velcro strap through the four slots.
6. Wire everything, close the cover with four M3 × 6 or × 8.
7. Glue the rubber pads into the recesses of the foot and side plate, screw them on (M3 × 10).

**PCB build:** steps 1 and 5 fall away and there is nothing to wire – the LEDs and everything else are on the board. After the e-ink module (plug its cable in first) and the lenses:

- Plug the e-paper cable into the board's socket J2.
- **Put the board in with its USB-C end first, at an angle, and lower the antenna end last – never the other way round.** The USB-C socket reaches past the board's bottom edge and has to slide down to the bottom wall; the room to tilt the board is at the top, where 5 mm are spare above the antenna. Thread it in slowly: the e-paper cable folds behind the module, and nothing may press on the antenna.
- Four M2.5 screws into the bosses, the two nylon ones at the top next to the antenna; then the back cover.
- The [light guide](#light-guide) goes in last, from the front.

<p><img src="images/exploded-breadboard.png" alt="Exploded view of the breadboard build: the back cover with its posts, standoffs and the cell holder's cradle, the shell, lenses, visors and the foot" width="240"></p>

Charging in place: the foot's slot leaves the USB-C socket open towards the back. On top of a post an angled (90°) plug fits; with a straight cable, lift the light off.

### Light guide

PCB build. Through the open pinhole the light sensor gets hardly any light. A piece of clear acrylic rod, Ø 2 mm, in the 2.4 mm hole changes that: in the first light, at the same room light, the sensor got about 20 times as much.

1. **Length: 17 mm** in both lights built so far. Check yours: push the rod in straight and gently until it meets resistance (18 mm there), mark it at the front face and take 1 mm off. It must not press on the sensor.
2. **Ends:** saw the rod rather than snipping it, acrylic splinters. The ends have to be smooth and clean: sand them (400, then 1000 grit) or melt them smooth briefly with a lighter.
3. **Try it before you glue it.** Then a small drop of wood or craft glue at the rim of the hole. Keep glue off both ends of the rod, and use no superglue: its vapour can cloud the acrylic.
4. **Calibrate every light on its own.** Hold a phone with a lux meter app next to the rod, facing the same way, where the light will hang and in normal room light. New `sensor_factor` = old factor × phone ÷ the light's reading; set it in Home Assistant or [on the console](../firmware/README.md#settings), and read the light again a quarter of a minute later.

The two lights came out at 11.9 and 5.6, so there is no value for everybody; the firmware's default of 25 is for the hole without a rod. Don't calibrate with a desk lamp pointing at the light: the rod takes in mostly what comes from straight ahead, a phone sees much wider, and the result then depends on the angle. Dim light is what counts – from 200 lx up the lamps are at the full setting anyway.

## Parameters

All parameters are Customizer-compatible (also the MakerWorld configurator). The most important ones:

| Parameter | Default | What |
|---|---|---|
| `build` | `pcb` | `pcb` or `breadboard` – what goes inside |
| `width`, `chamber_h`, `sign_h`, `roof_h` | 45, 45, 52, 5 | outer size; height = roof + 3 chambers + sign = 192 mm (breadboard build) |
| `sign_h_pcb` | 66 | the sign in the PCB build: 206 mm in total |
| `depth` | 45 | incl. back cover, in both builds |
| `wall`, `front_wall` | 1.8, 2.4 | wall thicknesses |
| `lens_d`, `lens_t`, `cone_depth` | 30, 1.2, 15 | lens and reflector |
| `visor_len`, `visor_cover`, `visor_slant` | 15, 200°, 35° | visor shape |
| `eink_*` | Waveshare 1.54″ V2 | module, panel and active area, pitch of the mounting holes |
| `devkit`, `devkit_antenna`, `usb_x`, `devkit_buttons` | ESP32-C6-DevKitC-1 | board size, antenna past its top edge, USB-C socket, pin holes for BOOT/RESET |
| `charger`, `holder`, `gauge`, `boost`, `als` | Adafruit modules, buck-boost | footprints on the back cover |
| `magnet_d`, `magnet_h`, `magnet_skin`, `magnet_embed` | 15, 3, 0.6, true | magnet pockets |
| `foot_magnets`, `side_magnets` | 2, 4 positions | where the magnets go |
| `side_plate` | `right` | `none`, `left`, `right` |
| `side_magnet_d` | 15 | magnet diameter in the side plate, see [Door frame](#door-frame) |
| `tol`, `press_tol` | 0.1, 0.05 | fits |
| `m3_hole_d`, `m25_hole_d` | 2.8, 2.4 | holes for screws that cut their own thread |

## Mass and holding force

Volumes from the exported STL files (upper bound: 100 % infill, PETG 1.27 g/cm³):

| | g |
|---|---|
| front 75, back 23, foot 8, 3 visors 8, 3 lenses 3 | **~117** |
| side plate | 42 |
| electronics (DevKit, e-ink, charger, holder, sensors, wires) | ~40 |
| 18650 cell | ~45 |
| magnets (4 g each) | 8 / 24 |
| **total**, foot only / with side plate | **~210 / ~270** |

With real infill the printed parts weigh ~20–30 % less. On the side wall the magnets carry ~2.7 N through friction: with a rubber pad (μ ≈ 0.6) and a safety factor of 3 they need ~13 N pull (~1.3 kg), without a pad ~2.7 kg. A Ø 15 × 3 mm N52 disc is rated about 3.7 kg on thick steel in direct contact; behind 0.6 mm PETG and a 1 mm pad expect only a quarter to a third of that – ~3.5–5 kg for the four. The Ø 12 × 3 mm N45 discs tried first felt too weak. The [hardware notes](../hardware/README.md#magnet-mount) explain the estimate; the tolerance print checks it on the real railing.

### Door frame

A steel door frame is thin sheet metal (~1–1.5 mm), and a stainless one may be weakly magnetic or not at all. Settings for the side plate there:

- `side_plate = "left"` or `"right"` – the side that faces the frame, seen from the front.
- The default **Ø 15 × 3 mm N52** discs, or `side_magnet_d = 20` with **Ø 20 × 3 mm** ones. On thin sheet a wider disc holds better than a thicker one: the sheet saturates, and a wider disc spreads the flux over more steel. The 3 mm height keeps the plate as thick as before, so the pause height for embedded magnets stays the same.
- `magnet_skin` stays at 0.6 mm (3 layers at 0.2 mm). The pad adds its own thickness to the gap – 0.5 mm silicone holds noticeably better than 1 mm.
- **Test the frame first** with any magnet. If it barely sticks, the frame is austenitic stainless steel (1.4301/304) and no magnet will hold the light; glue a thin steel plate onto the frame (VHB tape) and put the light on that.
- A slamming door shakes the frame; the pad's friction keeps the light from sliding down. To take the light off (cell swap), tilt it away from the frame from one end instead of pulling it straight off.

## Measured and still to verify

Measured on the parts on 2026-12-10, and compared with the makers' drawings where there is one:

| Part | In the model | Source |
|---|---|---|
| Waveshare 1.54″ V2 module | board 33.3 × 48.8 mm (mounted rotated), glass 32 × 37.5 × 1.2 mm, 3 mm holes on a 28 × 43 mm pitch; the active area lies 3.2 mm off the board's centre towards the plug | measured; holes and window checked in the first print |
| ESP32-C6-DevKitC-1 | board 25.5 × 52.2 mm, antenna 6.35 mm past the top edge, USB-C sockets 7.2 mm off the centre, BOOT and RESET 5 mm off the centre and 12.75 mm above the bottom edge | measured (25.5 × 52.2, 58.3 with antenna); the rest from [Espressif's drawing](https://dl.espressif.com/dl/schematics/esp32-c6-devkitc-1-dimensions_v1.2.pdf), which has 25.4 × 51.8 |
| Adafruit 4755 (charger) | board 33.0 × 38.1 mm, 2.5 mm holes 2.54 mm from the edges, 40 mm over the DC jack | [Adafruit's board file](https://github.com/adafruit/Adafruit-BQ24074-PCB); measured 33 × 40 |
| 18650 holder | 21 × 76 × 20.5 mm | measured |
| TPS63020 module | 16 × 24 mm | measured |

Still open:

- **The breadboard build's back cover has not been printed.** The model first had the DevKit's buttons, its USB-C socket and the charger's holes in the wrong places and no antenna past the board's edge; the cover has been laid out again from the values above. Check on a print: the DevKit under its lips, the two upper posts on the module's shield can, the pin holes over BOOT and RESET, the charger on its four standoffs.
- The cell holder is 20.5 mm deep and leaves about 3 mm behind the yellow and red LEDs: bend their leads flat right behind the LED.
- In the PCB build the e-paper module's lower edge is 0.1 mm above the bottom wall. It fits in the first print; the module's 3 mm holes leave it some play on M2 screws until they are tight. The deeper screw holes (3.2 mm) and the washers have not been printed yet.
- **The light sensor's pinhole** lets too little light through on its own: about 1 lx where the sensor read 30 lx open on the bench. With a [light guide](#light-guide) the sensor follows the room (2026-12-30, two lights). Open: a comparison in daylight, and whether a rod in a tighter hole gives the same factor in every light.
- Adafruit 5580 / 4162: hole positions (Adafruit's usual 0.1″ from the edges is assumed).
- Whether the light sensor gives useful values through the top window (it sees the ceiling light, not the hallway).
- Antenna: the DevKit's antenna ends about 9 mm above the sign, behind the green chamber, and the charger starts 1.5 mm above its tip; with the side plate on a steel rail, check RSSI.

## Rendering

```sh
enclosure/render.sh            # STL for every part + PNG previews in enclosure/build/
```

`render.sh` needs OpenSCAD with the Manifold backend (2025 or newer). It fails on any OpenSCAD warning and when what goes inside overlaps the printed parts or the parts overlap each other (`part="collisions"` must be empty) – checked for both builds. It also fails when a part gets an overhang nobody has looked at: [`overhangs.py`](overhangs.py) finds every region of an STL that faces down above the bed and is flatter than 45°, and each one must be listed in [`overhangs.txt`](overhangs.txt) with the reason why it prints without supports – again for both builds (needs Python 3). `BUILD=breadboard enclosure/render.sh` renders the breadboard build's parts. CI runs it in the pinned `openscad/openscad` container and uploads the STLs and previews as the `enclosure` artifact.

Licence: [CERN-OHL-S-2.0](../LICENSES/CERN-OHL-S-2.0.txt) for the model, this text CC BY-SA 4.0.
