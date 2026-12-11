/* animlist <HDNW.SPK> [parts]: lists every ANM with its name, part count and frame count (optionally only those with `parts` parts), to match animations to models. */
#include "../model.h"
#include "../spk.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
	if (argc < 2) {
		fprintf(stderr, "usage: animlist HDNW.SPK [parts]\n");
		return 2;
	}
	SpkArchive ar;
	char err[128];
	if (spkOpen(&ar, argv[1], err, sizeof(err))) {
		fprintf(stderr, "%s\n", err);
		return 1;
	}
	int want = argc > 2 ? atoi(argv[2]) : -1;
	for (size_t i = 0; i < ar.numEntries; i++) {
		const SpkEntry &e = ar.entries[i];
		if (e.type != 12)
			continue;
		uint8_t *d = spkRead(&ar, &e);
		AnmAnim a;
		if (d && anmParse(d, e.size, a) && (want < 0 || (int)a.numParts == want))
			printf("%u %s parts=%u frames=%u ms=%u\n", e.id, a.name.c_str(), a.numParts, a.numFrames, a.frameMs);
		free(d);
	}
	return 0;
}
