// helix~: the Max external of HELIX, Lemus's Lexicon Vortex emulation in a Live device.
// Copyright (C) 2026 Transistor Labs. AGPL-3.0-or-later (see LICENSE).
//
// Inlets:  0 signal left and messages, 1 signal right.
// Outlets: 0, 1 signal; 2 display messages (state, roms, display, program, parameter, note, and the
//          library: libclear, libitem, libdone, preset, saveas, folder);
//          3 "ram ..." for the pattr that keeps the unit in the Live set.
#include "ext.h"
#include "ext_obex.h"
#include "z_dsp.h"

#include "Engine.h"
#include "Library.h"

#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

struct t_helix {
	t_pxobject ob;
	helix::Engine *engine;
	helix::RomStore *store;
	helix::Bytes *ram;      // the Live set's state, as last loaded or saved
	helix::Library *library;
	helix::Bytes *captured; // a snapshot waiting for its name
	std::filesystem::path *current; // the library preset last loaded or saved
	helix::Display *shown;
	t_outlet *outDisplay, *outStore;
	t_clock *clock;
	void *qelem;
	double pedal;
	long started, shownState, value, plugged;
};

static t_class *s_class = nullptr;

static void sendLongs(t_outlet *o, const char *name, const std::vector<long> &v)
{
	std::vector<t_atom> av(v.size() + 1);
	for (size_t i = 0; i < v.size(); ++i)
		atom_setlong(&av[i], v[i]);
	outlet_anything(o, gensym(name), short(v.size()), av.data());
}

static void note(t_helix *x, const char *text)
{
	t_atom a;
	atom_setsym(&a, gensym(text));
	outlet_anything(x->outDisplay, gensym("note"), 1, &a);
}

static std::string titled(const char *upper) // "DEJA VU" -> "Deja Vu"
{
	std::string s = upper;
	for (size_t k = 1; k < s.size(); ++k)
		if (s[k - 1] != ' ')
			s[k] = char(std::tolower(static_cast<unsigned char>(s[k])));
	return s;
}

// ---- The library -------------------------------------------------------------------------

constexpr long kLibraryIds = 1000; // 0-15 are the factory presets

static void sendPreset(t_helix *x, long id, const std::string &name)
{
	t_atom av[2];
	atom_setlong(av, id);
	atom_setsym(av + 1, gensym(name.c_str()));
	outlet_anything(x->outDisplay, gensym("preset"), 2, av);
}

static void sendItem(t_helix *x, long id, const std::string &name, const std::string &category, bool favourite)
{
	t_atom av[4];
	atom_setlong(av, id);
	atom_setsym(av + 1, gensym(name.c_str()));
	atom_setsym(av + 2, gensym(category.c_str()));
	atom_setlong(av + 3, favourite ? 1 : 0);
	outlet_anything(x->outDisplay, gensym("libitem"), 4, av);
}

static void sendLibrary(t_helix *x)
{
	outlet_anything(x->outDisplay, gensym("libclear"), 0, nullptr);
	for (long n = 0; n < 16; ++n)
		sendItem(x, n, std::to_string(n + 1) + " " + titled(helix::kEffectNames[n]), "Factory", x->library->factoryFavourite(int(n)));
	const auto &v = x->library->presets();
	for (size_t i = 0; i < v.size(); ++i)
		sendItem(x, kLibraryIds + long(i), v[i].name, v[i].category, v[i].favourite);
	outlet_anything(x->outDisplay, gensym("libdone"), 0, nullptr);
	if (!x->current->empty()) // its place in the list may have changed
		for (size_t i = 0; i < v.size(); ++i)
			if (v[i].file == *x->current)
				sendPreset(x, kLibraryIds + long(i), v[i].name);
}

static void sendRoms(t_helix *x) { sendLongs(x->outDisplay, "roms", {x->engine->hasRom() ? 1 : 0}); }

static void boot(t_helix *x)
{
	x->engine->boot(*x->ram);
	x->shownState = -1;
}

// ---- The display, 30 times a second on the main thread ------------------------------------

static void sendDisplay(t_helix *x, const helix::Display &d, bool all)
{
	const auto &s = *x->shown;
	if (all || d.digits != s.digits || d.lamps != s.lamps || d.program != s.program || d.parameter != s.parameter)
		sendLongs(x->outDisplay, "display", {d.digits[0], d.digits[1], d.lamps, d.program, d.parameter});
	// the knobs, for Live's menus (a library preset moves them)
	if (all || d.program != s.program)
		sendLongs(x->outDisplay, "program", {d.program});
	if (all || d.parameter != s.parameter)
		sendLongs(x->outDisplay, "parameter", {d.parameter});
	*x->shown = d;
}

static void poll(t_helix *x)
{
	if (!x->started)
		return;
	auto &e = *x->engine;
	const long state = long(e.state());
	if (state != x->shownState) {
		x->shownState = state;
		sendLongs(x->outDisplay, "state", {state});
		if (state == helix::Engine::kReady)
			sendDisplay(x, e.display(), true);
	}
	if (state != helix::Engine::kReady)
		return;
	const auto d = e.display();
	if (d != *x->shown)
		sendDisplay(x, d, false);
	using Event = helix::Engine::Event;
	const Event ev = e.service();
	if (ev.kind == Event::kState) {
		*x->ram = ev.data;
		const auto v = helix::encodeState(ev.data);
		std::vector<t_atom> av(v.size());
		for (size_t i = 0; i < v.size(); ++i)
			atom_setlong(&av[i], v[i]);
		outlet_anything(x->outStore, gensym("ram"), short(av.size()), av.data());
	} else if (ev.kind == Event::kSnapshot) {
		*x->captured = ev.data;
		t_atom a;
		atom_setsym(&a, gensym(titled(helix::kEffectNames[helix::presetEffect(ev.data)]).c_str()));
		outlet_anything(x->outDisplay, gensym("saveas"), 1, &a);
	}
}

static void tick(t_helix *x)
{
	qelem_set(x->qelem);
	clock_fdelay(x->clock, 33);
}

// ---- Messages -----------------------------------------------------------------------------

// start: the device has loaded, and its stored state has arrived if there is one.
static void doStart(t_helix *x, t_symbol *, short, t_atom *)
{
	if (x->started)
		return;
	x->started = 1;
	x->engine->setRom(x->store->load());
	sendRoms(x);
	boot(x);
	x->library->scan();
	sendLibrary(x);
}
static void m_start(t_helix *x) { defer_low(x, (method)doStart, nullptr, 0, nullptr); }

// refresh: the panel or the big window wants everything again.
static void doRefresh(t_helix *x, t_symbol *, short, t_atom *)
{
	sendRoms(x);
	sendLongs(x->outDisplay, "state", {long(x->engine->state())});
	if (x->engine->state() == helix::Engine::kReady)
		sendDisplay(x, x->engine->display(), true);
	sendLibrary(x);
}
static void m_refresh(t_helix *x) { defer_low(x, (method)doRefresh, nullptr, 0, nullptr); }

// ram <numbers>: from the pattr, when the set loads or Live undoes.
static void doRam(t_helix *x, t_symbol *, short argc, t_atom *argv)
{
	std::vector<long> v(size_t(argc > 0 ? argc : 0));
	for (size_t i = 0; i < v.size(); ++i)
		v[i] = long(atom_getlong(argv + i));
	helix::Bytes ram;
	if (!helix::decodeState(v, ram)) {
		object_warn((t_object *)x, "stored state not recognised: the unit starts as a new one");
		return;
	}
	if (ram == *x->ram)
		return;
	*x->ram = std::move(ram);
	if (x->started)
		boot(x);
}
static void m_ram(t_helix *x, t_symbol *s, long argc, t_atom *argv) { defer(x, (method)doRam, s, short(argc), argv); }
static void m_none(t_helix *) {} // what the pattr gives back after a factory reset
static void m_int(t_helix *, t_atom_long) {} // the pattr of a new device, with nothing in it yet

static void doFactory(t_helix *x, t_symbol *, short, t_atom *)
{
	x->ram->clear();
	boot(x);
	note(x, "FACTORY RESET");
	outlet_anything(x->outStore, gensym("none"), 0, nullptr); // the stored state goes too
}
static void m_factory(t_helix *x) { defer_low(x, (method)doFactory, nullptr, 0, nullptr); }

// The user's choice of a file, or an empty path.
static std::filesystem::path askFile(t_helix *x, const char *prompt)
{
	char name[MAX_FILENAME_CHARS] = "";
	short path = 0;
	t_fourcc type = 0;
	open_promptset(prompt);
	if (open_dialog(name, &path, &type, nullptr, 0) != 0)
		return {};
	char full[MAX_PATH_CHARS], native[MAX_PATH_CHARS];
	if (path_toabsolutesystempath(path, name, full) != MAX_ERR_NONE) {
		object_error((t_object *)x, "can't resolve the file's path");
		return {};
	}
	path_nameconform(full, native, PATH_STYLE_NATIVE, PATH_TYPE_BOOT);
	return std::filesystem::u8path(native);
}

static void doLoadRom(t_helix *x, t_symbol *, short, t_atom *)
{
	const auto file = askFile(x, "Choose the Vortex ROM (vortex_u5_v1.1.bin)");
	if (file.empty())
		return;
	if (!x->store->import(file)) {
		note(x, "NOT THE VORTEX 1.1 ROM");
		return;
	}
	x->engine->boot({}); // stops the unit while its ROM changes
	x->engine->waitForBoot();
	x->engine->setRom(x->store->load());
	sendRoms(x);
	if (x->engine->hasRom())
		boot(x);
}
static void m_loadrom(t_helix *x) { defer_low(x, (method)doLoadRom, nullptr, 0, nullptr); }

static void doLibOpen(t_helix *x, t_symbol *, short, t_atom *)
{
	x->library->scan();
	sendLibrary(x);
}
static void m_libopen(t_helix *x) { defer_low(x, (method)doLibOpen, nullptr, 0, nullptr); }

static void doLibLoad(t_helix *x, t_symbol *, short, t_atom *argv)
{
	const long id = long(atom_getlong(argv));
	if (id >= 0 && id < 16) {
		x->current->clear();
		x->engine->selectPreset(int(id));
		return;
	}
	const size_t i = size_t(id - kLibraryIds);
	const helix::Bytes s = id >= kLibraryIds ? x->library->read(i) : helix::Bytes();
	if (s.empty() || !x->engine->loadSnapshot(s)) {
		note(x, "CAN'T READ THAT PRESET");
		return;
	}
	*x->current = x->library->presets()[i].file;
	sendPreset(x, id, x->library->presets()[i].name);
}
static void m_libload(t_helix *x, long id)
{
	t_atom a;
	atom_setlong(&a, id);
	defer_low(x, (method)doLibLoad, nullptr, 1, &a);
}

static void doLibFav(t_helix *x, t_symbol *, short, t_atom *argv)
{
	const long id = long(atom_getlong(argv));
	if (id >= kLibraryIds)
		x->library->toggleFavourite(size_t(id - kLibraryIds));
	else if (id >= 0 && id < 16)
		x->library->toggleFactoryFavourite(int(id));
	sendLibrary(x);
}
static void m_libfav(t_helix *x, long id)
{
	t_atom a;
	atom_setlong(&a, id);
	defer_low(x, (method)doLibFav, nullptr, 1, &a);
}

static void doLibDelete(t_helix *x, t_symbol *, short, t_atom *argv)
{
	const long id = long(atom_getlong(argv));
	if (id >= kLibraryIds && x->library->remove(size_t(id - kLibraryIds))) {
		x->current->clear();
		note(x, "MOVED TO DELETED PRESETS");
	}
	sendLibrary(x);
}
static void m_libdelete(t_helix *x, long id)
{
	t_atom a;
	atom_setlong(&a, id);
	defer_low(x, (method)doLibDelete, nullptr, 1, &a);
}

// Saving: the unit gives a snapshot (libcapture), the panel asks for a name (libsave).
static void m_libcapture(t_helix *x) { x->engine->takeSnapshot(); }
static void doLibSave(t_helix *x, t_symbol *, short argc, t_atom *argv)
{
	if (x->captured->empty())
		return;
	std::string name;
	for (short i = 0; i < argc; ++i) { // a name typed as "12 Echo 3" may come as numbers and words
		char word[512] = "";
		if (atom_gettype(argv + i) == A_SYM)
			name += (i ? " " : "") + std::string(atom_getsym(argv + i)->s_name);
		else if (atom_gettype(argv + i) == A_LONG)
			name += (i ? " " : "") + std::to_string(long(atom_getlong(argv + i)));
		else {
			std::snprintf(word, sizeof word, "%g", atom_getfloat(argv + i));
			name += (i ? " " : "") + std::string(word);
		}
	}
	const int at = x->library->save(*x->captured, name);
	x->captured->clear();
	if (at >= 0)
		*x->current = x->library->presets()[size_t(at)].file;
	note(x, at >= 0 ? "PRESET SAVED" : "CAN'T WRITE THE PRESET");
	sendLibrary(x);
}
static void m_libsave(t_helix *x, t_symbol *s, long argc, t_atom *argv) { defer_low(x, (method)doLibSave, s, short(argc), argv); }

static void doLibImport(t_helix *x, t_symbol *, short, t_atom *)
{
	const auto file = askFile(x, "Choose a HELIX preset (.hlx)");
	if (file.empty())
		return;
	note(x, x->library->importFile(file) ? "PRESET IMPORTED" : "NOT A HELIX PRESET");
	sendLibrary(x);
}
static void m_libimport(t_helix *x) { defer_low(x, (method)doLibImport, nullptr, 0, nullptr); }

static void doLibFolder(t_helix *x, t_symbol *, short, t_atom *)
{
	std::error_code ec;
	std::filesystem::create_directories(x->library->folder(), ec);
	const auto u = x->library->folder().generic_u8string();
	std::string path(u.begin(), u.end());
	if (path.empty() || path[0] != '/')
		path = "/" + path; // file:///C:/...
	t_atom a;
	atom_setsym(&a, gensym(path.c_str()));
	outlet_anything(x->outDisplay, gensym("folder"), 1, &a);
}
static void m_libfolder(t_helix *x) { defer_low(x, (method)doLibFolder, nullptr, 0, nullptr); }

// press <switch>: vortex::Board's numbering (0 STORE, 1 CLEAR, 2 PEDAL/TAP, 3 REGISTER/PRESET, 4 A/B,
// 5-8 the footswitches TAP, A/B, BYPASS, STEP).
static void m_press(t_helix *x, long s) { x->engine->press(helix::Switch(s)); }
static void m_program(t_helix *x, long n) { x->engine->setKnob(vortex::Board::kProgram, int(n)); }
static void m_parameter(t_helix *x, long n) { x->engine->setKnob(vortex::Board::kParameter, int(n)); }
static void m_wheel(t_helix *x, long d) { x->engine->turnValue(int(d)); }
// value <0-127>: the Value parameter. How far it moves is how far VALUE turns.
static void m_value(t_helix *x, long v)
{
	if (x->value >= 0 && x->engine->state() == helix::Engine::kReady && v != x->value)
		x->engine->turnValue(int(v - x->value));
	x->value = v;
}
static void m_input(t_helix *x, double v) { x->engine->setInput(v); }
static void m_pedal(t_helix *x, double v)
{
	x->pedal = v;
	x->engine->setPedal(x->plugged != 0, v);
}
static void m_pedalin(t_helix *x, long v)
{
	x->plugged = v != 0;
	x->engine->setPedal(x->plugged != 0, x->pedal);
}

// ---- Audio --------------------------------------------------------------------------------

static void perform64(t_helix *x, t_object *, double **ins, long, double **outs, long, long n, long, void *)
{
	x->engine->process(ins[0], ins[1], outs[0], outs[1], int(n));
}

static void dsp64(t_helix *x, t_object *dsp, short *, double samplerate, long, long)
{
	x->engine->prepare(samplerate);
	object_method(dsp, gensym("dsp_add64"), x, perform64, 0, NULL);
}

// ---- Lifetime -----------------------------------------------------------------------------

static void *helix_new(t_symbol *, long, t_atom *)
{
	t_helix *x = (t_helix *)object_alloc(s_class);
	if (!x)
		return nullptr;
	dsp_setup((t_pxobject *)x, 2);
	x->outStore = (t_outlet *)outlet_new(x, NULL);
	x->outDisplay = (t_outlet *)outlet_new(x, NULL);
	outlet_new(x, "signal");
	outlet_new(x, "signal");
	x->engine = new helix::Engine();
	x->store = new helix::RomStore(helix::RomStore::defaultFolder());
	x->ram = new helix::Bytes();
	x->library = new helix::Library(helix::RomStore::defaultFolder());
	x->captured = new helix::Bytes();
	x->current = new std::filesystem::path();
	x->shown = new helix::Display();
	x->pedal = 0;
	x->started = x->plugged = 0;
	x->shownState = x->value = -1;
	x->qelem = qelem_new(x, (method)poll);
	x->clock = clock_new(x, (method)tick);
	clock_fdelay(x->clock, 100);
	return x;
}

static void helix_free(t_helix *x)
{
	dsp_free((t_pxobject *)x);
	clock_unset(x->clock);
	object_free(x->clock);
	qelem_free(x->qelem);
	delete x->library;
	delete x->captured;
	delete x->current;
	delete x->engine;
	delete x->store;
	delete x->ram;
	delete x->shown;
}

static void helix_assist(t_helix *, void *, long m, long a, char *s)
{
	static const char *const outs[] = {"(signal) left", "(signal) right", "display messages", "state for the pattr"};
	std::strcpy(s, m == ASSIST_INLET ? (a == 0 ? "(signal) left, messages" : "(signal) right") : outs[a & 3]);
}

void ext_main(void *)
{
	t_class *c = class_new("helix~", (method)helix_new, (method)helix_free, (long)sizeof(t_helix), 0L, A_GIMME, 0);
	class_addmethod(c, (method)dsp64, "dsp64", A_CANT, 0);
	class_addmethod(c, (method)helix_assist, "assist", A_CANT, 0);
	class_addmethod(c, (method)m_start, "start", 0);
	class_addmethod(c, (method)m_refresh, "refresh", 0);
	class_addmethod(c, (method)m_ram, "ram", A_GIMME, 0);
	class_addmethod(c, (method)m_none, "none", 0);
	class_addmethod(c, (method)m_int, "int", A_LONG, 0);
	class_addmethod(c, (method)m_factory, "factory", 0);
	class_addmethod(c, (method)m_loadrom, "loadrom", 0);
	class_addmethod(c, (method)m_press, "press", A_LONG, 0);
	class_addmethod(c, (method)m_program, "program", A_LONG, 0);
	class_addmethod(c, (method)m_parameter, "parameter", A_LONG, 0);
	class_addmethod(c, (method)m_wheel, "wheel", A_LONG, 0);
	class_addmethod(c, (method)m_value, "value", A_LONG, 0);
	class_addmethod(c, (method)m_input, "input", A_FLOAT, 0);
	class_addmethod(c, (method)m_pedal, "pedal", A_FLOAT, 0);
	class_addmethod(c, (method)m_pedalin, "pedalin", A_LONG, 0);
	class_addmethod(c, (method)m_libopen, "libopen", 0);
	class_addmethod(c, (method)m_libload, "libload", A_LONG, 0);
	class_addmethod(c, (method)m_libfav, "libfav", A_LONG, 0);
	class_addmethod(c, (method)m_libdelete, "libdelete", A_LONG, 0);
	class_addmethod(c, (method)m_libcapture, "libcapture", 0);
	class_addmethod(c, (method)m_libsave, "libsave", A_GIMME, 0);
	class_addmethod(c, (method)m_libimport, "libimport", 0);
	class_addmethod(c, (method)m_libfolder, "libfolder", 0);
	class_dspinit(c);
	class_register(CLASS_BOX, c);
	s_class = c;
}
