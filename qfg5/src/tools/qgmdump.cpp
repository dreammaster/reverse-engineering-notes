// qgmdump <file.QGM | CDN.SPK> [--text]: validate every message tree (and optionally print the decoded lines)
#include "../qgm.h"
#include "../spk.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int dumpTree(const char *label, const uint8_t *d, size_t n, bool text) {
	QgmTree t;
	std::string err;
	if (!qgmParse(d, n, &t, &err)) {
		printf("%s: BAD (%s)\n", label, err.c_str());
		return 1;
	}
	size_t chars = 0;
	for (size_t i = 0; i < t.nodes.size(); i++)
		chars += t.nodes[i].text.size();
	printf("%s: v%u tree %u, %zu nodes, %zu text bytes\n", label, t.version, t.treeId, t.nodes.size(), chars);
	if (text)
		for (size_t i = 0; i < t.nodes.size(); i++) {
			const QgmNode &x = t.nodes[i];
			printf("  %d/%d/%d/%d\t%s\tmode %u/%u\t%s\n", x.noun, x.verb, x.cond, x.seq,
			       qgmVoiceName('a', t.treeId, x.noun, x.verb, x.cond, x.seq).c_str(), x.mode, x.subCount, x.text.c_str());
		}
	return 0;
}

int main(int argc, char **argv) {
	if (argc < 2) {
		fprintf(stderr, "usage: qgmdump <file.QGM|CDN.SPK> [--text]\n");
		return 2;
	}
	bool text = argc > 2 && !strcmp(argv[2], "--text");
	size_t l = strlen(argv[1]);
	int bad = 0;
	if (l > 4 && !_stricmp(argv[1] + l - 4, ".spk")) {
		SpkArchive ar;
		char err[256];
		if (spkOpen(&ar, argv[1], err, sizeof err) < 0) {
			fprintf(stderr, "%s\n", err);
			return 1;
		}
		int n = 0;
		for (size_t i = 0; i < ar.numEntries; i++) {
			const SpkEntry *e = &ar.entries[i];
			if (e->type != 5)
				continue;
			uint8_t *buf = spkRead(&ar, e);
			if (!buf)
				continue;
			char lab[64];
			snprintf(lab, sizeof lab, "type5 id %u", e->id);
			bad += dumpTree(lab, buf, e->size, text);
			n++;
			free(buf);
		}
		printf("%d trees, %d bad\n", n, bad);
		spkClose(&ar);
	} else {
		FILE *f = fopen(argv[1], "rb");
		if (!f) {
			perror(argv[1]);
			return 1;
		}
		fseek(f, 0, SEEK_END);
		long n = ftell(f);
		fseek(f, 0, SEEK_SET);
		uint8_t *buf = (uint8_t *)malloc(n);
		if (fread(buf, 1, n, f) != (size_t)n) {
			fclose(f);
			return 1;
		}
		fclose(f);
		bad = dumpTree(argv[1], buf, n, text);
		free(buf);
	}
	return bad ? 1 : 0;
}
