/* wavdump <SPK> <type 10|11> <id|name> <out.wav>: decodes a sound resource (PCM or MS-ADPCM) to a 16-bit PCM WAVE file and prints its length and peak level. */
#include "../spk.h"
#include "../audio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc, char **argv) {
	if (argc < 5) {
		fprintf(stderr, "usage: wavdump file.spk type id|name out.wav\n");
		return 2;
	}
	SpkArchive ar;
	char err[128];
	if (spkOpen(&ar, argv[1], err, sizeof(err))) {
		fprintf(stderr, "%s\n", err);
		return 1;
	}
	int type = atoi(argv[2]);
	const SpkEntry *e = 0;
	if (argv[3][0] >= '0' && argv[3][0] <= '9' && !strchr(argv[3], '.')) {
		for (size_t i = 0; i < ar.numEntries; i++)
			if (ar.entries[i].type == type && ar.entries[i].id == (uint32_t)atoi(argv[3]))
				e = &ar.entries[i];
	} else {
		e = spkFindName(&ar, argv[3]);
		if (e && e->type != type)
			e = 0;
	}
	if (!e) {
		fprintf(stderr, "not found\n");
		return 1;
	}
	uint8_t *d = spkRead(&ar, e);
	PcmAudio a;
	if (!d || !wavDecode(d, e->size, &a)) {
		fprintf(stderr, "cannot decode\n");
		return 1;
	}
	int peak = 0;
	for (size_t i = 0; i < a.samples.size(); i++)
		peak = abs(a.samples[i]) > peak ? abs(a.samples[i]) : peak;
	printf("%d Hz, %d ch, %zu samples, %u ms, peak %d\n", a.rate, a.channels, a.samples.size(), a.durationMs(), peak);
	return wavWrite(argv[4], a) ? 0 : 1;
}
