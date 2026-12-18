#!/usr/bin/env python3
"""Builds "HELIX.amxd" (a Max for Live audio effect) from this description.

    python3 tools/make_device.py [out.amxd]
"""
import json
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
W, H = 700, 169


class Patch:
    def __init__(self):
        self.boxes, self.lines, self.n = [], [], 0

    def box(self, maxclass, rect, pres=None, **kw):
        self.n += 1
        b = {"id": f"obj-{self.n}", "maxclass": maxclass, "patching_rect": [float(v) for v in rect]}
        if pres is not None:
            b.update(presentation=1, presentation_rect=[float(v) for v in pres])
        b.update(kw)
        self.boxes.append({"box": b})
        return b["id"]

    def obj(self, text, x, y, nin=1, nout=1, types=None, w=110, **kw):
        return self.box("newobj", (x, y, w, 22), text=text, numinlets=nin, numoutlets=nout,
                        outlettype=types if types is not None else [""] * nout, **kw)

    def msg(self, text, x, y, w=80):
        return self.box("message", (x, y, w, 22), text=text, numinlets=2, numoutlets=1, outlettype=[""])

    def wire(self, a, ao, b, bi):
        self.lines.append({"patchline": {"source": [a, ao], "destination": [b, bi]}})

    def patcher(self, rect, width, **kw):
        return dict({
            "fileversion": 1,
            "appversion": {"major": 8, "minor": 6, "revision": 0, "architecture": "x64", "modernui": 1},
            "classnamespace": "box", "rect": [float(v) for v in rect], "bglocked": 0, "openinpresentation": 1,
            "default_fontsize": 10.0, "default_fontface": 0, "default_fontname": "Arial Bold", "gridonopen": 1,
            "gridsize": [8.0, 8.0], "gridsnaponopen": 1, "objectsnaponopen": 1, "statusbarvisible": 2,
            "toolbarvisible": 1, "boxanimatetime": 200, "enablehscroll": 1, "enablevscroll": 1,
            "devicewidth": float(width), "description": "", "digest": "", "tags": "", "style": "",
            "subpatcher_template": "", "assistshowspatchername": 0, "boxes": self.boxes, "lines": self.lines,
        }, **kw)


p = Patch()
params = {}


def field(patch, ui, x, y, scale):
    """The library's search and name field: a textedit that the panel script shows, places and fills."""
    f = patch.box("textedit", (x, y, 120 * scale, 13 * scale), (174 * scale, 28.5 * scale, 120 * scale, 13 * scale),
                  numinlets=1, numoutlets=4, outlettype=["", "int", "", ""], varname="hxfield", hidden=1, keymode=1,
                  outputmode=1, lines=1, wordwrap=0, border=0, rounded=0.0, fontsize=7.5 * scale, fontname="Arial",
                  bgcolor=[0.106, 0.118, 0.137, 1.0], textcolor=[0.93, 0.95, 0.96, 1.0], parameter_enable=0)
    pre = patch.obj("prepend field", x, y + 40)
    patch.wire(f, 0, pre, 0)
    patch.wire(pre, 0, ui, 0)

CLEAR = [0.0, 0.0, 0.0, 0.0]
NO_DIAL = dict({k: CLEAR for k in ("dialcolor", "activedialcolor", "fgdialcolor", "activefgdialcolor", "needlecolor",
                                   "activeneedlecolor", "panelcolor", "bordercolor",
                                   "focusbordercolor", "textcolor", "tricolor")}, showname=0, shownumber=0)
NO_BUTTON = {k: CLEAR for k in ("bgcolor", "bgoncolor", "activebgcolor", "activebgoncolor", "bordercolor",
                                "focusbordercolor", "textcolor", "textoncolor", "activetextcolor", "activetextoncolor")}


def live(maxclass, rect, pres, name, short, ptype, nout, types, extra, **value):
    v = dict({"parameter_longname": name, "parameter_shortname": short, "parameter_type": ptype}, **value)
    i = p.box(maxclass, rect, pres, numinlets=1, numoutlets=nout, outlettype=types, parameter_enable=1,
              saved_attribute_attributes={"valueof": v}, varname=name, **extra)
    params[i] = [name, short, 0]
    return i


# ---- Audio and the engine -------------------------------------------------------------------

eng = p.obj("helix~", 40, 520, 2, 4, ["signal", "signal", "", ""])
ain = p.obj("plugin~", 40, 470, 2, 2, ["signal", "signal"])
aout = p.obj("plugout~", 40, 580, 2, 2, ["signal", "signal"])
for ch in (0, 1):
    p.wire(ain, ch, eng, ch)
    p.wire(eng, ch, aout, ch)

# The unit's state, saved in the Live set (a blob: not automatable, not shown).
store = p.box("newobj", (400, 580, 160, 22), text="pattr helixstate", numinlets=1, numoutlets=3,
              outlettype=["", "", ""], parameter_enable=1,
              saved_object_attributes={"parameter_enable": 1, "parameter_mappable": 0},
              saved_attribute_attributes={"valueof": {"parameter_longname": "helixstate", "parameter_shortname": "state",
                                                      "parameter_type": 3, "parameter_invisible": 1}},
              varname="helixstate")
params[store] = ["helixstate", "state", 0]
p.wire(eng, 3, store, 0)
p.wire(store, 0, eng, 0)

panel = p.box("jsui", (800, 40, W, H), (0, 0, W, H), filename="helix_panel.js", numinlets=1, numoutlets=2,
              outlettype=["", ""], border=0, parameter_enable=0, background=1)
p.wire(panel, 0, eng, 0)
p.wire(eng, 2, panel, 0)
field(p, panel, 800, 340, 1)

# ---- The big window -------------------------------------------------------------------------

q = Patch()
qin = q.box("inlet", (40, 20, 30, 30), numinlets=0, numoutlets=1, outlettype=[""], index=1, comment="")
qui = q.box("jsui", (40, 80, W * 2, H * 2), (0, 0, W * 2, H * 2), filename="helix_panel.js", jsarguments=["big"],
            numinlets=1, numoutlets=2, outlettype=["", ""], border=0, parameter_enable=0, background=1)
qo0 = q.box("outlet", (40, 460, 30, 30), numinlets=1, numoutlets=0, index=1, comment="")
qo1 = q.box("outlet", (120, 460, 30, 30), numinlets=1, numoutlets=0, index=2, comment="")
load = q.obj("loadbang", 300, 20, 1, 1, ["bang"])
flags = q.msg("window flags grow, window flags close, window exec", 300, 50, 300)
this = q.obj("thispatcher", 620, 50, 1, 2)
q.wire(qin, 0, qui, 0)
field(q, qui, 300, 360, 2)
q.wire(qui, 0, qo0, 0)
q.wire(qui, 1, qo1, 0)
q.wire(load, 0, flags, 0)
q.wire(flags, 0, this, 0)
# "ctl ontop 0/1" also keeps the window over Live's, or lets it go behind
ctl = q.obj("route ctl", 300, 110, 1, 2)
top = q.obj("route ontop", 300, 140, 1, 2)
sel = q.obj("sel 0 1", 300, 170, 1, 3, ["bang", "bang", ""])
q.wire(qin, 0, ctl, 0)
q.wire(ctl, 0, top, 0)
q.wire(top, 0, sel, 0)
for n, word in enumerate(("nofloat", "float")):
    m = q.msg(f"window flags {word}, window exec", 300 + n * 220, 200, 200)
    q.wire(sel, n, m, 0)
    q.wire(m, 0, this, 0)
big = p.box("newobj", (800, 300, 120, 22), text="p HELIX", numinlets=1, numoutlets=2, outlettype=["", ""],
            patcher=q.patcher((120, 120, W * 2, H * 2), 0, toolbarvisible=0, statusbarvisible=0, enablehscroll=0,
                              enablevscroll=0, openrect=[120.0, 120.0, W * 2.0, H * 2.0]))
pc = p.obj("pcontrol", 800, 270)
opened = p.msg("open", 800, 240, 40)
p.wire(eng, 2, big, 0)
p.wire(big, 0, eng, 0)
p.wire(pc, 0, big, 0)
p.wire(opened, 0, pc, 0)
again = p.msg("refresh", 860, 240, 50)
p.wire(again, 0, eng, 0)
SETTINGS = ["input", "pedal", "pedalin", "program", "parameter", "ontop"]
for src in (panel, big):
    r = p.obj("route open set", 960, 240 + (30 if src == big else 0), 1, 3)
    p.wire(src, 1, r, 0)
    p.wire(r, 0, again, 0)
    p.wire(r, 0, opened, 0)
    if src == big:
        setter = p.obj("route " + " ".join(SETTINGS), 960, 300, 1, len(SETTINGS) + 1, w=280)
        p.wire(r, 1, setter, 0)
        p.wire(panel_route, 1, setter, 0)
    else:
        panel_route = r

# ---- Start ----------------------------------------------------------------------------------

thisdev = p.obj("live.thisdevice", 40, 20, 1, 3, ["bang", "int", "int"])
trig = p.obj("t b b", 40, 50, 1, 2, ["bang", "bang"])
start = p.msg("start", 40, 80, 50)
p.wire(thisdev, 0, trig, 0)
p.wire(trig, 0, start, 0)
p.wire(start, 0, eng, 0)

# ---- Knobs, menus and switches, all automatable ----------------------------------------------

EFFECTS = ["REFLEXION", "ATMOSPHERE", "ORBITS", "CENTRIFUGE", "AEROSOL", "MOSAIC", "MAZE", "DUO",
           "DEJA VU", "CHOIR", "SHIMMER", "SWEEP", "SHADOW", "CYCLOID", "BLEEN", "FRACTAL"]
PARAMS = ["Mix", "Output", "Mod FX Level", "Echo FX Level", "Morph A-B", "Envelope", "Echo 1 Div", "Echo 2 Div",
          "Feedback 1", "Feedback 2", "Rate 1", "Depth 1", "Resonance 1", "Rate 2", "Depth 2", "Resonance 2"]
controls = []
for k, (name, m, cx, cy, r, init) in enumerate([("Input", "input", 30, 54, 18, 3.0), ("Pedal", "pedal", 76, 54, 18, 0.0)]):
    i = live("live.dial", (40 + k * 60, 140, 36, 36), (cx - r, cy - r, 2 * r, 2 * r), name, name, 0, 2, ["", "float"],
             dict(NO_DIAL), parameter_mmin=0.0, parameter_mmax=10.0, parameter_initial_enable=1, parameter_initial=[init],
             parameter_unitstyle=1)
    controls.append((i, m))
pedalin = live("live.text", (160, 140, 46, 21), (54, 95, 46, 21), "Pedal Plugged", "Pedal In", 2, 2, ["", ""],
               dict(NO_BUTTON, mode=1, text="", texton=""), parameter_enum=["off", "on"], parameter_initial_enable=1,
               parameter_initial=[0])
controls.append((pedalin, "pedalin"))
menu = live("live.menu", (240, 140, 90, 16), (602, 36, 90, 16), "Preset", "Preset", 2, 3, ["", "", "float"],
            {"activebgcolor": [0.173, 0.196, 0.227, 1.0], "bgcolor": [0.173, 0.196, 0.227, 1.0],
             "textcolor": [0.93, 0.95, 0.96, 1.0], "activetextcolor": [0.93, 0.95, 0.96, 1.0], "tricolor": [0.36, 0.78, 1.0, 1.0],
             "bordercolor": [0.29, 0.325, 0.373, 1.0], "fontsize": 9.0, "fontname": "Arial Bold"},
            parameter_enum=[f"{n + 1} {e}" for n, e in enumerate(EFFECTS)], parameter_initial_enable=1, parameter_initial=[0])
controls.append((menu, "program"))
# PARAMETER: a menu for automation and Push (not shown); the 16 keys set it
pmenu = live("live.menu", (340, 140, 90, 16), None, "Parameter", "Parameter", 2, 3, ["", "", "float"], {},
             parameter_enum=PARAMS, parameter_initial_enable=1, parameter_initial=[0])
controls.append((pmenu, "parameter"))
ontop = live("live.text", (360, 180, 35, 20), (657, 143, 35, 20), "Window On Top", "On Top", 2, 2, ["", ""],
             dict(NO_BUTTON, mode=1, text="", texton=""), parameter_enum=["off", "on"], parameter_initial_enable=1,
             parameter_initial=[1])
controls.append((ontop, "ontop"))

for k, (i, m) in enumerate(controls):
    x = 40 + k * 130
    to_ui = p.obj("prepend ctl " + m, x, 410)
    p.wire(i, 0, to_ui, 0)
    p.wire(to_ui, 0, panel, 0)
    p.wire(to_ui, 0, big, 0)
    if m != "ontop":
        to_eng = p.obj("prepend " + m, x, 380)
        p.wire(i, 0, to_eng, 0)
        p.wire(to_eng, 0, eng, 0)
    p.wire(trig, 1, i, 0)                      # every control reports its value before "start"
    p.wire(setter, SETTINGS.index(m), i, 0)    # the big window moves the same control

# A library preset moves the knobs: the menus follow without asking for it again.
for k, (word, target) in enumerate((("program", menu), ("parameter", pmenu))):
    r = p.obj("route " + word, 400 + k * 150, 600, 1, 2)
    ps = p.obj("prepend set", 400 + k * 150, 630)
    pu = p.obj("prepend ctl " + word, 400 + k * 150, 660)
    p.wire(eng, 2, r, 0)
    p.wire(r, 0, ps, 0)
    p.wire(ps, 0, target, 0)
    p.wire(r, 0, pu, 0)
    p.wire(pu, 0, panel, 0)
    p.wire(pu, 0, big, 0)

# The window's own setting: only the panels want it. (A bang would flip a toggle: Live sends its
# stored value itself when the device loads.)
p.wire(setter, SETTINGS.index("ontop"), ontop, 0)

# ---- The unit's buttons, the 16 PARAMETER keys, VALUE: momentary buttons that can be mapped -----

buttons = [("Pedal Tap", "press 2", (5, 95, 46, 21)), ("Store", "press 0", (5, 119, 46, 21)),
           ("Clear", "press 1", (54, 119, 46, 21)), ("Bypass", "press 7", (5, 143, 46, 21)),
           ("Step", "press 8", (54, 143, 46, 21)), ("Register Preset", "press 3", (602, 80, 90, 18)),
           ("A-B", "press 4", (602, 102, 90, 36)),
           ("Value Down", "wheel -1", (512, 137, 38, 26)), ("Value Up", "wheel 1", (554, 137, 38, 26))]
for n, (name, message, pres) in enumerate(buttons):
    x = 40 + (n % 10) * 110
    b = live("live.text", (x, 220, 46, 20), pres, name, name[:10], 2, 2, ["", ""],
             dict(NO_BUTTON, mode=0, text="", texton=""), parameter_enum=["off", "on"])
    m = p.msg(message, x, 245)
    p.wire(b, 0, m, 0)
    p.wire(m, 0, eng, 0)
for n, name in enumerate(PARAMS):
    x = 40 + (n % 8) * 110
    b = live("live.text", (x, 280 + (n // 8) * 60, 46, 20), (108 + (n % 8) * 49.75, 107 + (n // 8) * 30, 45.75, 26),
             "Param " + name, name[:10], 2, 2, ["", ""], dict(NO_BUTTON, mode=0, text="", texton=""), parameter_enum=["off", "on"])
    m = p.msg(str(n), x, 305 + (n // 8) * 60, 30)
    sel = p.obj("sel 1", x + 50, 280 + (n // 8) * 60, 2, 2, ["bang", ""], w=40)
    p.wire(b, 0, sel, 0)
    p.wire(sel, 0, m, 0)
    p.wire(m, 0, pmenu, 0)

for k, (name, d, x) in enumerate([("Previous Preset", -1, 602), ("Next Preset", 1, 674)]):
    b = live("live.text", (1200, 220 + k * 60, 46, 20), (x, 57, 18, 16), name, name.replace(" Preset", ""), 2, 2, ["", ""],
             dict(NO_BUTTON, mode=0, text="", texton=""), parameter_enum=["off", "on"])
    m = p.msg(f"step {d}", 1200, 245 + k * 60)
    p.wire(b, 0, m, 0)
    p.wire(m, 0, panel, 0)

# PRESETS and DETACH, to be mapped like the rest.
for k, (name, pres) in enumerate([("Open Presets", (622, 57, 50, 16)), ("Detach Window", (602, 143, 52, 20))]):
    b = live("live.text", (1320, 220 + k * 60, 46, 20), pres, name, name.split()[0], 2, 2, ["", ""],
             dict(NO_BUTTON, mode=0, text="", texton=""), parameter_enum=["off", "on"])
    if k == 0:
        m = p.msg("presets", 1320, 245)
        p.wire(b, 0, m, 0)
        p.wire(m, 0, panel, 0)
    else:
        p.wire(b, 0, again, 0)
        p.wire(b, 0, opened, 0)

# The wheel as a parameter, under the word VALUE: a mapped knob turns VALUE as far as it moves.
val = live("live.numbox", (480, 180, 48, 14), (528, 24.5, 48, 14), "Value", "Value", 1, 2, ["", "float"],
           {c: CLEAR for c in ("activebgcolor", "bgcolor", "textcolor", "activetextcolor", "tricolor", "tricolor2", "bordercolor",
                               "focusbordercolor", "activeslidercolor", "slidercolor", "activetricolor", "activetricolor2")},
           parameter_mmin=0.0, parameter_mmax=127.0, parameter_initial_enable=1, parameter_initial=[64], parameter_unitstyle=0)
for k, text_ in enumerate(("value", "ctl value")):
    m = p.obj("prepend " + text_, 700, 380 + 30 * k)
    p.wire(val, 0, m, 0)
    p.wire(m, 0, eng if k == 0 else panel, 0)
    if k:
        p.wire(m, 0, big, 0)
p.wire(trig, 1, val, 0)

# ---- Push: what its eight encoders show -------------------------------------------------------

banks = {"0": {"index": 0, "name": "Main", "parameters": ["Preset", "Parameter", "Value", "Input", "Pedal", "A-B", "Register Preset", "Pedal Plugged"]},
         "1": {"index": 1, "name": "Edit", "parameters": ["Value", "Value Down", "Value Up", "Store", "Clear", "Bypass", "Step", "Pedal Tap"]}}

patcher = {"patcher": p.patcher((100, 100, 1500, 750), W, openrect=[0.0, 0.0, 0.0, float(H)],
                                description="HELIX audio morphing. Transistor Labs.",
                                parameters=dict(params, parameterbanks=banks, inherited_shortname=1), autosave=0)}


def write_amxd(path):
    data = json.dumps(patcher, indent="\t").encode("utf-8") + b"\n\x00"
    # 'ampf' header, device type ('aaaa' = audio effect), meta, then the patcher
    Path(path).write_bytes(b"ampf" + struct.pack("<I", 4) + b"aaaa" + b"meta" + struct.pack("<I", 4) + b"\x00" * 4
                           + b"ptch" + struct.pack("<I", len(data)) + data)


if __name__ == "__main__":
    version = (ROOT / "VERSION").read_text().strip()
    js = (ROOT / "device" / "helix_panel.js").read_text()
    assert f'var VERSION = "{version}"' in js, "the panel's version differs from VERSION"
    out = sys.argv[1] if len(sys.argv) > 1 else str(ROOT / "device" / "HELIX.amxd")
    write_amxd(out)
    ids = {b["box"]["id"]: b["box"] for b in p.boxes}
    for l in p.lines:
        (a, ao), (b, bi) = l["patchline"]["source"], l["patchline"]["destination"]
        assert ao < ids[a]["numoutlets"] and bi < ids[b]["numinlets"], (ids[a], ao, ids[b], bi)
    assert all(n in {v[0] for v in params.values()} for k in banks.values() for n in k["parameters"])
    print(f"wrote {out}: {len(p.boxes)} boxes, {len(p.lines)} lines, {len(params)} parameters")
