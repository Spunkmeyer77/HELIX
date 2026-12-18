#include "Engine.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>

namespace fs = std::filesystem;

namespace helix {

const char *const kRomName = "vortex_u5_v1.1.bin";

const char *const kEffectNames[16] = {"REFLEXION", "ATMOSPHERE", "ORBITS", "CENTRIFUGE", "AEROSOL", "MOSAIC", "MAZE", "DUO",
                                      "DEJA VU", "CHOIR", "SHIMMER", "SWEEP", "SHADOW", "CYCLOID", "BLEEN", "FRACTAL"};
const char *const kParameterNames[16] = {"MIX", "OUTPUT", "MOD FX LVL", "ECHO FX LVL", "MORPH A/B", "ENVELOPE", "ECHO 1 DIV", "ECHO 2 DIV",
                                         "FEEDBACK 1", "FEEDBACK 2", "RATE 1", "DEPTH 1", "RESONANCE 1", "RATE 2", "DEPTH 2", "RESONANCE 2"};

namespace {
using vortex::Board;

// A button is down this long, then up this long before the next (the firmware scans them every few
// milliseconds); VALUE turns a detent this often: the firmware reads the knob about every 20 ms and misses closer ones.
constexpr double kHoldSeconds = 0.12, kGapSeconds = 0.25, kDetentSeconds = 0.026;
// How long the panel is looked at for one reading: whole scans of the multiplexed digits.
constexpr double kLookSeconds = 0.03, kAwakeSeconds = 5.0;

Bytes readFile(const fs::path &p)
{
	std::error_code ec;
	const auto size = fs::file_size(p, ec);
	if (ec || size == 0 || size > (1u << 20))
		return {};
	std::ifstream f(p, std::ios::binary);
	Bytes b(static_cast<size_t>(size));
	if (!f.read(reinterpret_cast<char *>(b.data()), std::streamsize(b.size())))
		return {};
	return b;
}
} // namespace

// ---- The ROM ------------------------------------------------------------------------------

bool isRom(const Bytes &d) { return d.size() == kRomSize && Board::checkRom(d); }

fs::path RomStore::defaultFolder()
{
#ifdef _WIN32
	wchar_t *v = nullptr;
	size_t n = 0;
	fs::path base;
	if (_wdupenv_s(&v, &n, L"APPDATA") == 0 && v != nullptr)
		base = v;
	std::free(v);
#else
	const char *home = std::getenv("HOME");
	fs::path base = home != nullptr ? fs::path(home) / "Library" / "Application Support" : fs::path();
#endif
	return base.empty() ? base : base / "Transistor Labs" / "HELIX";
}

Bytes RomStore::load() const
{
	if (m_folder.empty())
		return {};
	Bytes b = readFile(m_folder / kRomName);
	return isRom(b) ? b : Bytes();
}

bool RomStore::import(const fs::path &file) const
{
	const Bytes data = readFile(file);
	if (m_folder.empty() || !isRom(data))
		return false;
	std::error_code ec;
	fs::create_directories(m_folder, ec);
	const fs::path tmp = m_folder / (std::string(kRomName) + ".part");
	{
		std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
		if (!f.write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size())))
			return false;
	}
	fs::rename(tmp, m_folder / kRomName, ec);
	return !ec;
}

// ---- Boot ---------------------------------------------------------------------------------

Engine::~Engine() { stopBoot(); }

void Engine::stopBoot()
{
	m_cancel = true;
	if (m_boot.joinable())
		m_boot.join();
	m_cancel = false;
}

void Engine::waitForBoot()
{
	if (m_boot.joinable())
		m_boot.join();
}

void Engine::boot(Bytes state)
{
	stopBoot();
	{
		std::lock_guard<std::mutex> lock(m_audio);
		m_ready = false;
		m_unit.reset();
	}
	{
		std::lock_guard<std::mutex> lock(m_stepsLock);
		m_steps.clear();
	}
	if (m_rom.empty())
		return;
	m_boot = std::thread([this, state = std::move(state)] {
		auto u = std::make_unique<vortex::Unit>(m_rom);
		if (state.empty() || !u->loadState(state)) {
			// a new unit: its registers as the factory loaded them, then a power-on
			u->factoryInitialize();
			u->board().setKnob(Board::kProgram, m_knobWant[0]);
			u->board().setKnob(Board::kParameter, m_knobWant[1]);
			if (m_cancel)
				return;
			u->powerOn(1.0);
		}
		for (;;) {
			if (m_cancel)
				return;
			const double rate = m_rate.load();
			u->prepare(rate);
			std::lock_guard<std::mutex> lock(m_audio);
			if (rate == m_rate.load()) {
				m_unit = std::move(u);
				m_run.clear();
				m_down = false;
				m_turn = 0;
				m_lastInput = m_lastPedal = -1;
				m_ready.store(true, std::memory_order_release);
				return;
			}
		}
	});
}

void Engine::prepare(double rate)
{
	m_rate = rate;
	std::lock_guard<std::mutex> lock(m_audio);
	if (m_unit)
		m_unit->prepare(rate);
}

Display Engine::display() const
{
	std::lock_guard<std::mutex> lock(m_displayLock);
	return m_display;
}

// ---- State --------------------------------------------------------------------------------

Bytes Engine::copyState()
{
	Bytes s;
	{
		std::lock_guard<std::mutex> lock(m_audio);
		if (!m_unit)
			return {};
		m_unit->saveState(s);
	}
	// the board's state: a tag, a version, the processor's size and state, then the delay memory
	if (s.size() < 12)
		return {};
	uint32_t cpu = 0;
	std::memcpy(&cpu, s.data() + 8, 4);
	const size_t at = 12 + size_t(cpu), dram = vortex::kDramWords * 2;
	if (at + dram <= s.size())
		std::fill(s.begin() + long(at), s.begin() + long(at + dram), uint8_t(0));
	return s;
}

bool Engine::loadSnapshot(const Bytes &state)
{
	std::lock_guard<std::mutex> lock(m_audio);
	if (!m_unit || !m_ready)
		return false;
	auto &b = m_unit->board();
	const auto registers = b.eeprom();
	if (!m_unit->loadState(state))
		return false;
	b.setEeprom(registers);
	b.setPedal(m_plugged, m_pedal / 10);
	m_unit->prepare(m_rate);
	m_unit->wake();
	m_knobWant[0] = b.knob(Board::kProgram);
	m_knobWant[1] = b.knob(Board::kParameter);
	m_run.clear();
	m_down = false;
	m_turn = 0;
	m_edited = true;
	m_sinceEdit = 0;
	return true;
}

Engine::Event Engine::service()
{
	if (!m_ready.load(std::memory_order_acquire))
		return {};
	if (m_wantSnapshot.exchange(false)) {
		Event e{Event::kSnapshot, copyState()};
		if (!e.data.empty())
			return e;
	}
	if (m_edited.load() && m_sinceEdit.load() > 1.5) {
		m_edited = false;
		return {Event::kState, copyState()};
	}
	return {};
}

// ---- Panel input --------------------------------------------------------------------------

void Engine::queue(std::initializer_list<Step> steps)
{
	if (!m_ready.load(std::memory_order_acquire))
		return;
	std::lock_guard<std::mutex> lock(m_stepsLock);
	if (m_steps.size() < 512)
		m_steps.insert(m_steps.end(), steps);
}

void Engine::press(Switch s)
{
	if (int(s) >= 0 && int(s) < Board::kSwitchCount)
		queue({{kPress, int(s), 0}});
}

void Engine::setKnob(int knob, int detent)
{
	if (knob == Board::kProgram || knob == Board::kParameter) {
		m_knobWant[knob == Board::kProgram ? 0 : 1] = detent & 15;
		queue({{kKnob, knob, detent & 15}});
	}
}

void Engine::turnValue(int detents) { queue({{kKnob, Board::kValue, 1000 + std::clamp(detents, -64, 64)}}); }

void Engine::selectPreset(int n)
{
	n &= 15;
	m_knobWant[0] = n;
	// the knob away and back: the effect loads again even if it is the one showing
	queue({{kToPreset, 0, 0}, {kKnob, Board::kProgram, (n + 1) & 15}, {kWait, 800, 0}, {kKnob, Board::kProgram, n}});
}

void Engine::setPedal(bool plugged, double v)
{
	m_plugged = plugged;
	m_pedal = std::clamp(v, 0.0, 10.0);
}

// Audio thread.
void Engine::takeSteps()
{
	std::unique_lock<std::mutex> lock(m_stepsLock, std::try_to_lock);
	if (!lock.owns_lock() || m_steps.empty())
		return;
	m_run.insert(m_run.end(), m_steps.begin(), m_steps.end());
	m_steps.clear();
}

void Engine::stepPanel(double seconds)
{
	auto &b = m_unit->board();
	bool busy = m_down || m_turn != 0 || !m_run.empty();
	m_sinceDetent += seconds;
	if (m_turn != 0 && m_sinceDetent >= kDetentSeconds) {
		const int d = m_turn > 0 ? 1 : -1;
		b.setKnob(Board::kValue, b.knob(Board::kValue) + d);
		m_turn -= d;
		m_sinceDetent = 0;
	}
	m_stepTime += seconds;
	while (!m_run.empty()) {
		const Step s = m_run.front();
		if (s.kind == kPress) {
			if (!m_down) {
				b.setSwitch(Board::Switch(s.a), true);
				m_down = true;
				m_stepTime = 0;
				break;
			}
			if (m_stepTime < kHoldSeconds)
				break;
			if (b.switchClosed(Board::Switch(s.a))) {
				b.setSwitch(Board::Switch(s.a), false);
				m_stepTime = 0;
			}
			if (m_stepTime < kGapSeconds)
				break;
			m_down = false;
		} else if (s.kind == kKnob) {
			if (s.a == Board::kValue)
				m_turn += s.b - 1000;
			else
				b.setKnob(Board::Knob(s.a), s.b);
		} else if (s.kind == kWait) {
			if (!m_down) {
				m_down = true;
				m_stepTime = 0;
			}
			if (m_stepTime * 1000 < s.a)
				break;
			m_down = false;
		} else if (s.kind == kToPreset) {
			if ((m_lamps >> Board::kLampRegister) & 1) { // in register mode: REGISTER/PRESET first
				m_run.front() = {kPress, Board::kPresetReg, 0};
				continue;
			}
		}
		m_run.pop_front();
		m_stepTime = 0;
	}
	if (busy) {
		m_edited = true;
		m_sinceEdit = 0;
	}
	// The unit sleeps in silence once its panel is still; the firmware's own timers (VALUE's 3 s,
	// STORE's flashing) need it awake a while longer.
	if (m_sinceEdit.load() < kAwakeSeconds)
		m_unit->wake();
}

// The digits and lamps as the eye takes them over the last look.
void Engine::publish()
{
	auto &b = m_unit->board();
	if (double(b.framesSinceLit()) < kLookSeconds * vortex::kSampleRate)
		return;
	float seg[2][8], lamp[Board::kLampCount];
	b.takeLit(seg, lamp);
	Display d;
	for (int i = 0; i < 2; ++i)
		for (int k = 0; k < 8; ++k)
			if (seg[i][k] > 0.1f)
				d.digits[size_t(i)] |= uint8_t(1 << k);
	for (int k = 0; k < Board::kLampCount; ++k)
		if (lamp[k] > 0.1f)
			d.lamps |= uint8_t(1 << k);
	d.program = b.knob(Board::kProgram);
	d.parameter = b.knob(Board::kParameter);
	m_lamps = d.lamps;
	std::unique_lock<std::mutex> lock(m_displayLock, std::try_to_lock);
	if (lock.owns_lock())
		m_display = d;
}

// ---- Audio --------------------------------------------------------------------------------

void Engine::process(const double *inL, const double *inR, double *outL, double *outR, int n)
{
	std::unique_lock<std::mutex> lock(m_audio, std::try_to_lock);
	if (!lock.owns_lock() || !m_ready.load(std::memory_order_acquire) || !m_unit) {
		std::fill(outL, outL + n, 0.0);
		std::fill(outR, outR + n, 0.0);
		return;
	}
	auto &u = *m_unit;
	auto &b = u.board();
	takeSteps();
	const double input = m_input.load(), pedal = m_pedal.load();
	const bool plugged = m_plugged.load();
	if (input != m_lastInput) {
		u.inputPot = std::clamp(input / 10, 0.0, 1.0);
		m_lastInput = input;
	}
	if (pedal != m_lastPedal || plugged != m_lastPlugged) {
		b.setPedal(plugged, pedal / 10);
		m_lastPedal = pedal;
		m_lastPlugged = plugged;
		u.wake();
		m_edited = true;
		m_sinceEdit = 0;
	}
	const double rate = m_rate.load();
	const int chunk = std::max(1, int(0.004 * rate));
	for (auto *v : {&m_fIn[0], &m_fIn[1], &m_fOut[0], &m_fOut[1]})
		if (int(v->size()) < chunk)
			v->resize(size_t(chunk));
	for (int at = 0; at < n; at += chunk) {
		const int len = std::min(chunk, n - at);
		stepPanel(len / rate);
		m_sinceEdit = m_sinceEdit.load() + len / rate;
		// read both inputs before writing: Max may hand over the same buffers
		for (int i = 0; i < len; ++i) {
			const double l = inL[at + i], r = inR[at + i];
			m_fIn[0][size_t(i)] = std::isfinite(l) ? float(l) : 0.0f;
			m_fIn[1][size_t(i)] = std::isfinite(r) ? float(r) : 0.0f;
		}
		u.process(m_fIn[0].data(), m_fIn[1].data(), m_fOut[0].data(), m_fOut[1].data(), len);
		for (int i = 0; i < len; ++i) {
			outL[at + i] = double(m_fOut[0][size_t(i)]);
			outR[at + i] = double(m_fOut[1][size_t(i)]);
		}
		publish();
	}
}

} // namespace helix
