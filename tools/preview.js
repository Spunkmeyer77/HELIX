// Draws the panel script without Max, as an SVG: node tools/preview.js <mode> [big [width height]] > out.svg
// Modes: play, edit, roms, about, library. The display's letters here are drawn for the preview only.
const fs = require('fs'), path = require('path');
const mode = process.argv[2] || 'play', big = process.argv[3] === 'big';
const W = big ? Number(process.argv[4] || 1400) : 700, H = big ? Number(process.argv[5] || 338) : 169;
let out = [], d = '', col = '#000', op = 1, lw = 1, font = 10, bold = true, pos = [0, 0], off = [0, 0];
const f = (v) => (Math.round(v * 100) / 100).toString();
const ell = (x, y, w, h) => `M${f(x)} ${f(y + h / 2)}a${f(w / 2)} ${f(h / 2)} 0 1 0 ${f(w)} 0a${f(w / 2)} ${f(h / 2)} 0 1 0 ${f(-w)} 0z`;
global.mgraphics = {
	init() {}, redraw() {}, save() { out.push('<g>'); }, restore() { out.push('</g>'); },
	translate(a, b) { out.push(`</g><g transform="translate(${a} ${b})">`); off = [a, b]; },
	scale(a, b) { out.push(`</g><g transform="translate(${off}) scale(${a} ${b})">`); },
	set_source_rgba(r, g, b, a) { col = `rgb(${[r, g, b].map((v) => Math.round(v * 255))})`; op = a; },
	rectangle(x, y, w, h) { d += `M${f(x)} ${f(y)}h${f(w)}v${f(h)}h${f(-w)}z`; },
	rectangle_rounded(x, y, w, h, rw) { const r = rw / 2; d += `M${f(x + r)} ${f(y)}h${f(w - 2 * r)}a${r} ${r} 0 0 1 ${r} ${r}v${f(h - 2 * r)}a${r} ${r} 0 0 1 ${-r} ${r}h${f(2 * r - w)}a${r} ${r} 0 0 1 ${-r} ${-r}v${f(2 * r - h)}a${r} ${r} 0 0 1 ${r} ${-r}z`; },
	ellipse(x, y, w, h) { d += ell(x, y, w, h); },
	move_to(x, y) { pos = [x, y]; d += `M${f(x)} ${f(y)}`; }, line_to(x, y) { d += `L${f(x)} ${f(y)}`; }, close_path() { d += 'z'; },
	set_line_width(w) { lw = w; },
	fill() { out.push(`<path d="${d}" fill="${col}" fill-opacity="${op}"/>`); d = ''; },
	stroke() { out.push(`<path d="${d}" fill="none" stroke="${col}" stroke-opacity="${op}" stroke-width="${lw}"/>`); d = ''; },
	select_font_face(n) { bold = /Bold/.test(n); }, set_font_size(s) { font = s; },
	text_measure(t) { let w = 0; for (const c of t) w += /[ilI.,:'|]/.test(c) ? 0.28 : /[mwMW@]/.test(c) ? 0.86 : /[A-Z]/.test(c) ? 0.69 : 0.555; return [w * font * (bold ? 1.02 : 0.95), font]; },
	show_text(t) { out.push(`<text x="${f(pos[0])}" y="${f(pos[1])}" font-family="Liberation Sans,Arial" font-weight="${bold ? 700 : 400}" font-size="${font}" fill="${col}">${t.replace(/&/g, '&amp;').replace(/</g, '&lt;')}</text>`); d = ''; }
};
global.outlet = () => {}; global.arrayfromargs = (a) => Array.from(a); global.Task = function () { this.schedule = this.repeat = () => {}; };
global.max = {}; global.jsarguments = ['x'].concat(big ? ['big'] : []);
const src = fs.readFileSync(path.join(__dirname, '..', 'device', 'helix_panel.js'), 'utf8');
const msg = (name, ...a) => `messagename=${JSON.stringify(name)};anything(...${JSON.stringify(a)});`;
const mine = [['Swirl Pad', '4 CENTRIFUGE', 1], ['Slow Orbit', '3 ORBITS', 0], ['Dub Space', '9 DEJA VU', 1], ['Glass Choir', '10 CHOIR', 0], ['Drexciya Deep', '13 SHADOW', 1], ['Ice Shimmer', '11 SHIMMER', 0]];
const fx = ['Reflexion', 'Atmosphere', 'Orbits', 'Centrifuge', 'Aerosol', 'Mosaic', 'Maze', 'Duo', 'Deja Vu', 'Choir', 'Shimmer', 'Sweep', 'Shadow', 'Cycloid', 'Bleen', 'Fractal'];
const lib = msg('libclear') + fx.map((n, i) => msg('libitem', i, (i + 1) + ' ' + n, 'Factory', i === 3 ? 1 : 0)).join('') + mine.map((m, i) => msg('libitem', 1000 + i, ...m)).join('') + msg('libdone') + msg('preset', 1004, 'Drexciya Deep') + 'libOpen=1;';
// "04" with A lit, then RATE 1 at 37 with VALUE lit
new Function('var messagename;' + src + ';' + (mode === 'roms' ? msg('roms', 0) + msg('state', 0)
	: msg('state', 2) + msg('ctl', 'program', 3) + msg('ctl', 'parameter', 10) + msg('ctl', 'pedal', 0) + (mode === 'edit' ? msg('display', 0x4f, 0x07 | 0x80, 4 | 32, 3, 10) : msg('display', 0x3f, 0x66, 1 | 32, 3, 10)))
	+ (mode === 'about' ? 'about=1;' : '') + (mode === 'library' ? lib : '') + (big ? `fit(${W}, ${H});` : '') + 'paint();')();
console.log(`<svg xmlns="http://www.w3.org/2000/svg" width="${W}" height="${H}" viewBox="0 0 ${W} ${H}">${out.join('')}</svg>`);
