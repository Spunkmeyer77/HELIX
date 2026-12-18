#include "Library.h"
#include "Engine.h"

#include <cstring>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>

namespace fs = std::filesystem;

namespace helix {

namespace {
std::string utf8(const fs::path &p)
{
	const auto s = p.u8string();
	return std::string(s.begin(), s.end());
}

Bytes readAll(const fs::path &p)
{
	std::error_code ec;
	const auto size = fs::file_size(p, ec);
	if (ec || size > (1u << 20))
		return {};
	std::ifstream f(p, std::ios::binary);
	return Bytes((std::istreambuf_iterator<char>(f)), {});
}

constexpr char kMagic[4] = {'H', 'L', 'X', '1'};

void put32(Bytes &b, uint32_t v)
{
	for (int i = 0; i < 4; ++i)
		b.push_back(uint8_t(v >> (8 * i)));
}
uint32_t get32(const Bytes &b, size_t at)
{
	uint32_t v = 0;
	for (int i = 0; i < 4; ++i)
		v |= uint32_t(b[at + size_t(i)]) << (8 * i);
	return v;
}

// A file name both macOS and Windows take.
std::string safeName(std::string s)
{
	for (char &c : s)
		if (static_cast<unsigned char>(c) < 32 || std::string("/\\:*?\"<>|").find(c) != std::string::npos)
			c = '-';
	while (!s.empty() && (s.back() == ' ' || s.back() == '.'))
		s.pop_back();
	while (!s.empty() && (s.front() == ' ' || s.front() == '.'))
		s.erase(s.begin());
	if (s.size() > 60) {
		s.resize(60);
		while (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xc0) == 0x80)
			s.pop_back();
		if (!s.empty() && (static_cast<unsigned char>(s.back()) & 0x80))
			s.pop_back();
	}
	std::string up = s;
	std::transform(up.begin(), up.end(), up.begin(), [](unsigned char c) { return char(std::toupper(c)); });
	for (const char *r : {"CON", "PRN", "AUX", "NUL"})
		if (up == r)
			s += "-";
	return s.empty() ? "Untitled" : s;
}

fs::path freePlace(const fs::path &dir, const std::string &name)
{
	std::error_code ec;
	fs::path p = dir / fs::u8path(name + ".hlx");
	for (int n = 2; fs::exists(p, ec); ++n)
		p = dir / fs::u8path(name + " " + std::to_string(n) + ".hlx");
	return p;
}

std::string lower(std::string s)
{
	std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
	return s;
}
} // namespace

// "HLX1", the snapshot's size and checksum, then the snapshot packed.
Bytes packPreset(const Bytes &snapshot)
{
	Bytes f(kMagic, kMagic + 4);
	put32(f, uint32_t(snapshot.size()));
	put32(f, uint32_t(checksum24(snapshot)));
	const Bytes z = lzPack(snapshot);
	f.insert(f.end(), z.begin(), z.end());
	return f;
}

Bytes unpackPreset(const Bytes &f)
{
	if (f.size() < 12 || std::memcmp(f.data(), kMagic, 4) != 0)
		return {};
	const size_t size = get32(f, 4);
	Bytes s;
	if (size > 0x40000 || !lzUnpack(Bytes(f.begin() + 12, f.end()), size, s) || long(get32(f, 8)) != checksum24(s))
		return {};
	return s;
}

// The board's state ends with its three knobs (PRESET, PARAMETER, VALUE) as ints.
int presetEffect(const Bytes &s)
{
	if (s.size() < 12)
		return 0;
	int32_t v = 0;
	std::memcpy(&v, s.data() + s.size() - 12, 4);
	return v & 15;
}

void Library::scan()
{
	m_presets.clear();
	m_favourites.clear();
	{
		std::ifstream f(m_root / "favourites.txt");
		for (std::string line; std::getline(f, line);)
			if (!line.empty())
				m_favourites.insert(line);
	}
	std::error_code ec;
	auto add = [&](const fs::path &p, const std::string &category) {
		if (lower(utf8(p.extension())) != ".hlx" || utf8(p.filename())[0] == '.')
			return;
		Preset x;
		x.name = utf8(p.stem());
		x.category = category;
		x.file = p;
		x.favourite = m_favourites.count(category + "/" + x.name) > 0;
		m_presets.push_back(std::move(x));
	};
	for (fs::directory_iterator it(folder(), ec), end; !ec && it != end; it.increment(ec)) {
		std::error_code e2;
		if (it->is_directory(e2)) {
			for (fs::directory_iterator in(it->path(), e2); !e2 && in != end; in.increment(e2))
				add(in->path(), utf8(it->path().filename()));
		} else
			add(it->path(), "Other");
	}
	std::sort(m_presets.begin(), m_presets.end(), [](const Preset &a, const Preset &b) {
		const std::string x = lower(a.name), y = lower(b.name);
		return x != y ? x < y : a.category < b.category;
	});
}

Bytes Library::read(size_t i) const
{
	return i < m_presets.size() ? unpackPreset(readAll(m_presets[i].file)) : Bytes();
}

int Library::save(const Bytes &snapshot, const std::string &name)
{
	if (snapshot.size() < 12)
		return -1;
	const int effect = presetEffect(snapshot);
	std::string category = std::to_string(effect + 1) + " " + kEffectNames[effect];
	std::error_code ec;
	const fs::path dir = folder() / fs::u8path(category);
	fs::create_directories(dir, ec);
	std::string base = name;
	if (base.empty()) {
		base = kEffectNames[effect];
		for (size_t k = 1; k < base.size(); ++k) // "Deja Vu"
			if (base[k - 1] != ' ')
				base[k] = char(std::tolower(static_cast<unsigned char>(base[k])));
	}
	const fs::path p = freePlace(dir, safeName(base));
	const Bytes m = packPreset(snapshot);
	{
		std::ofstream f(p, std::ios::binary);
		if (!f.write(reinterpret_cast<const char *>(m.data()), std::streamsize(m.size())))
			return -1;
	}
	scan();
	for (size_t i = 0; i < m_presets.size(); ++i)
		if (m_presets[i].file == p)
			return int(i);
	return -1;
}

int Library::importFile(const fs::path &file)
{
	const Bytes s = unpackPreset(readAll(file));
	return !s.empty() && save(s, utf8(file.stem())) >= 0 ? 1 : 0;
}

bool Library::remove(size_t i)
{
	if (i >= m_presets.size())
		return false;
	std::error_code ec;
	const fs::path dir = m_root / "Deleted Presets";
	fs::create_directories(dir, ec);
	fs::rename(m_presets[i].file, freePlace(dir, m_presets[i].name), ec);
	if (ec)
		return false;
	if (m_presets[i].favourite)
		toggleFavourite(i);
	scan();
	return true;
}

void Library::toggle(const std::string &key)
{
	if (!m_favourites.erase(key))
		m_favourites.insert(key);
	std::error_code ec;
	fs::create_directories(m_root, ec);
	std::ofstream f(m_root / "favourites.txt", std::ios::trunc);
	for (const auto &k : m_favourites)
		f << k << "\n";
}

void Library::toggleFavourite(size_t i)
{
	if (i >= m_presets.size())
		return;
	toggle(m_presets[i].category + "/" + m_presets[i].name);
	m_presets[i].favourite = !m_presets[i].favourite;
}

} // namespace helix
