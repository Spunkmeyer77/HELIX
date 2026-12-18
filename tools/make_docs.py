#!/usr/bin/env python3
"""Writes docs/HELIX User Manual.pdf and docs/HELIX Update History.pdf. The pictures are
drawn by the real panel script (tools/preview.js). Needs reportlab, cairosvg and node."""
import io
import subprocess
from pathlib import Path

import cairosvg
from reportlab.lib.colors import HexColor
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.platypus import Image, KeepTogether, Paragraph, SimpleDocTemplate, Spacer, Table, TableStyle

ROOT = Path(__file__).resolve().parent.parent
VERSION = (ROOT / "VERSION").read_text().strip()
INK, BLUE, GREY, DARK = HexColor("#1b1e23"), HexColor("#0b6fa4"), HexColor("#59616d"), HexColor("#1b1e23")
W = A4[0] - 104
body = ParagraphStyle("b", fontName="Helvetica", fontSize=10.5, leading=15, textColor=INK, spaceAfter=6)
bullet = ParagraphStyle("u", parent=body, leftIndent=14, bulletIndent=3, spaceAfter=3)
h1 = ParagraphStyle("h", fontName="Helvetica-Bold", fontSize=16, leading=20, textColor=BLUE, spaceBefore=14, spaceAfter=7)
code = ParagraphStyle("c", parent=body, fontName="Courier", fontSize=9.5, leading=13, backColor=HexColor("#e8eef3"), borderPadding=6, spaceBefore=6, spaceAfter=10)
cell = ParagraphStyle("t", parent=body, fontSize=9.5, leading=12.5, spaceAfter=0)
cap = ParagraphStyle("cap", parent=body, fontSize=9, leading=12, textColor=GREY)

P = lambda t: Paragraph(t, body)
B = lambda *ts: [Paragraph(t, bullet, bulletText="\u2022") for t in ts]
N = lambda *ts: [Paragraph(t, bullet, bulletText=f"{i}.") for i, t in enumerate(ts, 1)]


def picture(mode, caption):
    svg = subprocess.run(["node", str(ROOT / "tools" / "preview.js"), mode], check=True, capture_output=True).stdout
    png = cairosvg.svg2png(bytestring=svg, scale=3)
    return [Image(io.BytesIO(png), W, W * 169 / 700), Paragraph(caption, cap), Spacer(1, 4)]


def table(rows, widths):
    t = Table([[Paragraph(c, cell) for c in r] for r in rows], colWidths=[W * w for w in widths])
    t.setStyle(TableStyle([("VALIGN", (0, 0), (-1, -1), "TOP"), ("LINEBELOW", (0, 0), (-1, -1), 0.4, HexColor("#c8d0d8")),
                           ("LEFTPADDING", (0, 0), (-1, -1), 4), ("TOPPADDING", (0, 0), (-1, -1), 4), ("BOTTOMPADDING", (0, 0), (-1, -1), 4)]))
    return [t, Spacer(1, 6)]


def logo():
    svg = (ROOT / "assets" / "tl_logo_ink.svg").read_bytes().replace(b"#1d1d1d", b"#ffffff")
    return Image(io.BytesIO(cairosvg.svg2png(bytestring=svg, output_width=900)), 152, 25)


def title(sub):
    big = ParagraphStyle("T", fontName="Helvetica-Bold", fontSize=26, leading=30, textColor=HexColor("#ffffff"))
    small = ParagraphStyle("S", fontName="Helvetica", fontSize=11, leading=15, textColor=HexColor("#8fdcff"))
    t = Table([[[Paragraph("HELIX", big), Paragraph(f"{sub} &nbsp; v{VERSION}", small)], logo()]], colWidths=[W - 172, 172])
    t.setStyle(TableStyle([("BACKGROUND", (0, 0), (-1, -1), DARK), ("VALIGN", (0, 0), (-1, -1), "MIDDLE"), ("LEFTPADDING", (0, 0), (0, 0), 14),
                           ("TOPPADDING", (0, 0), (-1, -1), 12), ("BOTTOMPADDING", (0, 0), (-1, -1), 14)]))
    return [t, Spacer(1, 12)]


def footer(c, d):
    c.setFont("Helvetica", 8)
    c.setFillColor(GREY)
    c.drawString(52, 28, f"HELIX v{VERSION}  |  Transistor Labs  |  ticcoross.gumroad.com")
    c.drawRightString(A4[0] - 52, 28, str(d.page))


def build(path, name, story):
    SimpleDocTemplate(str(path), pagesize=A4, leftMargin=52, rightMargin=52, topMargin=46, bottomMargin=50, title=f"HELIX {name}",
                      author="Transistor Labs").build(story, onFirstPage=footer, onLaterPages=footer)


def chapter(name, *parts):  # a chapter stays whole: it moves to the next page if it doesn't fit
    flat = []
    for p in parts:
        flat += p if isinstance(p, list) else [p]
    return KeepTogether([Paragraph(name, h1)] + flat)


manual = title("User Manual") + [
    P("HELIX is a free Max for Live audio effect: an emulation of the Lexicon Vortex audio morphing processor that runs the unit's own "
      "firmware. Sixteen effects, from REFLEXION to FRACTAL, each with two settings, A and B, and the Vortex's own trick: it morphs "
      "from one to the other, with a button, a pedal or Live's automation.")]
manual += picture("play", "The panel. The two digits and the lights are the unit's; the text beside them is HELIX's.")
manual += [
    chapter("System Requirements",
            B("Ableton Live 12 Suite, or Live 12 Standard with Max for Live.", "macOS 11 Big Sur or later, Apple Silicon or Intel; or 64-bit Windows 10 or 11.",
              "The Vortex ROM described below. It is not included.", "Push 3: two banks of controls are set up, Main and Edit.")),
    chapter("Installing",
            N("Unzip the download and drag the <b>HELIX</b> folder into Live's User Library. Keep its files together.",
              "Drop <b>HELIX.amxd</b> on an audio track, a return track, or after an instrument."),
            P("<b>macOS security warning.</b> HELIX isn't notarised by Apple, so macOS may say that <i>helix~.mxo</i> can't be opened or is "
              "from an unidentified developer. Close Live, open <b>Terminal</b>, type the line below with a space at the end, drag the HELIX folder "
              "into the window and press Return. Then open Live again."),
            Paragraph("xattr -dr com.apple.quarantine ", code),
            P("<b>To update,</b> quit Live completely (Cmd+Q on a Mac), replace the folder with the new one, do the security step again on a Mac, and open "
              "Live. If Live stays open, it keeps running the old engine.")),
    chapter("First start: the ROM",
            table([["<b>File</b>", "<b>Size</b>", "<b>What it is</b>"],
                   ["vortex_u5_v1.1.bin", "64 KB", "The unit's firmware, version 1.1: the 27C512 EPROM at U5"]], [.36, .14, .5]),
            picture("roms", "The display asks for the ROM until it has it."),
            P("Click <b>CHOOSE FILE</b> and pick it. Its name doesn't matter: HELIX recognises it by its content. It is Lexicon's work, so it "
              "isn't included and Transistor Labs can't supply it. You only do this once: every copy of the device, in every Set, finds it.")),
    chapter("The controls",
            table([["<b>Control</b>", "<b>What it does</b>"],
                   ["INPUT", "The unit's input level. LVL lights when the level is good; keep OVL dark."],
                   ["PEDAL, PEDAL IN", "The expression pedal. With PEDAL IN lit the unit has a pedal plugged in, and PEDAL is its position: heel (0) to toe "
                    "(10). Automate it or map it to morph from A to B."],
                   ["PRESET menu", "The 16 effects; in register mode, the 16 registers. It can be automated."],
                   ["The 16 keys", "The PARAMETER knob's 16 positions. The lit key is the parameter VALUE changes."],
                   ["VALUE wheel", "Drag round it, or scroll over it. The - and + buttons turn it a step. Every parameter runs from 1 to 64."],
                   ["A / B", "Morphs between the effect's two settings. The A or B light shows which one you hear and edit."],
                   ["REGISTER / PRESET", "Switches between the 16 presets and your 16 registers (the REG light)."],
                   ["STORE, CLEAR", "STORE keeps the side you're editing in the register with the effect's number. CLEAR takes a register out of the STEP chain."],
                   ["PEDAL/TAP", "With no pedal: tap it twice in time and the echoes follow."],
                   ["BYPASS, STEP", "The footswitches. BYPASS shows bP; STEP moves to the next register."],
                   ["PRESETS, with arrows", "Opens the preset library. The arrows load the previous or next preset."],
                   ["DETACH, ON TOP", "The panel in its own window; see below."]], [.27, .73])),
    chapter("The display",
            P("The two digits and the lights work as on the unit: the effect's number, or a value while VALUE is lit. The dot after the digits "
              "means the sound is edited and not stored. Beside them HELIX writes what the unit can't: PRESET or REGISTER and its number, A or B, "
              "the effect's name, the parameter's name, and its value as a number and a bar.")),
    chapter("Editing a sound",
            N("Pick an effect with the <b>PRESET</b> menu.",
              "Press <b>A / B</b> for the side to edit.",
              "Click a key, <b>RATE 1</b> say. The display shows its value.",
              "Turn the wheel. The dot lights: the sound is edited.",
              "Press <b>STORE</b> to keep that side in the register with the effect's number. Do the same for the other side."),
            picture("edit", "Editing RATE 1: the value lit, the dot after the digits."),
            P("Your edits are saved with the Live Set, also when you haven't stored them.")),
    chapter("MIDI control",
            P("Every control can be mapped to a MIDI controller or a computer key."),
            N("Click <b>MIDI</b> (or <b>KEY</b>) at the top right of Live.", "Click the control on the panel in the device, not in the detached window.",
              "Move the knob or press the button on your controller, then click MIDI again to finish."),
            P("To map the wheel to a knob, click the word <b>VALUE</b> above it. The knob then changes the parameter that is lit, by as much as you "
              "turn it; the unit takes about 40 steps a second. Each of the 16 keys can have a pad of its own.")),
    chapter("The preset library",
            picture("library", "The library, with the presets of every Set."),
            B("<b>SAVE</b> keeps the sound exactly as you hear it, A and B, edited or not. Type a name, or keep the one suggested, and press "
              "Return or SAVE.",
              "Click a name to load it. Your registers stay as they are. Click the star to make it a favourite.",
              "The categories on the left are the effects. Search by typing and pressing Return; clear the field and press Return to see everything.",
              "The arrows beside PRESETS step through the list as it is filtered, so you can map them and step through your favourites only.",
              "<b>IMPORT</b> adds a .hlx preset someone gave you. <b>FOLDER</b> shows the files: copy them to share them.",
              "<b>DELETE</b> moves the loaded preset to the folder Deleted Presets, so it can be brought back.")),
    chapter("The detached window",
            P("<b>DETACH</b> opens the whole panel in its own window. Drag its edges to any size and the panel grows or shrinks with it. With "
              "<b>ON TOP</b> lit it stays above Live; click to switch that off. The setting is saved with the Set.")),
    chapter("If something isn't right",
            table([["<b>What you see</b>", "<b>What to do</b>"],
                   ["No sound, and the display asks for a file", "Load the ROM."],
                   ["NOT THE VORTEX 1.1 ROM", "The file has the wrong size or version. The firmware must be version 1.1, 64 KB."],
                   ["A register's number flashes", "It is cleared. Press CLEAR again to bring it back."],
                   ["The unit behaves strangely", "Click the HELIX name, then FACTORY RESET twice. This puts the 16 presets back in the registers, "
                    "as a new unit; the library stays."]], [.4, .6])),
    chapter("Credits and licence",
            P("HELIX by <b>Transistor Labs</b>. ticcoross@gmail.com, https://ticcoross.gumroad.com/"),
            P("The emulation is lx-fx-v from <b>Lemus</b> (github.com/lemus-dev/lemus). Its processor core is a port of MAME's ADSP-21xx core, by "
              "Aaron Giles. HELIX is free software under the GNU Affero General Public License, version 3. The source code is at "
              "github.com/Spunkmeyer77/HELIX."),
            P("Not affiliated with or endorsed by Lexicon. Lexicon and Vortex are trademarks of their owner and are used only to say what is emulated."))]

HISTORY = [("0.1.0", "First version", [
    "Emulation of the Lexicon Vortex running firmware 1.1, with its digits, lights, buttons and knobs.",
    "The effect, the side and the parameter written out in the display, with the value as a bar.",
    "PEDAL as a knob: automate it to morph from A to B.",
    "Every control can be mapped; two banks for Push 3.",
    "Preset library shared by all Sets: save, search, categories by effect, favourites, previous and next.",
    "Detached window that can be resized and kept on top.",
    "Edits are saved with the Live Set, also when they aren't stored."])]
history = title("Update History")
for v, what, items in HISTORY:
    history.append(chapter(f"v{v}: {what}", B(*items)))
assert HISTORY[0][0] == VERSION, "the update history has no entry for this version"

(ROOT / "docs").mkdir(exist_ok=True)
build(ROOT / "docs" / "HELIX User Manual.pdf", "User Manual", manual)
build(ROOT / "docs" / "HELIX Update History.pdf", "Update History", history)
print("docs written")
