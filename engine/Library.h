// The preset library: one .hlx file a preset (a snapshot of the unit, its delay memory left out),
// in a folder named after its effect, shared by every Live set. Copyright (C) 2026 Transistor Labs.
// AGPL-3.0-or-later.
#pragma once

#include "StateCodec.h"

#include <filesystem>
#include <set>
#include <string>
#include <vector>

namespace helix {

struct Preset {
	std::string name, category; // UTF-8
	std::filesystem::path file;
	bool favourite = false;
};

// A snapshot as a file, and back (empty if it isn't one).
Bytes packPreset(const Bytes &snapshot);
Bytes unpackPreset(const Bytes &file);
// The effect a snapshot plays, 0-15: where its PRESET knob stood.
int presetEffect(const Bytes &snapshot);

class Library {
public:
	explicit Library(std::filesystem::path root) : m_root(std::move(root)) {}
	std::filesystem::path folder() const { return m_root / "Presets"; }

	void scan(); // reads the folder again
	const std::vector<Preset> &presets() const { return m_presets; }
	Bytes read(size_t i) const; // the preset's snapshot, or empty

	// Saves under `name` (the effect's when empty) in its effect's folder; a name already taken gets
	// a number. Returns the preset's place, or -1.
	int save(const Bytes &snapshot, const std::string &name);
	int importFile(const std::filesystem::path &file); // a .hlx: 1, or 0
	bool remove(size_t i);                             // into the folder "Deleted Presets"
	void toggleFavourite(size_t i);

	bool factoryFavourite(int n) const { return m_favourites.count("factory/" + std::to_string(n)) > 0; }
	void toggleFactoryFavourite(int n) { toggle("factory/" + std::to_string(n)); }

private:
	void toggle(const std::string &key);
	std::filesystem::path m_root;
	std::vector<Preset> m_presets;
	std::set<std::string> m_favourites;
};

} // namespace helix
