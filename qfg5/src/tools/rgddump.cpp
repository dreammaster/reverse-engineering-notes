/* rgddump <CDN.SPK> [rgdId]: parse every RGD (or one) and print its entry points. */
#include "../spk.h"
#include "../rgd.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
int main(int argc, char **argv) {
	if (argc < 2) {
		fprintf(stderr, "usage: rgddump CDN.SPK [id]\n");
		return 2;
	}
	SpkArchive a;
	char err[128];
	if (spkOpen(&a, argv[1], err, sizeof(err))) {
		fprintf(stderr, "%s\n", err);
		return 1;
	}
	int bad = 0, total = 0;
	for (size_t i = 0; i < a.numEntries; i++) {
		if (a.entries[i].type != 6)
			continue;
		uint32_t id = a.entries[i].id;
		if (argc > 2 && id != (uint32_t)atoi(argv[2]))
			continue;
		size_t sz = a.entries[i].size;
		uint8_t *d = spkRead(&a, &a.entries[i]);
		RgdFile r;
		total++;
		if (!d || !rgdParse(d, sz, r)) {
			printf("%u: PARSE FAILED\n", id);
			bad++;
			free(d);
			continue;
		}
		int inside = 0;
		for (size_t k = 0; k < r.entries.size(); k++) {
			int f = rgdFindRegion(r, r.entries[k].pos[0], r.entries[k].pos[1]);
			inside += f == (int)r.entries[k].region || (f >= 0 && fabs(r.regions[f].floorAt(r.entries[k].pos[0], r.entries[k].pos[1]) - r.entries[k].pos[2]) < 0.01);
		}
		printf("%u: entries inside their region (or a region at that spot): %d/%zu; regions %u positions %zu entries %zu\n", id, inside, r.entries.size(), r.numRegions, r.positions.size() / 3, r.entries.size());
		if (argc > 2)
			for (size_t k = 0; k < r.entries.size(); k++)
				printf("  %3zu orient %7.3f region %4u pos (%.2f, %.2f, %.2f)\n", k, r.entries[k].orientation, r.entries[k].region, r.entries[k].pos[0], r.entries[k].pos[1], r.entries[k].pos[2]);
		free(d);
	}
	printf("%d RGD, %d failed\n", total, bad);
	return bad != 0;
}
