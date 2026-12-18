// HELIX panel (jsui, ES5). Copyright (C) 2026 Transistor Labs. AGPL-3.0-or-later.
//
// The same script draws the device and the big window (argument "big": it fills the window at any size). In the
// device, invisible live.* controls lie over the knobs, menus and buttons, so they can be mapped and
// automated; in the big window the script takes the mouse itself and moves those controls.
//
// From helix~:      state n | roms f | display digit0 digit1 lamps program parameter | note s
//                   libclear | libitem id name category favourite | libdone | preset id name
//                   saveas name | folder path
// From the patch:   ctl <name> <value> | presets | step -1/1 | field text <typed text>
// Outlet 0, to helix~:  press n | wheel n | loadrom | factory | refresh
//                   libopen | libload id | libfav id | libdelete id | libcapture | libsave name
//                   libimport | libfolder        (ids: 0-15 factory, 1000 and up the library)
// Outlet 1, to the patch:   open | set <input|pedal|pedalin|program|parameter|ontop> <value>

autowatch = 1;
inlets = 1;
outlets = 2;

mgraphics.init();
mgraphics.relative_coords = 0;
mgraphics.autofill = 0;

var VERSION = "0.1.0";
var STORE = "https://ticcoross.gumroad.com/";
var EMAIL = "ticcoross@gmail.com";
var BIG = jsarguments.length > 1 && jsarguments[1] === "big";
var W = 700, H = 169;
var Z = BIG ? 2 : 1, OX = 0, OY = 0, winW = W * Z, winH = H * Z; // scale, margins, window size

var C = {
	bg: [27, 30, 35], edge: [52, 58, 67], txt: [238, 241, 245], sub: [169, 178, 191],
	key: [44, 50, 58], line: [74, 83, 95], on: [92, 200, 255], onink: [6, 32, 46],
	glass: [6, 21, 30], ink: [143, 220, 255], dim: [24, 52, 68], knob: [58, 66, 77], clip: [255, 120, 60],
	red: [255, 110, 100], green: [110, 230, 140]
};

// ---- The Transistor Labs logo, written here by tools/make_logo.py --------------------------

// LOGO {
var LOGO_W = 6.0780; // times its height
var LOGO_FILL = [
	[[0.172,0.3486,0.4174,0.3486,0.4174,0.4106,0.328,0.4106,0.328,0.6468,0.2615,0.6468,0.2615,0.4106,0.172,0.4106]],
	[[0.4472,0.3486,0.5803,0.3486,0.6141,0.3518,0.642,0.361,0.664,0.3759,0.6798,0.3959,0.6894,0.4206,0.6927,0.4495,0.6908,0.4704,0.6854,0.4891,0.6766,0.5057,0.6648,0.52,0.6502,0.5319,0.633,0.5413,0.6995,0.6468,0.6239,0.6468,0.5642,0.5528,0.5138,0.5528,0.5138,0.6468,0.4472,0.6468],[0.5138,0.4106,0.5138,0.4931,0.5757,0.4931,0.5915,0.4918,0.6047,0.488,0.615,0.4819,0.6224,0.4738,0.6269,0.4637,0.6284,0.4518,0.6269,0.4392,0.6224,0.4289,0.615,0.4209,0.6047,0.4151,0.5915,0.4117,0.5757,0.4106]],
	[[1.0092,0.3037,1.3321,0.3037,1.3321,0.3844,1.2147,0.3844,1.2147,0.6963,1.1266,0.6963,1.1266,0.3844,1.0092,0.3844]],
	[[1.3725,0.3037,1.5486,0.3037,1.5926,0.3078,1.6291,0.32,1.6578,0.3394,1.6786,0.3656,1.6912,0.398,1.6954,0.4358,1.693,0.4639,1.6859,0.4892,1.6743,0.5115,1.6584,0.5304,1.6385,0.5456,1.6147,0.5569,1.7064,0.6963,1.6037,0.6963,1.5229,0.5716,1.4606,0.5716,1.4606,0.6963,1.3725,0.6963],[1.4606,0.3844,1.4606,0.4945,1.5413,0.4945,1.5615,0.493,1.578,0.4884,1.5908,0.4807,1.6,0.47,1.6055,0.4563,1.6073,0.4394,1.6055,0.4226,1.6,0.4089,1.5908,0.3982,1.578,0.3905,1.5615,0.3859,1.5413,0.3844]],
	[[1.8752,0.3,1.956,0.3,2.1211,0.6963,2.0294,0.6963,1.9927,0.6083,1.8349,0.6083,1.7982,0.6963,1.7101,0.6963],[1.8642,0.5312,1.9633,0.5312,1.9156,0.4138]],
	[[2.1505,0.3037,2.2349,0.3037,2.4073,0.5422,2.4073,0.3037,2.4917,0.3037,2.4917,0.6963,2.4183,0.6963,2.2385,0.4505,2.2385,0.6963,2.1505,0.6963]],
	[[2.8294,0.3477,2.7817,0.4101,2.7636,0.3985,2.746,0.3892,2.7289,0.3821,2.7121,0.3772,2.6954,0.3743,2.6789,0.3734,2.6639,0.3746,2.6519,0.3779,2.6427,0.383,2.6362,0.3897,2.6324,0.3976,2.6312,0.4064,2.6331,0.4181,2.6391,0.4279,2.6495,0.4362,2.6649,0.4437,2.6856,0.4507,2.7119,0.4578,2.7507,0.4698,2.7827,0.4843,2.8078,0.5018,2.8258,0.523,2.8367,0.5485,2.8404,0.5789,2.8356,0.6149,2.8219,0.6455,2.8,0.6702,2.7708,0.6884,2.735,0.6998,2.6936,0.7037,2.6628,0.7019,2.633,0.6965,2.6046,0.6876,2.578,0.6754,2.5538,0.6599,2.5321,0.6413,2.5835,0.5789,2.6019,0.5926,2.6203,0.6043,2.639,0.6138,2.658,0.6208,2.6774,0.6251,2.6972,0.6266,2.7141,0.6254,2.7278,0.622,2.7385,0.6165,2.7462,0.6092,2.7508,0.6003,2.7523,0.5899,2.7507,0.5797,2.7455,0.571,2.7362,0.5633,2.7224,0.5562,2.7034,0.5493,2.6789,0.5422,2.6398,0.5307,2.6071,0.5173,2.5812,0.5009,2.5623,0.4802,2.5507,0.454,2.5468,0.4211,2.5512,0.3864,2.5641,0.3561,2.5844,0.3312,2.6115,0.3124,2.6445,0.3005,2.6826,0.2963,2.711,0.2978,2.7378,0.3023,2.7628,0.3096,2.7864,0.3197,2.8085,0.3324,2.8294,0.3477]],
	[[2.8917,0.3037,2.9798,0.3037,2.9798,0.6963,2.8917,0.6963]],
	[[3.3174,0.3477,3.2697,0.4101,3.2517,0.3985,3.2341,0.3892,3.217,0.3821,3.2001,0.3772,3.1835,0.3743,3.167,0.3734,3.152,0.3746,3.1399,0.3779,3.1307,0.383,3.1243,0.3897,3.1205,0.3976,3.1193,0.4064,3.1212,0.4181,3.1271,0.4279,3.1376,0.4362,3.153,0.4437,3.1736,0.4507,3.2,0.4578,3.2388,0.4698,3.2708,0.4843,3.2959,0.5018,3.3139,0.523,3.3248,0.5485,3.3284,0.5789,3.3237,0.6149,3.31,0.6455,3.2881,0.6702,3.2589,0.6884,3.2231,0.6998,3.1817,0.7037,3.1508,0.7019,3.121,0.6965,3.0927,0.6876,3.0661,0.6754,3.0418,0.6599,3.0202,0.6413,3.0716,0.5789,3.0899,0.5926,3.1084,0.6043,3.1271,0.6138,3.146,0.6208,3.1654,0.6251,3.1853,0.6266,3.2021,0.6254,3.2159,0.622,3.2266,0.6165,3.2343,0.6092,3.2388,0.6003,3.2404,0.5899,3.2388,0.5797,3.2336,0.571,3.2243,0.5633,3.2105,0.5562,3.1915,0.5493,3.167,0.5422,3.1279,0.5307,3.0952,0.5173,3.0693,0.5009,3.0504,0.4802,3.0388,0.454,3.0349,0.4211,3.0393,0.3864,3.0521,0.3561,3.0725,0.3312,3.0996,0.3124,3.1326,0.3005,3.1706,0.2963,3.1991,0.2978,3.2258,0.3023,3.2509,0.3096,3.2745,0.3197,3.2966,0.3324,3.3174,0.3477]],
	[[3.3431,0.3037,3.6661,0.3037,3.6661,0.3844,3.5486,0.3844,3.5486,0.6963,3.4606,0.6963,3.4606,0.3844,3.3431,0.3844]],
	[[3.8752,0.2963,3.9312,0.3034,3.9807,0.3234,4.022,0.3546,4.0536,0.3953,4.0737,0.4437,4.0807,0.4982,4.0737,0.5542,4.0536,0.6036,4.022,0.645,3.9807,0.6765,3.9312,0.6966,3.8752,0.7037,3.8192,0.6966,3.7698,0.6766,3.7284,0.6454,3.6969,0.6047,3.6768,0.5563,3.6697,0.5018,3.6768,0.4458,3.6969,0.3964,3.7284,0.355,3.7698,0.3235,3.8192,0.3034,3.8752,0.2963],[3.8752,0.3771,3.8436,0.3812,3.8154,0.3931,3.7917,0.4119,3.7736,0.4369,3.7619,0.4671,3.7578,0.5018,3.7619,0.5337,3.7736,0.5626,3.7917,0.5872,3.8154,0.6062,3.8436,0.6186,3.8752,0.6229,3.9069,0.6188,3.935,0.607,3.9587,0.5885,3.9769,0.5642,3.9885,0.535,3.9927,0.5018,3.9885,0.4671,3.9769,0.4369,3.9587,0.4119,3.935,0.3931,3.9069,0.3812,3.8752,0.3771]],
	[[4.1321,0.3037,4.3083,0.3037,4.3523,0.3078,4.3887,0.32,4.4174,0.3394,4.4382,0.3656,4.4508,0.398,4.455,0.4358,4.4526,0.4639,4.4455,0.4892,4.4339,0.5115,4.4181,0.5304,4.3981,0.5456,4.3743,0.5569,4.4661,0.6963,4.3633,0.6963,4.2826,0.5716,4.2202,0.5716,4.2202,0.6963,4.1321,0.6963],[4.2202,0.3844,4.2202,0.4945,4.3009,0.4945,4.3211,0.493,4.3376,0.4884,4.3505,0.4807,4.3596,0.47,4.3651,0.4563,4.367,0.4394,4.3651,0.4226,4.3596,0.4089,4.3505,0.3982,4.3376,0.3905,4.3211,0.3859,4.3009,0.3844]],
	[[4.6459,0.3037,4.7339,0.3037,4.7339,0.6156,4.9211,0.6156,4.9211,0.6963,4.6459,0.6963]],
	[[5.0936,0.3,5.1743,0.3,5.3394,0.6963,5.2477,0.6963,5.211,0.6083,5.0532,0.6083,5.0165,0.6963,4.9284,0.6963],[5.0826,0.5312,5.1817,0.5312,5.1339,0.4138]],
	[[5.3725,0.3037,5.5523,0.3037,5.5883,0.3069,5.6189,0.3164,5.6436,0.3317,5.6618,0.3521,5.6732,0.3771,5.6771,0.4064,5.6756,0.4239,5.6711,0.4396,5.6638,0.4537,5.6537,0.4662,5.641,0.4774,5.6257,0.4872,5.648,0.4976,5.6669,0.5104,5.6821,0.5257,5.6934,0.5434,5.7004,0.5636,5.7028,0.5862,5.6983,0.6186,5.6851,0.6458,5.6638,0.6674,5.6348,0.6833,5.5987,0.693,5.556,0.6963,5.3725,0.6963],[5.4569,0.3807,5.4569,0.4578,5.5339,0.4578,5.551,0.4569,5.5655,0.454,5.5771,0.4491,5.5856,0.442,5.5909,0.4327,5.5927,0.4211,5.5911,0.4092,5.5865,0.3992,5.5789,0.3913,5.5682,0.3855,5.5544,0.3819,5.5376,0.3807],[5.4569,0.5312,5.4569,0.6193,5.556,0.6193,5.5743,0.618,5.5891,0.6144,5.6005,0.6083,5.6084,0.5997,5.6131,0.5887,5.6147,0.5752,5.6129,0.5618,5.6075,0.5508,5.5986,0.5422,5.5864,0.5361,5.5709,0.5324,5.5523,0.5312]],
	[[6.0183,0.3477,5.9706,0.4101,5.9526,0.3985,5.935,0.3892,5.9179,0.3821,5.9011,0.3772,5.8844,0.3743,5.8679,0.3734,5.8529,0.3746,5.8408,0.3779,5.8317,0.383,5.8252,0.3897,5.8214,0.3976,5.8202,0.4064,5.8221,0.4181,5.8281,0.4279,5.8385,0.4362,5.8539,0.4437,5.8745,0.4507,5.9009,0.4578,5.9397,0.4698,5.9717,0.4843,5.9968,0.5018,6.0148,0.523,6.0257,0.5485,6.0294,0.5789,6.0246,0.6149,6.0109,0.6455,5.989,0.6702,5.9598,0.6884,5.924,0.6998,5.8826,0.7037,5.8517,0.7019,5.822,0.6965,5.7936,0.6876,5.767,0.6754,5.7427,0.6599,5.7211,0.6413,5.7725,0.5789,5.7908,0.5926,5.8093,0.6043,5.828,0.6138,5.847,0.6208,5.8663,0.6251,5.8862,0.6266,5.9031,0.6254,5.9168,0.622,5.9275,0.6165,5.9352,0.6092,5.9398,0.6003,5.9413,0.5899,5.9397,0.5797,5.9345,0.571,5.9252,0.5633,5.9114,0.5562,5.8924,0.5493,5.8679,0.5422,5.8288,0.5307,5.7961,0.5173,5.7702,0.5009,5.7513,0.4802,5.7397,0.454,5.7358,0.4211,5.7402,0.3864,5.753,0.3561,5.7734,0.3312,5.8005,0.3124,5.8335,0.3005,5.8716,0.2963,5.9,0.2978,5.9267,0.3023,5.9518,0.3096,5.9754,0.3197,5.9975,0.3324,6.0183,0.3477]]
];
var LOGO_LINE = [[0.0367, [[0.4358,0.0413,0.833,0.2706,0.833,0.7294,0.4358,0.9587,0.0385,0.7294,0.0385,0.2706]]]];
// } LOGO

// ---- Layout (tools/make_device.py places the live.* controls by the same numbers) ----------

var LCD = { x: 108, y: 25, w: 394, h: 77 };
var KW = 45.75, KH = 26, KX = 108, KY = [107, 137], KP = 49.75;
var EFFECTS = ["REFLEXION", "ATMOSPHERE", "ORBITS", "CENTRIFUGE", "AEROSOL", "MOSAIC", "MAZE", "DUO",
	"DEJA VU", "CHOIR", "SHIMMER", "SWEEP", "SHADOW", "CYCLOID", "BLEEN", "FRACTAL"];
// the PARAMETER knob's 16 positions: on the keys, and in full in the display
var PARAMS = ["MIX", "OUTPUT", "MOD LVL", "ECHO LVL", "MORPH A/B", "ENVELOPE", "ECHO 1 \u00f7", "ECHO 2 \u00f7",
	"FEEDBACK 1", "FEEDBACK 2", "RATE 1", "DEPTH 1", "RESON. 1", "RATE 2", "DEPTH 2", "RESON. 2"];
var PARAM_NAMES = ["MIX", "OUTPUT", "MOD FX LEVEL", "ECHO FX LEVEL", "MORPH A/B", "ENVELOPE", "ECHO 1 \u00f7", "ECHO 2 \u00f7",
	"FEEDBACK 1", "FEEDBACK 2", "RATE 1", "DEPTH 1", "RESONANCE 1", "RATE 2", "DEPTH 2", "RESONANCE 2"];
var KNOBS = [
	{ name: "input", label: "INPUT", x: 30, y: 54, r: 16, init: 3 },
	{ name: "pedal", label: "PEDAL", x: 76, y: 54, r: 16, init: 0 }
];
// the unit's buttons and footswitches: label, the switch helix~ presses (or a setting), where
var SIDE = [["PEDAL/TAP", 2], ["PEDAL IN", "pedalin"], ["STORE", 0], ["CLEAR", 1], ["BYPASS", 7], ["STEP", 8]];
var SX = 5, SY = 95, SW = 46, SH = 21, SP = [49, 24];
var WHEEL = { x: 552, y: 80, r: 37 };
var VKEYS = [["-", 512, 38], ["+", 554, 38]], VY = 137;
var PBAR = { x: 602, y: 57, w: 90, h: 16 };
var MENU = { x: 602, y: 36, w: 90, h: 16 }, OPEN = { x: 602, y: 143, w: 52, h: 20 }, TOP = { x: 657, y: 143, w: 35, h: 20 };
var REG = { x: 602, y: 80, w: 90, h: 18 }, AB = { x: 602, y: 102, w: 90, h: 36 };
// the lamps' bits in "display": helix~ numbers them as the unit's board
var L_A = 0, L_B = 1, L_VALUE = 2, L_REG = 3, L_PEDAL = 4, L_LVL = 5, L_OVL = 6;

// ---- State ---------------------------------------------------------------------------------

var ustate = -1, urom = 0, digits = [0, 0], lamps = 0, knobs = [0, 0], noteText = "", noteUntil = 0;
var ctlv = { input: 3, pedal: 0, pedalin: 0, program: 0, parameter: 0, ontop: 1 };
var items = [], incoming = [], libOpen = 0, cat = "All", page = 0, query = "", current = { id: -1, name: "" };
var panelPatcher = this.patcher; // also reached from handlers, where "this" is something else
var naming = 0, deleteUntil = 0, PER = 15, shown = [];
var about = 0, sureUntil = 0, hits = [], drag = null, angle = 0, pressed = "";

function now() { return new Date().getTime(); }
function redraw() { mgraphics.redraw(); }
function later(ms) { var t = new Task(function () { redraw(); }, this); t.schedule(ms); }

function anything() {
	var a = arrayfromargs(arguments), m = messagename;
	if (m === "state") ustate = a[0];
	else if (m === "roms") urom = a[0];
	else if (m === "display") { digits = [a[0], a[1]]; lamps = a[2]; knobs = [a[3], a[4]]; }
	else if (m === "note") { noteText = String(a[0]); noteUntil = now() + 2500; later(2600); }
	else if (m === "presets") openLibrary(!libOpen);
	else if (m === "ctl" && a.length > 1) {
		if (a[0] === "value" && ctlv.value !== undefined) angle += (a[1] - ctlv.value) * 0.26;
		ctlv[a[0]] = a[1];
	}
	else if (m === "libclear") incoming = [];
	else if (m === "libitem") incoming.push({ id: a[0], name: String(a[1]), cat: String(a[2]), fav: a[3] });
	else if (m === "libdone") { items = incoming; clampPage(); }
	else if (m === "preset") { current = { id: a[0], name: String(a[1]) }; }
	else if (m === "saveas") { if (naming) { naming = 2; field(true, String(a[0])); } else return; }
	else if (m === "folder") { if (!libOpen) return; max.launchbrowser("file://" + encodeURI(String(a[0]))); }
	else if (m === "step") { step(a[0]); return; }
	else if (m === "field") { typed(a.slice(1).join(" ")); }
	else return;
	redraw();
}

function on(l) { return ustate === 2 && ((lamps >> l) & 1) === 1; }
// The two digits: a-g in bits 0-6, the dot in bit 7.
var GLYPHS = { 63: "0", 6: "1", 91: "2", 79: "3", 102: "4", 109: "5", 125: "6", 7: "7", 127: "8", 111: "9", 103: "9", 124: "b", 115: "P", 0: " " };
function glyph(m) { var g = GLYPHS[m & 127]; return g === undefined ? "?" : g; }
function bypassed() { return glyph(digits[0]) === "b" && glyph(digits[1]) === "P"; }
function shownValue() { // what the digits say while VALUE is lit, or -1
	var t = (glyph(digits[0]) + glyph(digits[1])).replace(" ", "");
	return on(L_VALUE) && /^[0-9]+$/.test(t) ? Number(t) : -1;
}

// ---- The preset library --------------------------------------------------------------------

function categories() {
	var base = ["All", "Favourites", "Factory"], more = [], i, c;
	for (i = 0; i < items.length; i++) {
		c = items[i].cat;
		if (base.indexOf(c) < 0 && more.indexOf(c) < 0) more.push(c);
	}
	more.sort(function (x, y) { return (parseInt(x, 10) || 99) - (parseInt(y, 10) || 99) || (x < y ? -1 : x > y ? 1 : 0); });
	return base.concat(more);
}
function matching() {
	var q = query.toLowerCase(), out = [];
	for (var i = 0; i < items.length; i++) {
		var t = items[i];
		if (cat === "Favourites" ? !t.fav : cat !== "All" && t.cat !== cat) continue;
		if (q && t.name.toLowerCase().indexOf(q) < 0) continue;
		out.push(t);
	}
	return out;
}
function pages() { return Math.max(1, Math.ceil(matching().length / PER)); }
function clampPage() { if (page >= pages()) page = pages() - 1; }
function load(t) { current = { id: t.id, name: t.name }; outlet(0, "libload", t.id); }
function step(d) { // previous or next in the list as it is filtered now
	var l = matching(), at = -1;
	if (!l.length) return;
	for (var i = 0; i < l.length; i++) if (l[i].id === current.id) at = i;
	at = at < 0 ? (d > 0 ? 0 : l.length - 1) : (at + d + l.length) % l.length;
	page = Math.floor(at / PER);
	load(l[at]);
	redraw();
}
function field(show, t) {
	var f = panelPatcher ? panelPatcher.getnamed("hxfield") : null;
	if (!f) return;
	if (show) {
		var x = OX + (LCD.x + 66) * Z, y = OY + (LCD.y + 3.5) * Z;
		f.setboxattr("presentation_rect", [x, y, 120 * Z, 13 * Z]);
		f.setboxattr("patching_rect", [x, y, 120 * Z, 13 * Z]);
		f.setboxattr("fontsize", 7.5 * Z);
		if (t !== undefined) f.message("set", t);
	}
	f.setboxattr("hidden", show ? 0 : 1);
}
field.local = 1;
function typed(t) {
	if (naming === 2) {
		naming = 0;
		field(true, query);
		outlet(0, "libsave", t === "" ? "Untitled" : t);
	} else { query = t; page = 0; }
}
function confirmName() { // the field answers with what is typed in it
	var f = panelPatcher ? panelPatcher.getnamed("hxfield") : null;
	if (naming === 2 && f) f.message("bang");
}
function openLibrary(yes) {
	libOpen = yes && ustate === 2 ? 1 : 0;
	naming = 0;
	about = 0;
	field(libOpen === 1, query);
	if (libOpen) outlet(0, "libopen");
}

// ---- Drawing -------------------------------------------------------------------------------

function rgb(c, a) { mgraphics.set_source_rgba(c[0] / 255, c[1] / 255, c[2] / 255, a === undefined ? 1 : a); }
function frect(x, y, w, h) { mgraphics.rectangle(x, y, w, h); mgraphics.fill(); }
function rrect(x, y, w, h, r) { mgraphics.rectangle_rounded(x, y, w, h, r * 2, r * 2); mgraphics.fill(); }
function oval(x, y, r) { mgraphics.ellipse(x - r, y - r, r * 2, r * 2); mgraphics.fill(); }
function line(x0, y0, x1, y1, w) { mgraphics.set_line_width(w); mgraphics.move_to(x0, y0); mgraphics.line_to(x1, y1); mgraphics.stroke(); }
function tri(a, b, c, d, e, f) { mgraphics.move_to(a, b); mgraphics.line_to(c, d); mgraphics.line_to(e, f); mgraphics.close_path(); mgraphics.fill(); }
function text(t, x, y, size, align, plain) {
	mgraphics.select_font_face(plain ? "Arial" : "Arial Bold");
	mgraphics.set_font_size(size);
	var w = mgraphics.text_measure(t)[0];
	mgraphics.move_to(align === "l" ? x : align === "r" ? x - w : x - w / 2, y + size * 0.36);
	mgraphics.show_text(t);
}
function button(x, y, w, h, label, size, isOn) {
	rgb(C.line); rrect(x, y, w, h, 2.5);
	rgb(isOn ? C.on : C.key); rrect(x + 0.8, y + 0.8, w - 1.6, h - 1.6, 2);
	rgb(isOn ? C.onink : C.txt);
	var left = label.charAt(0) === "<", right = label.charAt(label.length - 1) === ">";
	var cx = x + w / 2, cy = y + h / 2;
	if (left) { text(label.substr(1), cx + 4, cy, size); tri(x + 5, cy, x + 9, cy - 3, x + 9, cy + 3); }
	else if (right) { text(label.substr(0, label.length - 1), cx - 4, cy, size); tri(x + w - 5, cy, x + w - 9, cy - 3, x + w - 9, cy + 3); }
	else text(label, cx, cy, size);
}
function hit(x, y, w, h, act) { hits.push({ x: x, y: y, w: w, h: h, act: act }); }
function arcLine(x, y, r, a0, a1, w) {
	var n = Math.max(2, Math.ceil((a1 - a0) / 0.12));
	mgraphics.set_line_width(w);
	for (var i = 0; i <= n; i++) {
		var a = a0 + (a1 - a0) * i / n, px = x + r * Math.sin(a), py = y - r * Math.cos(a);
		if (i === 0) mgraphics.move_to(px, py); else mgraphics.line_to(px, py);
	}
	mgraphics.stroke();
}
function knob(k) {
	var shown = ctlv[k.name];
	var v = shown / 10, a0 = -2.356, a = a0 + 4.712 * v, s = Math.sin(a), c = Math.cos(a);
	rgb(C.txt); text(k.label, k.x, k.y - k.r - 6, 8);
	rgb(C.edge); arcLine(k.x, k.y, k.r, a0, 2.356, 2.4);
	if (v > 0.005) { rgb(C.on); arcLine(k.x, k.y, k.r, a0, a, 2.4); }
	rgb(C.knob); oval(k.x, k.y, k.r - 3.5);
	rgb(C.txt); line(k.x + s * (k.r - 11), k.y - c * (k.r - 11), k.x + s * (k.r - 5), k.y - c * (k.r - 5), 2.2);
	rgb(C.sub); text(Number(shown).toFixed(2), k.x, k.y + k.r + 5, 8);
}

function drawSegments(d, x, y, k) {
	// a 7-segment digit, k mm a unit: a-g as the unit numbers them, slanted a little
	var S = [[1, 0, 9, 0], [10, 1, 10, 9], [10, 11, 10, 19], [1, 20, 9, 20], [0, 11, 0, 19], [0, 1, 0, 9], [1, 10, 9, 10]];
	for (var s = 0; s < 7; s++) {
		var lit = ((d >> s) & 1) === 1, p = S[s];
		rgb(lit ? C.ink : C.dim, lit ? 1 : 0.55);
		line(x + p[0] * k - p[1] * k * 0.09, y + p[1] * k, x + p[2] * k - p[3] * k * 0.09, y + p[3] * k, 2.6 * k / 1.4);
	}
}
function lamp(x, y, isOn, label, c) {
	rgb(isOn ? (c || C.ink) : C.dim, isOn ? 1 : 0.6); oval(x, y, 2.6);
	rgb(isOn ? C.txt : C.sub); text(label, x + 5, y, 6.2, "l");
}

function drawUnit() {
	var x = LCD.x, y = LCD.y, p = knobs[0], v = shownValue();
	drawSegments(digits[0], x + 16, y + 14, 2.3);
	drawSegments(digits[1], x + 50, y + 14, 2.3);
	rgb((digits[1] & 128) ? C.ink : C.dim, (digits[1] & 128) ? 1 : 0.55); oval(x + 76, y + 60, 1.6);
	lamp(x + 90, y + 16, on(L_A), "A"); lamp(x + 90, y + 28, on(L_B), "B"); lamp(x + 90, y + 40, on(L_VALUE), "VALUE");
	lamp(x + 16, y + 68, on(L_REG), "REG", C.red); lamp(x + 46, y + 68, on(L_PEDAL), "PEDAL", C.green);
	lamp(x + 84, y + 68, on(L_LVL), "LVL", C.green); lamp(x + 110, y + 68, on(L_OVL), "OVL", C.red);
	rgb(C.edge); line(x + 136, y + 8, x + 136, y + LCD.h - 8, 1);
	// what the unit doesn't say: the effect, the side, the parameter by name
	var X = x + 148, side = on(L_B) ? "B" : on(L_A) ? "A" : "";
	rgb(C.sub);
	text((on(L_REG) ? "REGISTER " : "PRESET ") + (p + 1) + (side ? "  \u00b7  " + side : "") + ((digits[1] & 128) ? "  \u00b7  EDITED" : ""), X, y + 12, 7, "l");
	rgb(C.ink); text(bypassed() ? "BYPASS" : EFFECTS[p], X, y + 27, 15, "l");
	rgb(C.sub); text("PARAMETER", X, y + 46, 7, "l");
	rgb(C.ink); text(PARAM_NAMES[knobs[1]], X + 52, y + 46, 10, "l");
	var bw = LCD.w - 160;
	rgb(C.dim); rrect(X, y + 58, bw, 7, 2);
	if (v > 0) {
		rgb(C.ink); text(String(v), x + LCD.w - 12, y + 46, 10, "r");
		rrect(X, y + 58, bw * v / 64, 7, 2);
	} else { rgb(C.sub); text("turn VALUE", x + LCD.w - 12, y + 46, 7, "r", true); }
	rgb(C.sub); text("1", X, y + 71, 6, "l", true); text("64", x + LCD.w - 12, y + 71, 6, "r", true);
}

function drawRoms() {
	rgb(C.ink); text("Load your Vortex ROM to start", LCD.x + 12, LCD.y + 13, 11, "l");
	rgb(C.sub); text("It is not included. You only do this once: every copy of the device finds it.", LCD.x + 12, LCD.y + 26, 7, "l", true);
	var y = LCD.y + 40;
	rgb(urom ? C.on : C.txt); text("Firmware 1.1", LCD.x + 12, y + 8, 8.5, "l");
	rgb(C.sub); text("vortex_u5_v1.1.bin, 64 KB (the 27C512 at U5)", LCD.x + 90, y + 8, 8, "l", true);
	if (urom) { rgb(C.on); text("LOADED", LCD.x + LCD.w - 46, y + 8, 8); }
	else {
		button(LCD.x + LCD.w - 82, y, 72, 16, "CHOOSE FILE", 7.5, false);
		hit(LCD.x + LCD.w - 82, y, 72, 16, function () { outlet(0, "loadrom"); });
	}
}

function drawAbout() {
	var x = LCD.x, y = LCD.y;
	rgb(C.on); rrect(x, y, LCD.w, LCD.h, 4);
	rgb(C.bg); rrect(x + 1.2, y + 1.2, LCD.w - 2.4, LCD.h - 2.4, 3);
	rgb(C.txt); text("HELIX", x + 12, y + 14, 14, "l");
	rgb(C.on); text("v" + VERSION, x + 62, y + 15, 9, "l");
	drawLogo(x + LCD.w - 118, y + 5, 17.5, C.txt);
	rgb(C.txt); text(EMAIL, x + 12, y + 30, 8, "l", true);
	rgb(C.on); text(STORE, x + 142, y + 30, 8, "l");
	hit(x + 140, y + 23, 140, 14, function () { max.launchbrowser(STORE); });
	rgb(C.sub);
	text("Emulation: Lemus lx-fx-v by lemus-dev (with MAME's ADSP-21xx core). Free software, GNU AGPL v3.", x + 12, y + 43, 6.5, "l", true);
	text("An emulation of the Lexicon Vortex. Not affiliated with or endorsed by Lexicon.", x + 12, y + 52, 6.5, "l", true);
	var sure = now() < sureUntil;
	button(x + 12, y + 59, 92, 14, sure ? "CLICK AGAIN TO ERASE" : "FACTORY RESET", 6.5, sure);
	hit(x + 12, y + 59, 92, 14, function () {
		if (now() < sureUntil) { sureUntil = 0; about = 0; outlet(0, "factory"); }
		else { sureUntil = now() + 3000; later(3100); }
	});
	button(x + 110, y + 59, 72, 14, "LOAD THE ROM", 6.5, false);
	hit(x + 110, y + 59, 72, 14, function () { about = 0; outlet(0, "loadrom"); });
	button(x + LCD.w - 60, y + 59, 48, 14, "CLOSE", 6.5, false);
	hit(x + LCD.w - 60, y + 59, 48, 14, function () { about = 0; });
}

function clip(t, size, w) {
	mgraphics.select_font_face("Arial Bold");
	mgraphics.set_font_size(size);
	if (mgraphics.text_measure(t)[0] <= w) return t;
	while (t.length > 1 && mgraphics.text_measure(t + "...")[0] > w) t = t.substr(0, t.length - 1);
	return t + "...";
}
function star(x, y, r, on) {
	for (var i = 0; i < 10; i++) {
		var a = i * Math.PI / 5, k = i % 2 ? r * 0.45 : r;
		if (i) mgraphics.line_to(x + k * Math.sin(a), y - k * Math.cos(a)); else mgraphics.move_to(x, y - r);
	}
	mgraphics.close_path();
	if (on) { rgb(C.on); mgraphics.fill(); } else { rgb(C.line); mgraphics.set_line_width(0.7); mgraphics.stroke(); }
}

function drawLibrary() {
	var x = LCD.x, y = LCD.y, i, l = matching(), cats = categories(), n = pages();
	function b(bx, w, label, on, act) { button(bx, y + 3.5, w, 13, label, 6.3, on); hit(bx, y + 3.5, w, 13, act); }
	// the top row: the typing field (a textedit lies there), then the actions
	rgb(C.sub); text(naming ? "NAME" : "SEARCH", x + 61, y + 10, 7, "r");
	rgb(C.line); rrect(x + 65, y + 2.5, 122, 15, 2);
	rgb(C.bg); rrect(x + 66, y + 3.5, 120, 13, 1.5);
	if (naming) {
		b(x + 192, 42, "SAVE", true, confirmName);
		b(x + 237, 42, "CANCEL", false, function () { naming = 0; field(true, query); });
	} else {
		b(x + 192, 34, "SAVE", false, function () { naming = 1; outlet(0, "libcapture"); });
		b(x + 229, 40, "IMPORT", false, function () { outlet(0, "libimport"); });
		b(x + 272, 40, "FOLDER", false, function () { outlet(0, "libfolder"); });
		var sure = now() < deleteUntil, mine = current.id >= 1000;
		if (mine) b(x + 315, 40, sure ? "SURE?" : "DELETE", sure, function () {
			if (now() < deleteUntil) { deleteUntil = 0; outlet(0, "libdelete", current.id); current = { id: -1, name: "" }; }
			else { deleteUntil = now() + 3000; later(3100); }
		});
	}
	b(x + LCD.w - 18, 14, "X", false, function () { openLibrary(false); });
	// the categories, in two columns when there are many
	var two = cats.length > 5, cw = two ? 45 : 60;
	for (i = 0; i < cats.length && i < 10; i++) (function (c, k) {
		var bx = x + 5 + Math.floor(k / 5) * (cw + 1), by = y + 20 + (k % 5) * 11;
		if (c === cat) { rgb(C.on); rrect(bx, by, cw, 10.4, 1.5); }
		rgb(c === cat ? C.onink : C.txt); text(clip(c, two ? 6.2 : 7, cw - 4), bx + 3, by + 5.2, two ? 6.2 : 7, "l");
		hit(bx, by, cw, 11, function () { cat = c; page = 0; });
	})(cats[i], i);
	// the presets: three columns of five
	var lx = x + (two ? 100 : 70), w = (x + LCD.w - 16 - lx) / 3;
	if (!l.length) { rgb(C.sub); text(query ? "Nothing found" : cat === "Favourites" ? "Click a star to add favourites" : "Click SAVE to keep the current sound", lx + w * 1.5, y + 46, 8, "c", true); }
	for (i = 0; i < PER && page * PER + i < l.length; i++) (function (t, k) {
		var bx = lx + Math.floor(k / 5) * w, by = y + 20 + (k % 5) * 11, on = t.id === current.id;
		if (on) { rgb(C.dim); rrect(bx, by, w - 2, 10.4, 1.5); }
		star(bx + 6, by + 5.4, 3.2, t.fav);
		rgb(on ? C.ink : C.txt); text(clip(t.name, 7.2, w - 18), bx + 12.5, by + 5.2, 7.2, "l");
		hit(bx + 11, by, w - 13, 11, function () { load(t); });
		hit(bx, by, 11, 11, function () { outlet(0, "libfav", t.id); });
	})(l[page * PER + i], i);
	// the pages
	var px = x + LCD.w - 9;
	rgb(page > 0 ? C.txt : C.line); tri(px - 4, y + 30, px + 4, y + 30, px, y + 24);
	rgb(page < n - 1 ? C.txt : C.line); tri(px - 4, y + 65, px + 4, y + 65, px, y + 71);
	rgb(C.sub); text(String(page + 1), px, y + 42, 6.5); text("/" + n, px, y + 52, 6.5);
	hit(px - 8, y + 20, 16, 16, function () { if (page > 0) page--; });
	hit(px - 8, y + 59, 16, 16, function () { if (page < pages() - 1) page++; });
}

function drawLogo(x, y, h, c) {
	function path(p) {
		for (var i = 0; i < p.length; i += 2)
			if (i) mgraphics.line_to(x + p[i] * h, y + p[i + 1] * h); else mgraphics.move_to(x + p[0] * h, y + p[1] * h);
		mgraphics.close_path();
	}
	var i, j;
	rgb(c);
	for (i = 0; i < LOGO_FILL.length; i++) {
		for (j = 0; j < LOGO_FILL[i].length; j++) path(LOGO_FILL[i][j]);
		mgraphics.fill();
	}
	for (i = 0; i < LOGO_LINE.length; i++) {
		mgraphics.set_line_width(LOGO_LINE[i][0] * h);
		for (j = 0; j < LOGO_LINE[i][1].length; j++) path(LOGO_LINE[i][1][j]);
		mgraphics.stroke();
	}
}

function paint() {
	var i;
	hits = [];
	mgraphics.save();
	rgb(C.bg); frect(0, 0, winW, winH);
	mgraphics.translate(OX, OY);
	mgraphics.scale(Z, Z);

	rgb(C.txt); text("HELIX", 8, 12, 13, "l");
	hit(4, 2, 166, 19, function () { var a = about ? 0 : 1; openLibrary(false); about = a; });
	drawLogo(58, 3.5, 17, C.txt);
	rgb(C.sub);
	text("ticcoross.gumroad.com", 660, 12, 8, "r", true);
	hit(560, 2, 102, 19, function () { max.launchbrowser(STORE); });
	rgb(C.txt); text("v" + VERSION, 692, 12, 8.5, "r");

	for (i = 0; i < KNOBS.length; i++) knob(KNOBS[i]);
	rgb(C.sub); text("A", 62, 84, 6.5); text("B", 94, 84, 6.5);

	// the unit's buttons and footswitches
	for (i = 0; i < SIDE.length; i++) {
		var bx = SX + (i % 2) * SP[0], by = SY + Math.floor(i / 2) * SP[1], s = SIDE[i][1];
		var lit = s === "pedalin" ? Number(ctlv.pedalin) > 0 : s === 7 ? bypassed() : pressed === "s" + s;
		button(bx, by, SW, SH, SIDE[i][0], i < 2 ? 6.6 : 7, lit);
		if (BIG) (function (s) {
			hit(bx, by, SW, SH, function () { if (s === "pedalin") outlet(1, "set", "pedalin", Number(ctlv.pedalin) > 0 ? 0 : 1); else press(s); });
		})(s);
	}

	rgb(C.edge); rrect(LCD.x, LCD.y, LCD.w, LCD.h, 4);
	rgb(C.glass); rrect(LCD.x + 1, LCD.y + 1, LCD.w - 2, LCD.h - 2, 3);
	if (about) drawAbout();
	else if (libOpen && ustate !== 0) drawLibrary();
	else if (ustate === 2) drawUnit();
	else if (ustate === 0) drawRoms();
	else { rgb(C.ink); text("Starting...", LCD.x + LCD.w / 2, LCD.y + LCD.h / 2, 11); }
	if (now() < noteUntil) {
		rgb(C.on); rrect(LCD.x + 97, LCD.y + 28, 200, 20, 3);
		rgb(C.onink); text(noteText, LCD.x + 197, LCD.y + 38, 9);
	}

	// the PARAMETER knob's 16 positions
	for (i = 0; i < 16; i++) {
		var kx = KX + (i % 8) * KP, ky = KY[Math.floor(i / 8)];
		button(kx, ky, KW, KH, PARAMS[i], PARAMS[i].length > 8 ? 6.2 : 7, ustate === 2 ? knobs[1] === i : Number(ctlv.parameter) === i);
		if (BIG) (function (n) { hit(kx, ky, KW, KH, function () { outlet(1, "set", "parameter", n); }); })(i);
	}

	button(WHEEL.x - 24, 24.5, 48, 14, "VALUE", 7.5, on(L_VALUE));
	rgb(C.line); oval(WHEEL.x, WHEEL.y, WHEEL.r);
	rgb(C.knob); oval(WHEEL.x, WHEEL.y, WHEEL.r - 1.5);
	var dx = WHEEL.x + Math.sin(angle) * 20, dy = WHEEL.y - Math.cos(angle) * 20;
	rgb(C.line); oval(dx, dy, 9.5); rgb(C.glass); oval(dx, dy, 8.5);
	for (i = 0; i < 2; i++) {
		button(VKEYS[i][1], VY, VKEYS[i][2], KH, VKEYS[i][0], 12, false);
		if (BIG) (function (n) { hit(VKEYS[n][1], VY, VKEYS[n][2], KH, function () { turn(n ? 1 : -1); }); })(i);
	}

	rgb(C.txt); text(on(L_REG) ? "REGISTER" : "PRESET", MENU.x, 30, 8, "l");
	// the library: previous, open, next (mappable buttons lie over the arrows in the device)
	button(PBAR.x, PBAR.y, 18, PBAR.h, " ", 7, false);
	button(PBAR.x + 72, PBAR.y, 18, PBAR.h, " ", 7, false);
	rgb(C.txt); tri(PBAR.x + 6, PBAR.y + 8, PBAR.x + 11.5, PBAR.y + 4.5, PBAR.x + 11.5, PBAR.y + 11.5);
	tri(PBAR.x + 84, PBAR.y + 8, PBAR.x + 78.5, PBAR.y + 4.5, PBAR.x + 78.5, PBAR.y + 11.5);
	button(PBAR.x + 20, PBAR.y, 50, PBAR.h, "PRESETS", 7.5, libOpen === 1);
	hit(PBAR.x + 20, PBAR.y, 50, PBAR.h, function () { openLibrary(!libOpen); });
	button(REG.x, REG.y, REG.w, REG.h, "REGISTER / PRESET", 6.6, on(L_REG));
	button(AB.x, AB.y, AB.w, AB.h, "A / B", 12, on(L_B));
	if (BIG) {
		hit(PBAR.x, PBAR.y, 18, PBAR.h, function () { step(-1); });
		hit(PBAR.x + 72, PBAR.y, 18, PBAR.h, function () { step(1); });
		hit(REG.x, REG.y, REG.w, REG.h, function () { press(3); });
		hit(AB.x, AB.y, AB.w, AB.h, function () { press(4); });
		button(MENU.x, MENU.y, 20, MENU.h, "-", 11, false);
		button(MENU.x + 70, MENU.y, 20, MENU.h, "+", 11, false);
		var p = Number(ctlv.program);
		rgb(C.txt); text(clip((p + 1) + " " + EFFECTS[p], 6.6, 48), MENU.x + 45, MENU.y + 8, 6.6);
		hit(MENU.x, MENU.y, 20, MENU.h, function () { outlet(1, "set", "program", (Number(ctlv.program) + 15) % 16); });
		hit(MENU.x + 70, MENU.y, 20, MENU.h, function () { outlet(1, "set", "program", (Number(ctlv.program) + 1) % 16); });
	} else {
		button(OPEN.x, OPEN.y, OPEN.w, OPEN.h, "DETACH", 7.5, false);
		hit(OPEN.x, OPEN.y, OPEN.w, OPEN.h, function () { outlet(1, "open"); });
	}
	button(TOP.x, TOP.y, TOP.w, TOP.h, "ON TOP", 7, Number(ctlv.ontop) > 0);
	if (BIG) hit(TOP.x, TOP.y, TOP.w, TOP.h, function () { outlet(1, "set", "ontop", Number(ctlv.ontop) > 0 ? 0 : 1); });
	mgraphics.restore();
}

// ---- The detached window: the panel follows its size, in proportion and centred -------------

function fit(w, h) {
	winW = w; winH = h;
	Z = Math.max(0.3, Math.min(w / W, h / H));
	OX = Math.max(0, (w - W * Z) / 2);
	OY = Math.max(0, (h - H * Z) / 2);
}
function follow() {
	var wind = panelPatcher ? panelPatcher.wind : null;
	if (!wind || !wind.visible) return;
	var s = wind.size;
	if (!s || s[0] < 50 || s[1] < 20 || (s[0] === winW && s[1] === winH)) return;
	fit(s[0], s[1]);
	this.box.setboxattr("patching_rect", [0, 0, winW, winH]);
	this.box.setboxattr("presentation_rect", [0, 0, winW, winH]);
	if (libOpen) field(true);
	redraw();
}
follow.local = 1;
fit.local = 1;
if (BIG) {
	var follower = new Task(follow, this);
	follower.interval = 100;
	follower.repeat();
}
function notifydeleted() { if (BIG) follower.cancel(); }
notifydeleted.local = 1;

// ---- Mouse ---------------------------------------------------------------------------------

function press(s) {
	outlet(0, "press", s);
	pressed = "s" + s;
	var t = new Task(function () { pressed = ""; redraw(); }, this);
	t.schedule(150);
}
function turn(d) { angle += d * 0.26; outlet(0, "wheel", d); redraw(); }

function inCircle(x, y, c, r) { return (x - c.x) * (x - c.x) + (y - c.y) * (y - c.y) <= r * r; }

function onclick(x, y, but, cmd, shift) {
	x = (x - OX) / Z; y = (y - OY) / Z;
	for (var i = hits.length - 1; i >= 0; i--) {
		var h = hits[i];
		if (x >= h.x && x < h.x + h.w && y >= h.y && y < h.y + h.h) { h.act(); redraw(); return; }
	}
	if (inCircle(x, y, WHEEL, WHEEL.r)) { drag = { wheel: 1, x: x, y: y, rest: 0 }; return; }
	if (BIG)
		for (i = 0; i < KNOBS.length; i++)
			if (inCircle(x, y, KNOBS[i], KNOBS[i].r + 2)) drag = { knob: KNOBS[i], y: y, v: Number(ctlv[KNOBS[i].name]) };
}
onclick.local = 1;

function ondrag(x, y, but, cmd, shift) {
	x = (x - OX) / Z; y = (y - OY) / Z;
	if (!drag) return;
	if (drag.wheel) {
		if (!but) { drag = null; return; }
		// round the centre as a hand turns it, near the centre up and down
		var ax = drag.x - WHEEL.x, ay = drag.y - WHEEL.y, bx = x - WHEEL.x, by = y - WHEEL.y, d;
		if (ax * ax + ay * ay > 100 && bx * bx + by * by > 100) d = Math.atan2(ax * by - ay * bx, ax * bx + ay * by) / 0.26;
		else d = (drag.y - y) / 5;
		drag.x = x; drag.y = y;
		drag.rest += d;
		var n = drag.rest > 0 ? Math.floor(drag.rest) : Math.ceil(drag.rest);
		if (n !== 0) { drag.rest -= n; turn(n); }
		return;
	}
	if (!but) { drag = null; return; }
	var v = drag.v + (drag.y - y) * (shift ? 0.01 : 0.07);
	drag.v = v < 0 ? 0 : v > 10 ? 10 : v;
	drag.y = y;
	outlet(1, "set", drag.knob.name, drag.v);
}
ondrag.local = 1;

function ondblclick(x, y, but, cmd, shift) {
	if (BIG)
		for (var i = 0; i < KNOBS.length; i++)
			if (inCircle((x - OX) / Z, (y - OY) / Z, KNOBS[i], KNOBS[i].r + 2)) { outlet(1, "set", KNOBS[i].name, KNOBS[i].init); return; }
	onclick(x, y, but, cmd, shift);
}
ondblclick.local = 1;

var scroll = 0;
function onwheel(x, y, dx, dy) {
	if (!inCircle((x - OX) / Z, (y - OY) / Z, WHEEL, WHEEL.r)) return;
	scroll += dy * 4;
	var n = scroll > 0 ? Math.floor(scroll) : Math.ceil(scroll);
	if (n !== 0) { scroll -= n; turn(n > 5 ? 5 : n < -5 ? -5 : n); }
}
onwheel.local = 1;

function onresize() { redraw(); }
onresize.local = 1;
