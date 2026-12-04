/* spkdump: list / validate / extract Quest for Glory V .SPK archives. */
#include "../spk.h"
#include <stdlib.h>
#include <string.h>

static int cmp_off(const void *a, const void *b) {
	const SpkEntry *x = *(const SpkEntry *const *)a, *y = *(const SpkEntry *const *)b;
	return x->offset < y->offset ? -1 : x->offset > y->offset;
}

static int cmd_check(const SpkArchive *ar) {
	size_t i, bad = 0, overlap = 0;
	const SpkEntry **sorted = (const SpkEntry **)malloc(ar->numEntries * sizeof(*sorted));
	uint64_t total = 0;
	uint32_t t;

	for (i = 0; i < ar->numEntries; i++) {
		const SpkEntry *e = &ar->entries[i];
		sorted[i] = e;
		total += e->size;
		if ((uint64_t)e->offset + e->size > ar->fileSize) {
			bad++;
			printf("out of bounds: type %u id %u '%s' off %u size %u\n", e->type, e->id, e->name ? e->name : "", e->offset, e->size);
		}
	}
	qsort(sorted, ar->numEntries, sizeof(*sorted), cmp_off);
	for (i = 1; i < ar->numEntries; i++)
		if ((uint64_t)sorted[i - 1]->offset + sorted[i - 1]->size > sorted[i]->offset)
			overlap++;
	printf("version %04x, %s records, %zu entries, %llu data bytes of %llu\n", ar->version,
		ar->numbered ? "numbered" : "named", ar->numEntries, (unsigned long long)total, (unsigned long long)ar->fileSize);
	for (t = 0; t < ar->numTypes; t++)
		if (ar->typeCounts[t])
			printf("  type %2u: %u records\n", t, ar->typeCounts[t]);
	printf("out of bounds: %zu, overlapping: %zu\n", bad, overlap);
	free(sorted);
	return bad || overlap ? 1 : 0;
}

static int cmd_extract(const SpkArchive *ar, const char *a, const char *b, const char *outName) {
	const SpkEntry *e = ar->numbered ? spk_find_id(ar, (uint32_t)atoi(a), (uint32_t)atoi(b)) : spk_find_name(ar, b);
	uint8_t *buf = e ? spk_read(ar, e) : NULL;
	FILE *out;
	int rc = 0;

	if (!buf) {
		fprintf(stderr, "resource not found\n");
		return 1;
	}
	out = fopen(outName, "wb");
	if (!out || fwrite(buf, 1, e->size, out) != e->size) {
		fprintf(stderr, "write failed\n");
		rc = 1;
	}
	if (out)
		fclose(out);
	free(buf);
	return rc;
}

int main(int argc, char **argv) {
	SpkArchive ar;
	char err[128];
	int rc = 0;

	if (argc < 3) {
		fprintf(stderr, "usage: spkdump list|check <file.spk>\n"
		                "       spkdump extract <file.spk> <type> <id|name> <out>\n");
		return 2;
	}
	if (spk_open(&ar, argv[2], err, sizeof(err)) < 0) {
		fprintf(stderr, "%s: %s\n", argv[2], err);
		return 1;
	}
	if (!strcmp(argv[1], "list")) {
		size_t i;
		for (i = 0; i < ar.numEntries; i++) {
			const SpkEntry *e = &ar.entries[i];
			if (ar.numbered)
				printf("%2u %8u %10u %8u\n", e->type, e->id, e->offset, e->size);
			else
				printf("%2u %-24s %10u %8u\n", e->type, e->name, e->offset, e->size);
		}
	} else if (!strcmp(argv[1], "check")) {
		rc = cmd_check(&ar);
	} else if (!strcmp(argv[1], "extract") && argc == 6) {
		rc = cmd_extract(&ar, argv[3], argv[4], argv[5]);
	} else {
		fprintf(stderr, "bad command\n");
		rc = 2;
	}
	spk_close(&ar);
	return rc;
}
