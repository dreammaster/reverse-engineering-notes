/* animspeed <HDNW.SPK> <modelId> <animId...>: frame time and estimated ground speed of animations. */
#include "../model.h"
#include "../spk.h"
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv) {
	if (argc < 4) {
		fprintf(stderr, "usage: animspeed HDNW.SPK modelId animId...\n");
		return 2;
	}
	SpkArchive a;
	char err[128];
	if (spkOpen(&a, argv[1], err, sizeof(err))) {
		fprintf(stderr, "%s\n", err);
		return 1;
	}
	const SpkEntry *me = spkFindId(&a, 13, atoi(argv[2]));
	MdlModel m;
	uint8_t *d = me ? spkRead(&a, me) : 0;
	if (!d || !mdlParse(d, me->size, m)) {
		fprintf(stderr, "model failed\n");
		return 1;
	}
	for (int i = 3; i < argc; i++) {
		const SpkEntry *e = spkFindId(&a, 12, atoi(argv[i]));
		AnmAnim an;
		uint8_t *ad = e ? spkRead(&a, e) : 0;
		if (!ad || !anmParse(ad, e->size, an)) {
			printf("%s: anim failed\n", argv[i]);
			continue;
		}
		printf("anim %s %-10s %2u frames x %3u ms = %.2f s, ground speed ~%.1f ft/s\n", argv[i], an.name.c_str(), an.numFrames, an.frameMs, an.numFrames * an.frameMs / 1000.0, anmGroundSpeed(m, an));
	}
	return 0;
}
