/*
 * SPK archive reader for Quest for Glory V (DATA\*.SPK).
 *
 * Reverse engineered from QfG5.exe sub_45C690 (see annotations/10_files.tsv).
 * Layout (little endian):
 *
 *   u32 magic        0xFFAACCEE
 *   u32 dataStart    0x90 = 16 + 16 * 8, i.e. end of the type table
 *   u32 numTypes     always 16
 *   u16 version      0x0200
 *   u16 numbered     1: records carry a numeric id, 0: records carry a name
 *   { u32 type; u32 chunkOffset; } * numTypes
 *
 * Each chunk (one per resource type) is
 *   u32 magic        0xFFEEFFEE
 *   u32 size         size of the chunk including this 16 byte header
 *   u32 numRecords
 *   u32 reserved     leftover pointer, ignored
 *   records          numbered: { u32 id; u32 offset; u32 size; }
 *                    named:    { char name[]\0; u32 offset; u32 size; }
 *
 * Offsets are absolute positions of the resource data in the same .SPK file.
 * A resource is addressed by (type, id) - the same id may exist in several
 * types.  The engine looks resources up by name (case-insensitive) when
 * 'numbered' is 0.
 */
#ifndef QFG5_SPK_H
#define QFG5_SPK_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define SPK_MAGIC        0xFFAACCEEu
#define SPK_CHUNK_MAGIC  0xFFEEFFEEu
#define SPK_MAX_TYPES    16

typedef struct SpkEntry {
	uint32_t type;     /* resource type (index into the type table) */
	uint32_t id;       /* numeric id (numbered archives) */
	char *name;        /* NUL terminated name (named archives), else NULL */
	uint32_t offset;   /* absolute file offset of the data */
	uint32_t size;     /* size of the data in bytes */
} SpkEntry;

typedef struct SpkArchive {
	FILE *fp;
	uint64_t fileSize;
	uint16_t version;
	uint16_t numbered;
	uint32_t numTypes;
	uint32_t typeOffsets[SPK_MAX_TYPES];
	uint32_t typeCounts[SPK_MAX_TYPES];
	SpkEntry *entries;
	size_t numEntries;
} SpkArchive;

/* Open an archive and read its index.  Returns 0 on success, else a negative
 * value and writes a message to 'err' (if not NULL). */
int spk_open(SpkArchive *ar, const char *path, char *err, size_t errSize);
void spk_close(SpkArchive *ar);

/* Lookup. Return NULL if not found. */
const SpkEntry *spk_find_id(const SpkArchive *ar, uint32_t type, uint32_t id);
const SpkEntry *spk_find_name(const SpkArchive *ar, const char *name);

/* Read a whole resource into a newly malloc'ed buffer (caller frees). */
uint8_t *spk_read(const SpkArchive *ar, const SpkEntry *e);

#endif
