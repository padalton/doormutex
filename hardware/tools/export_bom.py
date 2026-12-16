# SPDX-FileCopyrightText: 2026 The DoorMutex contributors
# SPDX-License-Identifier: CERN-OHL-S-2.0
"""Writes the bill of materials of PCB v1 from design.py and parts.py.

    python3 hardware/tools/export_bom.py            # write
    python3 hardware/tools/export_bom.py --check    # fail if what is in the repository is out of date

  hardware/bom.csv      every part of the board – assembled by JLCPCB, soldered
                        by hand or not fitted – with its maker, the maker's
                        part number, the LCSC number and a data sheet; then
                        what a light needs besides the board
  hardware/README.md    the table of bought parts, between its two markers

Needs nothing but Python: the circuit is design.py, and gen_schematic.py
checks that the schematic is exactly that. export_jlc.py compares the
order's BOM with this one.
"""

import csv
import io
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
HW = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import design  # noqa: E402
import parts  # noqa: E402

BOM = os.path.join(HW, "bom.csv")
README = os.path.join(HW, "README.md")
BEGIN = "<!-- BEGIN PARTS – written by hardware/tools/export_bom.py, do not edit -->"
END = "<!-- END PARTS -->"

JLCPCB, BY_HAND, NOT_FITTED, OFF_BOARD = "JLCPCB", "by hand", "not fitted", "not on the board"
HEADER = ["Designator", "Qty", "Value", "Description", "Manufacturer", "Part number", "LCSC", "Fitted", "Data sheet"]


def order(ref):
    return ref.rstrip("0123456789"), int("0" + ref.lstrip("ABCDEFGHIJKLMNOPQRSTUVWXYZ"))


def fitted(p):
    if p["dnp"]:
        return NOT_FITTED
    return BY_HAND if p["ref"] in design.HAND_SOLDERED else JLCPCB


def groups():
    """The board's parts, one group per part and way of fitting: [(refs, values, lcsc, fitted)]."""
    found, unknown = {}, []
    for p in design.parts:
        ref = p["ref"]
        if ref.startswith("#") or p["lib_id"] == "Connector:TestPoint":
            continue  # power flags and bare pads are not parts
        if p["lcsc"] and p["lcsc"] not in parts.PARTS:
            unknown.append(f"{ref} ({p['lcsc']})")
        if not p["lcsc"] and ref not in parts.GENERIC:
            unknown.append(ref)
        g = found.setdefault((p["lcsc"] or ref, fitted(p)), {"refs": [], "values": [], "lcsc": p["lcsc"]})
        g["refs"].append(ref)
        if p["value"] not in g["values"]:
            g["values"].append(p["value"])
    if unknown:
        sys.exit("not in parts.py: " + ", ".join(unknown))
    unused = set(parts.PARTS) - {g["lcsc"] for g in found.values()}
    if unused:
        sys.exit("in parts.py, but not in the design: " + ", ".join(sorted(unused)))
    rows = [(sorted(g["refs"], key=order), g["values"], g["lcsc"], how) for (_, how), g in found.items()]
    return sorted(rows, key=lambda r: order(r[0][0]))


def bom_text():
    out = io.StringIO()
    w = csv.writer(out, lineterminator="\n")
    w.writerow(HEADER)
    for refs, values, lcsc, how in groups():
        maker, number, what, sheet = parts.PARTS[lcsc] if lcsc else ("", "", parts.GENERIC[refs[0]], "")
        w.writerow([",".join(refs), len(refs), " / ".join(values), what, maker, number, lcsc, how, sheet])
    for qty, what, maker, number, sheet in parts.OFF_BOARD:
        w.writerow(["", qty, "", what, maker, number, "", OFF_BOARD, sheet])
    return out.getvalue()


def spans(refs):
    """R1, R2, R3, R7 -> R1–R3, R7"""
    out, run = [], []
    for ref in sorted(refs, key=order) + [None]:
        if run and ref and order(ref)[0] == order(run[-1])[0] and order(ref)[1] == order(run[-1])[1] + 1:
            run.append(ref)
            continue
        if run:
            out.append(run[0] if len(run) == 1 else f"{run[0]}, {run[1]}" if len(run) == 2 else f"{run[0]}–{run[-1]}")
        run = [ref]
    return ", ".join(out)


def table():
    """The bought parts for the README: one row per part, the chip resistors and capacitors as two rows."""
    rows, series = [], {}
    for refs, _, lcsc, _ in groups():
        if not lcsc:
            continue
        maker, number, what, sheet = parts.PARTS[lcsc]
        if sheet in parts.SERIES:
            s = series.setdefault(sheet, {"maker": maker, "what": what.split()[0], "refs": [], "numbers": set()})
            s["refs"] += refs
            s["numbers"].add(number[:parts.SERIES[sheet]] + "…")
            continue
        row = rows[-1] if rows and rows[-1][2] == number else None
        if row:  # the same part fitted and not fitted
            row[3] += refs
        else:
            rows.append([what, maker, number, list(refs), sheet])
    for sheet, s in series.items():
        rows.append([f"Chip {s['what'].lower()}s", s["maker"], ", ".join(sorted(s["numbers"])), s["refs"], sheet])
    lines = ["| Part | Maker | Maker's part number | On the board | Data sheet |", "|---|---|---|---|---|"]
    for what, maker, number, refs, sheet in rows:
        lines.append(f"| {what} | {maker} | `{number}` | {spans(refs)} | [PDF]({sheet}) |")
    for _, what, maker, number, sheet in parts.OFF_BOARD:
        if maker:
            lines.append(f"| {what} | {maker} | {number} | – (on its cable in J2) | [maker's page]({sheet}) |")
    return "\n".join(lines)


def readme_text():
    text = open(README, encoding="utf-8").read()
    if BEGIN not in text or END not in text:
        sys.exit(f"markers not found in {os.path.relpath(README)}")
    head, rest = text.split(BEGIN, 1)
    return head + BEGIN + "\n" + table() + "\n" + END + rest.split(END, 1)[1]


def main():
    wanted = {BOM: bom_text(), README: readme_text()}
    if "--check" in sys.argv[1:]:
        stale = [os.path.relpath(path) for path, text in wanted.items()
                 if not os.path.exists(path) or open(path, encoding="utf-8").read() != text]
        if stale:
            sys.exit("out of date: " + ", ".join(stale) + " – run python3 hardware/tools/export_bom.py")
        return
    for path, text in wanted.items():
        with open(path, "w", encoding="utf-8") as f:
            f.write(text)
    n = len(groups())
    print(f"{os.path.relpath(BOM)}: {n} lines of the board, {len(parts.OFF_BOARD)} besides it")


if __name__ == "__main__":
    sys.exit(main())
