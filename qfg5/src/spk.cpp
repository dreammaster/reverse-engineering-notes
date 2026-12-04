#include "spk.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#ifdef _WIN32
#define seek64 _fseeki64
#define tell64 _ftelli64
#else
#define seek64 fseeko
#define tell64 ftello
#endif

static uint32_t rd32(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }

static int fail(char *err, size_t n, const char *msg, unsigned a, unsigned b) {
	if (err && n)
		snprintf(err, n, "%s (%u, %u)", msg, a, b);
	return -1;
}

int spk_open(SpkArchive *ar, const char *path, char *err, size_t errSize) {
	uint8_t hdr[16];
	size_t cap = 0;
	uint32_t i, j;

	memset(ar, 0, sizeof(*ar));
	ar->fp = fopen(path, "rb");
	if (!ar->fp)
		return fail(err, errSize, "cannot open file", 0, 0);
	seek64(ar->fp, 0, SEEK_END);
	ar->fileSize = (uint64_t)tell64(ar->fp);
	seek64(ar->fp, 0, SEEK_SET);

	if (fread(hdr, 1, 16, ar->fp) != 16 || rd32(hdr) != SPK_MAGIC) {
		spk_close(ar);
		return fail(err, errSize, "bad SPK magic", 0, 0);
	}
	ar->numTypes = rd32(hdr + 8);
	ar->version = rd16(hdr + 12);
	ar->numbered = rd16(hdr + 14);
	if (ar->numTypes > SPK_MAX_TYPES) {
		spk_close(ar);
		return fail(err, errSize, "too many types", ar->numTypes, 0);
	}

	for (i = 0; i < ar->numTypes; i++) {
		uint8_t t[8];
		if (fread(t, 1, 8, ar->fp) != 8) {
			spk_close(ar);
			return fail(err, errSize, "truncated type table", i, 0);
		}
		if (rd32(t) != i) {
			spk_close(ar);
			return fail(err, errSize, "unexpected type index", rd32(t), i);
		}
		ar->typeOffsets[i] = rd32(t + 4);
	}

	for (i = 0; i < ar->numTypes; i++) {
		uint8_t ch[16], *body;
		uint32_t magic, size, count, pos = 0;

		seek64(ar->fp, ar->typeOffsets[i], SEEK_SET);
		if (fread(ch, 1, 16, ar->fp) != 16) {
			spk_close(ar);
			return fail(err, errSize, "truncated chunk header", i, 0);
		}
		magic = rd32(ch); size = rd32(ch + 4); count = rd32(ch + 8);
		if (magic != SPK_CHUNK_MAGIC || size < 16) {
			spk_close(ar);
			return fail(err, errSize, "bad chunk header", i, magic);
		}
		size -= 16;
		body = (uint8_t *)malloc(size ? size : 1);
		if (!body || fread(body, 1, size, ar->fp) != size) {
			free(body);
			spk_close(ar);
			return fail(err, errSize, "truncated chunk body", i, size);
		}
		ar->typeCounts[i] = count;

		for (j = 0; j < count; j++) {
			SpkEntry *e;
			if (ar->numEntries == cap) {
				size_t ncap = cap ? cap * 2 : 1024;
				SpkEntry *ne = (SpkEntry *)realloc(ar->entries, ncap * sizeof(SpkEntry));
				if (!ne) {
					free(body);
					spk_close(ar);
					return fail(err, errSize, "out of memory", 0, 0);
				}
				ar->entries = ne;
				cap = ncap;
			}
			e = &ar->entries[ar->numEntries];
			memset(e, 0, sizeof(*e));
			e->type = i;
			if (ar->numbered) {
				if (pos + 12 > size)
					goto overrun;
				e->id = rd32(body + pos);
				e->offset = rd32(body + pos + 4);
				e->size = rd32(body + pos + 8);
				pos += 12;
			} else {
				size_t len = 0;
				while (pos + len < size && body[pos + len])
					len++;
				if (pos + len + 9 > size)
					goto overrun;
				e->name = (char *)malloc(len + 1);
				if (!e->name) {
					free(body);
					spk_close(ar);
					return fail(err, errSize, "out of memory", 0, 0);
				}
				memcpy(e->name, body + pos, len);
				e->name[len] = 0;
				e->offset = rd32(body + pos + len + 1);
				e->size = rd32(body + pos + len + 5);
				pos += (uint32_t)len + 9;
			}
			ar->numEntries++;
			continue;
overrun:
			free(body);
			spk_close(ar);
			return fail(err, errSize, "record overruns chunk", i, j);
		}
		free(body);
	}
	return 0;
}

void spk_close(SpkArchive *ar) {
	size_t i;
	if (ar->entries)
		for (i = 0; i < ar->numEntries; i++)
			free(ar->entries[i].name);
	free(ar->entries);
	if (ar->fp)
		fclose(ar->fp);
	memset(ar, 0, sizeof(*ar));
}

const SpkEntry *spk_find_id(const SpkArchive *ar, uint32_t type, uint32_t id) {
	size_t i;
	for (i = 0; i < ar->numEntries; i++)
		if (ar->entries[i].type == type && ar->entries[i].id == id)
			return &ar->entries[i];
	return NULL;
}

static int stricmp_ascii(const char *a, const char *b) {
	for (; *a && *b; a++, b++) {
		int ca = tolower((unsigned char)*a), cb = tolower((unsigned char)*b);
		if (ca != cb)
			return ca - cb;
	}
	return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

const SpkEntry *spk_find_name(const SpkArchive *ar, const char *name) {
	size_t i;
	for (i = 0; i < ar->numEntries; i++)
		if (ar->entries[i].name && !stricmp_ascii(ar->entries[i].name, name))
			return &ar->entries[i];
	return NULL;
}

uint8_t *spk_read(const SpkArchive *ar, const SpkEntry *e) {
	uint8_t *buf = (uint8_t *)malloc(e->size ? e->size : 1);
	if (!buf)
		return NULL;
	seek64(ar->fp, e->offset, SEEK_SET);
	if (fread(buf, 1, e->size, ar->fp) != e->size) {
		free(buf);
		return NULL;
	}
	return buf;
}
