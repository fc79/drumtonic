#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Drumtonic's cheat sheet: one HTML page that prints on an A4, front and back.

  make_cheatsheet.py VERSION [--repo DIR] [-o OUT.html]

The logo, the typeface and LIVE's screenshot come from the repository. On a screen the page follows the light or dark
theme; printed it is white (data-theme="dark" on <html>: black). tools/cheatsheet.sh makes the PDFs. When a gesture or
a knob changes, change it here too."""
import argparse, base64, re
from pathlib import Path

ap = argparse.ArgumentParser()
ap.add_argument("version")
ap.add_argument("--repo", type=Path, default=Path(__file__).resolve().parent.parent)
ap.add_argument("-o", "--out", type=Path, default=Path("cheatsheet.html"))
A = ap.parse_args()
b64 = lambda p: base64.b64encode((A.repo / p).read_bytes()).decode()
CH = [("BD", "#ff6b4a"), ("SD", "#ffa347"), ("CP", "#ffd63d"), ("CH", "#8ce04a"), ("OH", "#3de0d0"),
      ("LT", "#7c9cff"), ("MT", "#78baff"), ("HT", "#a5d4ff"), ("RS", "#b48cff"), ("CY", "#ff6fb5")]   # ui_fm1.c UI_CH


def logo():
    s = (A.repo / "assets/drumtonic/riga-su-chiaro.svg").read_text()
    s = re.sub(r'(<svg[^>]*?) width="[^"]*" height="[^"]*"', r'\1 class="logo" role="img"', s)
    return s.replace('fill="#000000"', 'fill="currentColor"').replace('fill="#e23a22"', 'style="fill:var(--logo)"')


def panel():
    P = []
    t = lambda x, y, s, c="": P.append(f'<text x="{x}" y="{y}" class="{c}">{s}</text>')
    P.append('<rect class="body" x="1" y="1" width="998" height="566" rx="40"/>')
    for x, y, n, d in [(84, 70, "MASTER", "volume"), (196, 70, "SELECT", "channel"), (84, 190, "PRESETS", "length"),
                       (196, 190, "ALGORITHM", "shift steps")]:
        P.append(f'<circle class="part" cx="{x}" cy="{y - 16}" r="24"/><path class="mark" d="M{x} {y - 37}v10"/>')
        t(x, y + 29, n, "b"); t(x, y + 48, d, "s")
    for x, n in [(90, "OCT−"), (190, "OCT+")]:
        P.append(f'<rect class="part" x="{x - 42}" y="266" width="84" height="40" rx="9"/>'); t(x, 293, n, "b")
    P.append('<rect x="272" y="26" width="284" height="284" rx="16" fill="#000"/>'
             f'<image x="282" y="36" width="264" height="264" href="data:image/png;base64,{b64("docs/screens/live.png")}"/>')
    for i, x in enumerate([628, 732, 836, 940]):
        P.append(f'<circle class="part" cx="{x - 4}" cy="54" r="24"/><path class="mark" d="M{x - 4} 33v10"/>')
        t(x - 4, 99, f"KNOB {i + 1}", "b")
    rows = [[("FX", "effects"), ("SEL", "fill, yes"), ("ENV", "MIX"), ("LFO", "LFO"), ("EDIT", "SOUND"), ("GLO", "copy")],
            [("HOME", "LIVE"), ("SAVE", "all"), ("ARP", "repeat"), ("SEQ", "STEPS"), ("PLAY", "stop"), ("REC", "record")]]
    for r, row in enumerate(rows):
        for c, (n, d) in enumerate(row):
            x, y = 612 + c * 67, 126 + r * 96
            P.append(f'<rect class="part{" hot" if n in ("HOME", "GLO") else ""}" x="{x - 30}" y="{y}" width="60" height="84" rx="10"/>')
            k = " hot" if n in ("HOME", "GLO") else ""
            t(x, y + 36, n, "b" + k); t(x, y + 62, d, "s" + k)
    for i, x in enumerate([100, 156, 214, 332, 388, 500, 556, 614, 728, 784, 900]):
        f = f' style="fill:{CH[i][1]}"' if i < 10 else ""
        P.append(f'<rect class="part" x="{x - 24}" y="336" width="48" height="84" rx="20"{f}/>')
        t(x, 386, CH[i][0] if i < 10 else "ACC", "b" + (" on" if i < 10 else ""))
    for i in range(16):
        x = round(68 + 57.6 * i, 1)
        P.append(f'<rect class="part" x="{x - 25:.1f}" y="432" width="50" height="112" rx="20"/>'); t(x, 498, i + 1, "n")
    return ('<svg class="panel" viewBox="0 0 1000 568" role="img" aria-label="The FM-1 panel, each button with the page it '
            'opens and the black keys with their channels">' + "".join(P) + "</svg>")


def rows(*r):   # "keys": what they do; a | between keys is a +
    k = lambda s: " + ".join(f"<kbd>{x}</kbd>" for x in s.split("|"))
    return "<dl>" + "".join(f"<div><dt>{k(a)}</dt><dd>{b}</dd></div>" for a, b in r) + "</dl>"


def card(btn, name, *body):
    return f'<section><h2>{name}{f"<kbd>{btn}</kbd>" if btn else ""}</h2>{"".join(body)}</section>'


def knobs(*r):   # the four knobs, one line a bank
    named = any(a for a, _ in r)
    return ('<table><tbody>' + "".join("<tr>" + (f'<th scope="row">{a}</th>' if named else "") +
            "".join(f"<td>{x}</td>" for x in (b + ["–"] * 4)[:4]) + "</tr>" for a, b in r) + "</tbody></table>")


FRONT = f"""
<div class="top">{panel()}<div class="combos">
{card("", "Hold HOME, any page", rows(("white", "pick a pattern"), ("black", "solo the channel"), ("OCT− / +", "undo, redo"),
      ("REC", "pattern as last saved")))}
{card("", "GLO", rows(("GLO alone", "copy what you see"), ("GLO|key", "paste it there"), ("GLO|REC", "clear"),
      ("GLO|knob", "no motion, no LFO")))}
{card("", "Also held", rows(("SEL", "FILL"), ("LFO|knob", "put an LFO on it"), ("ACC|white", "accent the step"),
      ("a button", "0.4 s: its guide")))}
</div></div>
<div class="four">
{card("HOME", "Play live", rows(("white", "next pattern"), ("hold white", "tap others: a chain"), ("black", "mute"),
      ("OCT− / +", "patterns 1–16, 17–32")))}
{card("ARP", "Repeat", "<p>Tap ARP to switch it on or off.</p>", rows(("white 1–4", "held, on LIVE: the beat loops, 1/4 to 1/32"),
      ("black", "held, on STEPS: the channel repeats")))}
{card("SEQ", "Hold a step and turn", rows(("MICRO", "earlier, later"), ("RATCH", "1 to 8 hits"), ("RAMP", "hits up or down"),
      ("ALGORITHM", "its condition"), ("any knob", "on SOUND: a p-lock")))}
{card("REC", "Record", rows(("white 1–10", "play the channels (not on LIVE, SONG)"), ("knob", "record its motion"),
      ("REC again", "stop recording"), ("SAVE", "keep everything")))}
</div>"""

BACK = f"""<div class="three"><div>
{card("HOME", "LIVE", knobs(("", ["TEMPO", "SWING", "RESO", "FILTER"])),
      rows(("white", "pattern; OCT− / + for 1–16, 17–32"), ("hold white", "tap others: a chain"), ("black", "mute"), ("ARP", "beat repeat on, off"), ("GLO|white", "paste the pattern"), ("GLO|REC", "clear the pattern")))}
{card("HOME ×2", "SONG", rows(("PRESETS", "song 1–8"), ("SELECT", "row, or END"), ("white", "write the pattern; on END, add a row"),
      ("hold white", "tap others: write a chain"), ("ALGORITHM", "times ×1–64; on END, LOOP or STOP"), ("black", "mute in this row"), ("KNOB 1", "song tempo"),
      ("SEL", "play from this row"), ("REC", "record a song by playing it"), ("GLO|SEL", "insert the copied row"),
      ("GLO|REC", "delete the row; on END, the song")), "<p>To leave a song, pick a pattern: HOME + white.</p>")}
{card("HOME ×3", "SETTINGS", rows(("CLOCK", "INT, or EXT to follow a DAW"), ("REC", "GRID, or FREE to keep your timing")),
      "<p>Also CLEAR PATTERN, FACTORY KITS, CPU, VERSION. SELECT picks the row, SEL runs it.</p>")}
</div><div>
{card("SEQ", "STEPS", knobs(("Knobs", ["RATE", "MICRO", "REPEAT", "QUANT"]), ("Step held", ["RATE", "MICRO", "RATCH", "RAMP"])),
      rows(("white", "step on, off"), ("ACC|white", "accent"), ("OCT− / +", "steps 17–64"), ("PRESETS", "length, 1–64"), ("ALGORITHM", "shift the steps"),
      ("step|ALGO", "right: 95–5 %; left: FILL, NOT FILL, 1:2–8:8"), ("step|ARP", "ratchet, 1 to 8"), ("ARP|white 1–8", "note repeat rate"),
      ("step|GLO", "copy the step"), ("GLO|white", "paste the step"), ("GLO|black", "paste the channel’s part"), ("GLO|REC", "clear the channel")),
      "<p>SELECT past CY is ALL: length, shift and QUANT for every channel.</p>")}
{card("ENV", "MIX", knobs(("", ["LEVEL", "REV", "DLY", "PAN"])), rows(("white", "load kit 1–16"), ("GLO|white", "save the kit there"), ("GLO|REC", "erase the kit playing")))}
{card("LFO", "LFO", knobs(("", ["RATE", "SHAPE", "DEPTH", "SYNC"])), rows(("LFO|knob", "put an LFO on that knob, any page"), ("SELECT", "pick one of the 8"),
      ("GLO|white", "paste the LFO"), ("GLO|REC", "clear it")))}
</div><div>
{card("EDIT", "SOUND", knobs(("OSC", ["WAVE", "PITCH", "CLICK", "MIX"]), ("MOD", ["MOD", "AMT", "RATE"]), ("AMP", ["ATK", "DEC", "VEL"]),
      ("NOISE", ["FILT", "FREQ", "Q", "STER"]), ("N.ENV", ["ENV", "ATK", "DEC", "VEL"]), ("OUT", ["EQ F", "EQ G", "CHOKE", "DIST"]),
      ("CHANNEL", ["LEVEL", "PAN", "REV", "DLY"])), rows(("EDIT", "next bank; OCT− / + too"), ("step|knob", "lock that step’s value"), ("GLO|black", "paste the copied sound")))}
{card("EDIT, last bank", "LIBRARY", rows(("SELECT", "hear the next sound"), ("SEL", "load it"), ("GLO|SEL", "save the channel’s sound"), ("GLO|REC", "delete yours")))}
{card("FX", "FX", knobs(("REVERB", ["DECAY", "PRE DLY", "SIZE", "TONE"]), ("REVERB 2", ["HP IN", "MOD", "WIDTH"]), ("DELAY", ["TIME", "FDBK", "TONE", "TAPE"]),
      ("DELAY 2", ["HP IN", "PING", "TO REV", "BITS"]), ("MASTER", ["DRIVE", "FILTER", "RESO", "GAIN dB"]), ("COMP", ["THRESH", "RATIO", "ATTACK", "RELEASE"])),
      rows(("FX", "next bank; OCT− / + too"), ("ALGORITHM", "reverb type; on COMP, dry/wet"), ("PRESETS", "on COMP, sidechain high-pass")))}
{card("", "Good to know", rows(("HOME", "answers no, SEL answers yes"), ("OCT−", "held at power-on: USB rescue")),
      "<p>MIDI notes 36–45 are BD to CY. Close your DAW before a backup.</p>")}
</div></div>"""

CSS = """
/* VOICE a tool for the desk   IDEA the FM-1's own screen, as a printed card   PICTURE the panel with its pages written on it
   COLOUR black and white, the logo's orange for the two buttons of the combinations, the channels' colours on their keys
   TYPE Saira Condensed, the FM-1's screen   LAYOUT panel left, combinations right, playing below; the pages overleaf */
@font-face{font-family:Saira;font-weight:500;src:url(data:font/ttf;base64,@F5@)}
@font-face{font-family:Saira;font-weight:700;src:url(data:font/ttf;base64,@F7@)}
:root{--bg:#fff;--ink:#000;--sec:#4a4d52;--key:#ececec;--line:#000;--part:#fff;--logo:#e23a22;color-scheme:light}
:root[data-theme=dark]{--bg:#000;--ink:#f4f4f2;--sec:#a9acb1;--key:#2a2c30;--line:#74777c;--part:#17181a;--logo:#ff5f45;color-scheme:dark}
@media screen and (prefers-color-scheme:dark){:root:not([data-theme=light]){--bg:#000;--ink:#f4f4f2;--sec:#a9acb1;--key:#2a2c30;--line:#74777c;--part:#17181a;--logo:#ff5f45;color-scheme:dark}}
*{box-sizing:border-box;min-width:0;-webkit-print-color-adjust:exact;print-color-adjust:exact}
body{margin:0;background:var(--bg);color:var(--ink);font:500 18px/1.25 Saira,"Arial Narrow",sans-serif}
.sheet{max-width:1122px;margin:auto;padding:28px 34px}
header{display:flex;align-items:center;justify-content:space-between;gap:8px 24px;flex-wrap:wrap;margin-bottom:16px}
h1{font-size:20px;line-height:1;margin:0}
.logo{height:24px;width:auto;display:block}
h2 kbd{font-size:.85em}
h2{font-size:19px;line-height:1;margin:0 0 5px;padding-top:6px;border-top:2px solid var(--line);display:flex;justify-content:space-between;align-items:center;gap:8px}
p{margin:4px 0;color:var(--sec)}
dl{margin:0;display:grid;grid-template-columns:max-content minmax(0,1fr);gap:4px 9px;align-items:baseline}
dl div{display:contents}
dt{white-space:nowrap}
kbd{display:inline-block;font:700 .93em/1.16 Saira,"Arial Narrow",sans-serif;background:var(--key);border-radius:3px;padding:0 4px;white-space:nowrap}
dd{margin:0}
.top{display:grid;grid-template-columns:minmax(0,1fr) 278px;gap:26px;margin-bottom:20px}
.combos{display:grid;gap:10px;align-content:space-between;font-size:17px}
.four h2{font-size:22px;margin-bottom:8px}
.combos dl{gap:3px 9px}
.combos h2{font-size:21px;border-color:#ff5f45;border-width:4px}
.four{font-size:19.5px;line-height:1.28;display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:22px}
.three{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:26px;font-size:14.5px;line-height:1.2}
.three>div{display:flex;flex-direction:column;justify-content:space-between;gap:11px}
.three h2{font-size:18px}
.three dl{gap:3px 9px}
table{border-collapse:collapse;width:100%;table-layout:fixed;margin:2px 0 4px}
th{text-align:left;width:24%;font-weight:700}
td{color:var(--sec)}
th,td{padding:1px 0;border-bottom:1px solid var(--key);white-space:nowrap}
.panel{width:100%;height:auto;display:block}
.panel text{text-anchor:middle;fill:var(--ink);font:500 18px Saira,"Arial Narrow",sans-serif}
.panel .b{font-weight:700;font-size:20px}
.panel .n{font-weight:700;font-size:24px}
.panel .s{fill:var(--sec)}
.panel .on,.panel .hot{fill:#000}
.body{fill:none;stroke:var(--line);stroke-width:2}
.part{fill:var(--part);stroke:var(--line);stroke-width:1.6}
.panel rect.hot{fill:#ff5f45}
.mark{stroke:var(--ink);stroke-width:3}
@media screen and (max-width:980px){.top,.three{grid-template-columns:minmax(0,1fr)}.four{grid-template-columns:repeat(2,minmax(0,1fr))}.combos{grid-template-columns:repeat(auto-fit,minmax(250px,1fr))}.three{font-size:16px}.three>div{gap:20px}.sheet{padding:20px 16px}}
@media screen and (max-width:600px){.four{grid-template-columns:minmax(0,1fr)}.scroll{overflow-x:auto}.panel{width:820px}.pan{overflow-x:auto}}
@page{size:A4 landscape;margin:0}
@media print{.sheet{width:297mm;max-width:none;height:209.5mm;padding:8mm 9mm;overflow:hidden;background:var(--bg)}.sheet+.sheet{break-before:page}}
"""
head = lambda s: f"<header>{logo()}<h1>{s}</h1></header>"
html = f"""<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Drumtonic Cheat Sheet</title>
<meta name="claude:search" content="Cheat sheet for Drumtonic, drum machine firmware for the M-VAVE FM-1. A drawing of the panel with the page each button opens, the button combinations and every page's knobs and gestures. Prints on one A4, front and back; black or white on a screen. Also a quick reference or key map.">
<style>{CSS.replace("@F5@", b64("assets/fonts/SairaCondensed-Medium.ttf")).replace("@F7@", b64("assets/fonts/SairaCondensed-Bold.ttf"))}</style></head><body>
<main class="sheet">{head(f"M-VAVE FM-1 cheat sheet, Drumtonic {A.version}")}{FRONT.replace('<svg class="panel"', '<div class="pan" tabindex="0"><svg class="panel"', 1).replace("</svg><div class=\"combos\">", "</svg></div><div class=\"combos\">", 1)}</main>
<div class="sheet">{head("Every page: its four knobs and its gestures")}{BACK}</div>
</body></html>"""
A.out.write_text(html)
print(A.out, len(html) // 1024, "KB")
