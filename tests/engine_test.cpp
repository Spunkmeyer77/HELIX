// Engine tests on firmware 1.1: engine_test FOLDER_WITH_THE_ROM (vortex_u5_v1.1.bin). Without it,
// only the state list and the ROM check run.
#include "Engine.h"
#include "Library.h"

#include <filesystem>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>

using namespace helix;
using vortex::Board;
static int fails = 0;
static void check(bool ok, const std::string &what)
{
	std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
	fails += !ok;
}

static char glyph(int m)
{
	static const struct { int mask; char c; } t[] = {{0x3f, '0'}, {0x06, '1'}, {0x5b, '2'}, {0x4f, '3'}, {0x66, '4'}, {0x6d, '5'},
		{0x7d, '6'}, {0x07, '7'}, {0x7f, '8'}, {0x6f, '9'}, {0x67, '9'}, {0x73, 'P'}, {0x7c, 'b'}, {0x00, ' '}};
	for (const auto &x : t)
		if (x.mask == (m & 0x7f))
			return x.c;
	return '?';
}
static std::string shown(const Engine &e)
{
	const auto d = e.display();
	std::string s{glyph(d.digits[0]), glyph(d.digits[1])};
	if (d.digits[1] & 0x80)
		s += '.';
	static const char *names[] = {" A", " B", " VALUE", " REG", " PEDAL", " LVL", " OVL"};
	for (int i = 0; i < 7; ++i)
		if ((d.lamps >> i) & 1)
			s += names[i];
	return s;
}
static void run(Engine &e, double seconds, double level = 0)
{
	const int n = 128;
	double inL[n], inR[n], oL[n], oR[n];
	static double ph = 0;
	for (int k = 0; k < int(seconds * 48000 / n); ++k) {
		for (int i = 0; i < n; ++i) {
			inL[i] = inR[i] = level * std::sin(ph);
			ph += 2 * 3.14159265 * 440 / 48000;
		}
		e.process(inL, inR, oL, oR, n);
	}
}

int main(int argc, char **argv)
{
	{
		Bytes b(0x22000);
		for (size_t i = 0; i < b.size(); ++i)
			b[i] = uint8_t(i * 7 / 300);
		Bytes back;
		check(decodeState(encodeState(b), back) && back == b, "a state survives the list");
		check(!isRom(Bytes(kRomSize, 0)), "an empty file isn't the ROM");
	}
	if (argc < 2) {
		std::printf(fails ? "FAILED\n" : "all passed (no ROM given)\n");
		return fails;
	}
	const Bytes rom = RomStore(argv[1]).load();
	check(isRom(rom), "vortex_u5_v1.1.bin is there");
	if (rom.empty())
		return 1;

	Engine e;
	e.setRom(rom);
	e.prepare(48000);
	auto t0 = std::chrono::steady_clock::now();
	e.boot({});
	e.waitForBoot();
	std::printf("      boot %.2f s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
	run(e, 0.3);
	check(shown(e) == "01 A", "a new unit shows effect 1, A: " + shown(e));
	e.setKnob(Board::kProgram, 3);
	run(e, 1.2);
	check(shown(e) == "04 A", "the PRESET knob picks 4: " + shown(e));
	e.setKnob(Board::kParameter, 10);
	run(e, 0.3);
	check(shown(e) == "32 A VALUE", "RATE 1 shows its value: " + shown(e));
	e.turnValue(10);
	run(e, 0.6);
	check(shown(e) == "42. A VALUE", "VALUE turns it: " + shown(e));
	e.press(Board::kAB);
	run(e, 1.0);
	e.setKnob(Board::kParameter, 0);
	run(e, 0.3);
	e.turnValue(-7);
	run(e, 0.5);
	check(shown(e).rfind("57. B VALUE", 0) == 0, "A/B, then MIX on B: " + shown(e));
	run(e, 3.5);
	check(shown(e) == "04. B", "the effect's number again, edited: " + shown(e));

	// a snapshot for the library
	e.takeSnapshot();
	Engine::Event snap = e.service();
	check(snap.kind == Engine::Event::kSnapshot && snap.data.size() > 100000, "a snapshot is taken");
	std::printf("      snapshot: %zu numbers in the list\n", encodeState(snap.data).size());

	// the library keeps it
	{
		const auto dir = std::filesystem::temp_directory_path() / "helix_test_library";
		std::filesystem::remove_all(dir);
		Library lib(dir);
		const int at = lib.save(snap.data, "");
		check(at >= 0 && lib.presets()[size_t(at)].category == "4 CENTRIFUGE" && lib.presets()[size_t(at)].name == "Centrifuge",
		      "SAVE files it under its effect");
		check(lib.read(size_t(at)) == snap.data, "and reads it back whole");
		check(std::filesystem::file_size(lib.presets()[size_t(at)].file) < 20000, "in a small file");
		std::printf("      %ju bytes\n", uintmax_t(std::filesystem::file_size(lib.presets()[size_t(at)].file)));
		check(lib.save(snap.data, "My Sweep") >= 0 && lib.presets().size() == 2, "a name of its own");
		check(lib.remove(0) && lib.presets().size() == 1, "DELETE moves one away");
		std::filesystem::remove_all(dir);
	}

	// the state for the Live set comes by itself after the edits
	run(e, 0.1);
	Engine::Event st;
	for (int k = 0; k < 100 && st.kind != Engine::Event::kState; ++k) {
		run(e, 0.05);
		st = e.service();
	}
	check(st.kind == Engine::Event::kState, "the state for the Live set comes by itself");

	// a second unit from that state: the same sound, B, edited
	Engine f;
	f.setRom(rom);
	f.prepare(48000);
	f.boot(st.data);
	f.waitForBoot();
	run(f, 0.3);
	check(shown(f) == "04. B", "a set loads as it was saved: " + shown(f));
	f.setKnob(Board::kParameter, 0);
	f.setKnob(Board::kParameter, 1);
	run(f, 0.3);
	f.setKnob(Board::kParameter, 0);
	run(f, 0.3);
	check(shown(f).rfind("57", 0) == 0, "with the unstored edit: " + shown(f));

	// a snapshot into a unit with its own registers: the sound comes, the registers stay
	Engine g;
	g.setRom(rom);
	g.prepare(48000);
	g.boot({});
	g.waitForBoot();
	run(g, 0.5);
	g.setKnob(Board::kProgram, 10);
	run(g, 1.2);
	g.setKnob(Board::kParameter, 8);
	g.turnValue(-3);
	run(g, 0.6);
	const std::string stored = shown(g).substr(0, 2);
	g.press(Board::kStore);
	run(g, 3.0);
	check(shown(g) == "11 A REG", "register 11 stored: " + shown(g));
	check(g.loadSnapshot(snap.data), "the snapshot loads");
	run(g, 0.5);
	check(shown(g) == "04. B", "and plays effect 4 B as edited: " + shown(g));
	g.setKnob(Board::kParameter, 1);
	run(g, 0.3);
	g.setKnob(Board::kParameter, 0);
	run(g, 0.3);
	check(shown(g).rfind("57", 0) == 0, "MIX 57: " + shown(g));
	g.press(Board::kPresetReg);
	run(g, 0.8);
	g.setKnob(Board::kProgram, 10);
	run(g, 1.2);
	g.setKnob(Board::kParameter, 8);
	run(g, 0.4);
	check(shown(g).find("REG") != std::string::npos, "register mode: " + shown(g));
	if (shown(g).find(" B") != std::string::npos) {
		g.press(Board::kAB);
		run(g, 1.0);
	}
	g.setKnob(Board::kParameter, 7);
	run(g, 0.3);
	g.setKnob(Board::kParameter, 8);
	run(g, 0.3);
	check(shown(g).substr(0, 2) == stored, "register 11 kept its FEEDBACK 1 of " + stored + ": " + shown(g));

	// a factory preset, loaded again
	g.selectPreset(3);
	run(g, 2.5);
	check(shown(g).rfind("04 ", 0) == 0 && shown(g).find("REG") == std::string::npos, "factory preset 4, preset mode: " + shown(g));

	// BYPASS, and how long the unit takes to run
	g.press(Board::kFootBypass);
	run(g, 0.6);
	check(shown(g).rfind("bP", 0) == 0 || shown(g).rfind("?P", 0) == 0, "BYPASS: " + shown(g));
	g.press(Board::kFootBypass);
	run(g, 0.6);
	t0 = std::chrono::steady_clock::now();
	run(g, 5, 0.3);
	const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
	std::printf("      5 s of audio in %.2f s (%.1f %% of a core)\n", took, took / 5 * 100);
	check(shown(g).find("LVL") != std::string::npos, "LVL lights with a signal: " + shown(g));

	std::printf(fails ? "FAILED\n" : "all passed\n");
	return fails;
}
