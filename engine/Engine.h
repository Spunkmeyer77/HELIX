// HELIX's engine: Lemus's Lexicon Vortex (machines/vortex) driven as a person at its panel would,
// with no JUCE and no Max. The unit runs on the audio thread; boot, its ROM and its state for the
// Live set are handled here. Copyright (C) 2026 Transistor Labs. AGPL-3.0-or-later.
#pragma once

#include "StateCodec.h"

#include "vortex/core/unit.h"

#include <array>
#include <atomic>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace helix {

constexpr size_t kRomSize = 0x10000;
extern const char *const kRomName; // vortex_u5_v1.1.bin

// The 27C512 with firmware 1.1, by its content whatever its name.
bool isRom(const Bytes &data);

// The ROM, shared by every instance and kept in the user's own application data folder.
class RomStore {
public:
	explicit RomStore(std::filesystem::path folder) : m_folder(std::move(folder)) {}
	static std::filesystem::path defaultFolder();
	Bytes load() const;
	bool import(const std::filesystem::path &file) const; // copies it in when it is the ROM

private:
	std::filesystem::path m_folder;
};

// The effects and the PARAMETER knob's positions, as the panel names them.
extern const char *const kEffectNames[16];
extern const char *const kParameterNames[16];

// What the panel shows: the two digits (bits 0-6 the segments a-g, bit 7 the dot), the lamps
// (bit n: vortex::Board::Lamp n lit) and the knobs.
struct Display {
	std::array<uint8_t, 2> digits{};
	uint8_t lamps = 0;
	int program = 0, parameter = 0; // 0-15
	bool operator==(const Display &o) const { return digits == o.digits && lamps == o.lamps && program == o.program && parameter == o.parameter; }
	bool operator!=(const Display &o) const { return !(*this == o); }
};

// The panel's buttons, as vortex::Board::Switch numbers them.
using Switch = vortex::Board::Switch;

class Engine {
public:
	enum State { kNoRom, kBooting, kReady };

	Engine() = default;
	~Engine();

	// ---- main thread ----
	void setRom(Bytes rom) { m_rom = std::move(rom); }
	bool hasRom() const { return !m_rom.empty(); }
	// Starts the unit on a worker thread: from a state (the Live set's, or a library preset's), or
	// a new unit as it left the factory (its registers the 16 presets) when that is empty.
	void boot(Bytes state);
	void waitForBoot();
	State state() const { return m_rom.empty() ? kNoRom : m_ready.load(std::memory_order_acquire) ? kReady : kBooting; }
	void prepare(double rate);
	Display display() const;

	// After an edit and a moment without one, the state for the Live set comes by itself; a
	// snapshot (for the library) when asked for. service() moves them on and is called often.
	struct Event {
		enum Kind { kNone, kState, kSnapshot } kind = kNone;
		Bytes data;
	};
	void takeSnapshot() { m_wantSnapshot = true; }
	// A library preset: the sound as it was saved, the unit's registers as they are now. False if
	// the snapshot isn't one.
	bool loadSnapshot(const Bytes &state);
	Event service();

	// ---- any thread ----
	void press(Switch s);                  // down for a moment
	void setKnob(int knob, int detent);    // vortex::Board::Knob, 0-15
	void turnValue(int detents);
	void selectPreset(int n);              // a factory preset 0-15, in preset mode, loaded again
	void setInput(double v) { m_input = v; }  // 0-10
	void setPedal(bool plugged, double v); // 0-10, heel to toe

	// ---- audio thread ----
	void process(const double *inL, const double *inR, double *outL, double *outR, int n);

private:
	enum Kind { kPress, kKnob, kWait, kToPreset };
	struct Step {
		Kind kind;
		int a, b;
	};
	void stopBoot();
	void queue(std::initializer_list<Step> steps);
	void takeSteps();
	void stepPanel(double seconds);
	void publish();
	Bytes copyState(); // the unit without its delay memory (audio, not settings)

	Bytes m_rom;
	std::unique_ptr<vortex::Unit> m_unit;
	std::thread m_boot;
	std::atomic<bool> m_ready{false}, m_cancel{false};
	std::atomic<double> m_rate{48000}, m_input{3.0}, m_pedal{0};
	std::atomic<bool> m_plugged{false};
	std::atomic<int> m_knobWant[2] = {{0}, {0}};

	std::mutex m_stepsLock;
	std::deque<Step> m_steps, m_run;  // queued; being run on the audio thread
	double m_stepTime = 0;
	bool m_down = false;
	int m_turn = 0;
	double m_sinceDetent = 1;

	std::mutex m_audio; // the unit, between the audio thread and the rest
	std::atomic<bool> m_edited{false}, m_wantSnapshot{false};
	std::atomic<double> m_sinceEdit{0};
	double m_lastInput = -1, m_lastPedal = -1;
	bool m_lastPlugged = false;
	std::vector<float> m_fIn[2], m_fOut[2];
	uint8_t m_lamps = 0; // as last read, for the audio thread

	mutable std::mutex m_displayLock;
	Display m_display;
};

} // namespace helix
