// syncdump <CDA.SPK> [name]: validate every lip-sync track (type 9), or print one
#include "../lipsync.h"
#include "../spk.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
	if (argc < 2) {
		fprintf(stderr, "usage: syncdump <CDA.SPK> [name]\n");
		return 2;
	}
	SpkArchive ar;
	char err[256];
	if (spkOpen(&ar, argv[1], err, sizeof err) < 0) {
		fprintf(stderr, "%s\n", err);
		return 1;
	}
	int ok = 0, bad = 0;
	for (size_t i = 0; i < ar.numEntries; i++) {
		const SpkEntry *e = &ar.entries[i];
		if (e->type != 9 || !e->name)
			continue;
		if (argc > 2 && _stricmp(e->name, argv[2]))
			continue;
		uint8_t *buf = spkRead(&ar, e);
		if (!buf)
			continue;
		LipSync ls;
		std::string msg;
		if (!lipSyncParse(buf, e->size, &ls, &msg)) {
			printf("%s: BAD (%s)\n", e->name, msg.c_str());
			bad++;
		} else {
			ok++;
			if (argc > 2)
				for (size_t k = 0; k < ls.visemes.size(); k++)
					printf("viseme t=%u v=%u\tphoneme %s t=%u\n", ls.visemes[k].time, ls.visemes[k].viseme, ls.phonemes[k].name, ls.phonemes[k].time);
		}
		free(buf);
	}
	printf("%d tracks ok, %d bad\n", ok, bad);
	spkClose(&ar);
	return bad ? 1 : 0;
}
