/* modelcheck: parse every MDL (type 13) and ANM (type 12) of HDNW.SPK with the C++ readers and print totals. */
#include "../model.h"
#include "../spk.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
	if (argc < 2) {
		fprintf(stderr, "usage: modelcheck HDNW.SPK\n");
		return 2;
	}
	SpkArchive ar;
	char err[128];
	if (spkOpen(&ar, argv[1], err, sizeof(err))) {
		fprintf(stderr, "%s\n", err);
		return 1;
	}
	size_t mOk = 0, mBad = 0, parts = 0, faces = 0, texs = 0, aOk = 0, aBad = 0, frames = 0;
	for (size_t i = 0; i < ar.numEntries; i++) {
		const SpkEntry *e = &ar.entries[i];
		if (e->type != 12 && e->type != 13)
			continue;
		uint8_t *d = spkRead(&ar, e);
		if (e->type == 13) {
			MdlModel m;
			if (mdlParse(d, e->size, m)) {
				mOk++;
				parts += m.parts.size();
				for (size_t p = 0; p < m.parts.size(); p++) {
					faces += m.parts[p].faces.size();
					texs += m.parts[p].textures.size();
				}
			} else {
				mBad++;
			}
		} else {
			AnmAnim a;
			if (anmParse(d, e->size, a)) {
				aOk++;
				frames += a.numFrames;
			} else
				aBad++;
		}
		free(d);
	}
	printf("MDL ok %zu (rejected %zu), parts %zu, faces %zu, textures %zu\nANM ok %zu (rejected %zu), frames %zu\n", mOk, mBad, parts, faces, texs, aOk, aBad, frames);
	spkClose(&ar);
	return 0;
}
