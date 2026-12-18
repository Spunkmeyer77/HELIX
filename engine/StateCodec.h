// The unit's 64 KB state (the unit without its delay memory) as a short list of integers, for a pattr in the Live set.
// LZSS over the bytes, then three bytes to an integer (24 bits: exact even if a host passes the
// numbers through 32-bit floats). List: magic, version, compressed size, checksum, size, data...
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace helix {

using Bytes = std::vector<uint8_t>;
constexpr long kStateMagic = 0x484c58; // "HLX"
constexpr long kStateVersion = 1;

inline long checksum24(const Bytes &b)
{
	uint32_t h = 2166136261u;
	for (uint8_t v : b)
		h = (h ^ v) * 16777619u;
	return long((h ^ (h >> 24)) & 0xffffff);
}

// Groups of eight items under a flag byte: bit set = a match (offset 1-65535 as two bytes, length
// 4-259 as one), clear = a literal.
inline Bytes lzPack(const Bytes &in)
{
	Bytes out;
	std::vector<int> head(1 << 14, -1), prev(in.size(), -1);
	const size_t n = in.size();
	auto hash = [&](size_t i) {
		const uint32_t v = uint32_t(in[i]) | uint32_t(in[i + 1]) << 8 | uint32_t(in[i + 2]) << 16 | uint32_t(in[i + 3]) << 24;
		return size_t((v * 2654435761u) >> 18);
	};
	auto enter = [&](size_t i) {
		if (i + 4 <= n) {
			const size_t h = hash(i);
			prev[i] = head[h];
			head[h] = int(i);
		}
	};
	size_t i = 0, flagAt = 0;
	int item = 8;
	while (i < n) {
		if (item == 8) {
			flagAt = out.size();
			out.push_back(0);
			item = 0;
		}
		size_t best = 0, from = 0;
		if (i + 4 <= n) {
			int tries = 64;
			for (int c = head[hash(i)]; c >= 0 && i - size_t(c) <= 65535 && tries-- > 0; c = prev[size_t(c)]) {
				size_t len = 0;
				while (len < 259 && i + len < n && in[size_t(c) + len] == in[i + len])
					++len;
				if (len > best) {
					best = len;
					from = i - size_t(c);
				}
			}
		}
		if (best >= 4) {
			out[flagAt] = uint8_t(out[flagAt] | (1 << item));
			out.push_back(uint8_t(from & 255));
			out.push_back(uint8_t(from >> 8));
			out.push_back(uint8_t(best - 4));
			for (size_t k = 0; k < best; ++k)
				enter(i + k);
			i += best;
		} else {
			out.push_back(in[i]);
			enter(i);
			++i;
		}
		++item;
	}
	return out;
}

inline bool lzUnpack(const Bytes &in, size_t size, Bytes &out)
{
	out.clear();
	out.reserve(size);
	size_t i = 0;
	while (i < in.size() && out.size() < size) {
		const uint8_t flags = in[i++];
		for (int item = 0; item < 8 && out.size() < size; ++item) {
			if ((flags >> item) & 1) {
				if (i + 3 > in.size())
					return false;
				const size_t from = size_t(in[i]) | size_t(in[i + 1]) << 8, len = size_t(in[i + 2]) + 4;
				i += 3;
				if (from == 0 || from > out.size() || out.size() + len > size)
					return false;
				for (size_t k = 0; k < len; ++k)
					out.push_back(out[out.size() - from]);
			} else {
				if (i >= in.size())
					return false;
				out.push_back(in[i++]);
			}
		}
	}
	return out.size() == size;
}

inline std::vector<long> encodeState(const Bytes &ram)
{
	const Bytes z = lzPack(ram);
	std::vector<long> v = {kStateMagic, kStateVersion, long(z.size()), checksum24(ram), long(ram.size())};
	for (size_t i = 0; i < z.size(); i += 3)
		v.push_back(long(z[i]) | (i + 1 < z.size() ? long(z[i + 1]) << 8 : 0) | (i + 2 < z.size() ? long(z[i + 2]) << 16 : 0));
	return v;
}

inline bool decodeState(const std::vector<long> &v, Bytes &ram)
{
	if (v.size() < 5 || v[0] != kStateMagic || v[1] != kStateVersion || v[2] < 0 || v[4] < 0 || v[4] > 0x40000)
		return false;
	const size_t zn = size_t(v[2]);
	if (v.size() - 5 != (zn + 2) / 3)
		return false;
	Bytes z(zn);
	for (size_t i = 0; i < zn; ++i)
		z[i] = uint8_t((v[5 + i / 3] >> (8 * (i % 3))) & 255);
	return lzUnpack(z, size_t(v[4]), ram) && checksum24(ram) == v[3];
}

} // namespace helix
