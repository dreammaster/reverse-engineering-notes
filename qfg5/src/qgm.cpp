#include "qgm.h"
#include <string.h>

static uint16_t rd16(const uint8_t *p) {
	return (uint16_t)(p[0] | (p[1] << 8));
}
static uint32_t rd32(const uint8_t *p) {
	return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24);
}

void qgmDecodeText(uint8_t *p, size_t len) {
	size_t n = len / 4;
	for (size_t i = 0; i < n; i++) {
		uint32_t x = rd32(p + 4 * i) ^ 0x0F1ACC1Du;
		x = (x >> 15) | (x << 17);
		p[4 * i] = (uint8_t)x;
		p[4 * i + 1] = (uint8_t)(x >> 8);
		p[4 * i + 2] = (uint8_t)(x >> 16);
		p[4 * i + 3] = (uint8_t)(x >> 24);
	}
	for (size_t i = 4 * n; i < len; i++)
		p[i] = (uint8_t)~p[i];
}

static std::string cstr13(const uint8_t *p) {
	size_t n = 0;
	while (n < 13 && p[n])
		n++;
	return std::string((const char *)p, n);
}

bool qgmParse(const uint8_t *d, size_t size, QgmTree *out, std::string *err) {
	auto fail = [&](const char *m) {
		if (err)
			*err = m;
		return false;
	};
	if (size < 16)
		return fail("short file");
	if (rd32(d) != 0x51474D20u)
		return fail("bad magic");
	out->version = rd32(d + 4);
	if (out->version < 3)
		return fail("version < 3");
	uint32_t count = rd32(d + 8);
	out->unknown = rd16(d + 12);
	out->treeId = rd16(d + 14);
	out->nodes.clear();
	size_t p = 16;
	for (uint32_t i = 0; i < count; i++) {
		if (p + 32 > size)
			return fail("truncated record header");
		QgmNode n;
		n.noun = (int16_t)rd16(d + p);
		n.verb = (int16_t)rd16(d + p + 2);
		n.cond = (int16_t)rd16(d + p + 4);
		n.seq = (int16_t)rd16(d + p + 6);
		n.mode = rd16(d + p + 12);
		n.subCount = rd16(d + p + 14);
		uint16_t nameCount = rd16(d + p + 16);
		n.flags = rd16(d + p + 18);
		if (out->version == 3)
			n.flags &= 1;
		n.id = rd32(d + p + 20);
		uint32_t textLen = rd32(d + p + 24), hasName = rd32(d + p + 28);
		p += 32;
		if (hasName) {
			if (p + 13 > size)
				return fail("truncated name");
			n.name = cstr13(d + p);
			p += 13;
		}
		if (nameCount > 50 || p + (size_t)nameCount * 13 > size)
			return fail("bad name count");
		for (unsigned k = 0; k < nameCount; k++) {
			n.names.push_back(cstr13(d + p));
			p += 13;
		}
		if (textLen > size || p + textLen + 4 > size)
			return fail("truncated text");
		std::string t((const char *)d + p, textLen);
		if (n.flags & 4)
			qgmDecodeText((uint8_t *)&t[0], t.size());
		size_t z = t.find('\0');
		if (z != std::string::npos)
			t.resize(z);
		n.text = t;
		p += textLen + 4;
		out->nodes.push_back(n);
	}
	if (p != size)
		return fail("trailing data");
	return true;
}

static void b36(std::string &o, unsigned n, int width) {
	static const char dig[] = "0123456789abcdefghijklmnopqrstuvwxyz";
	std::string t(width, '0');
	for (int i = width - 1; i >= 0; i--) {
		t[i] = dig[n % 36];
		n /= 36;
	}
	o += t;
}

std::string qgmVoiceName(char prefix, int treeId, int noun, int verb, int cond, int seq) {
	std::string o(1, prefix);
	b36(o, treeId, 3);
	b36(o, noun, 2);
	b36(o, verb, 2);
	o += '.';
	b36(o, cond, 2);
	b36(o, seq, 1);
	return o;
}

const QgmNode *qgmFind(const QgmTree &t, int noun, int verb, int cond, int seq) {
	for (size_t i = 0; i < t.nodes.size(); i++) {
		const QgmNode &n = t.nodes[i];
		if (n.noun == noun && n.verb == verb && n.cond == cond && n.seq == seq)
			return &n;
	}
	return nullptr;
}
