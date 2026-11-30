/* gw_vocab: dumps VOCAB.DAT of an Early-engine game: "id<TAB>flags<TAB>canonicalId<TAB>logic<TAB>word".
 *
 *   gw_vocab VOCAB.DAT
 */
#include <cstdio>

#include "early/vocab.h"

int main(int argc, char **argv) {
	if (argc < 2) {
		fprintf(stderr, "usage: gw_vocab <VOCAB.DAT>\n");
		return 2;
	}
	Common::Bytes data;
	FILE *f = fopen(argv[1], "rb");
	if (!f) {
		fprintf(stderr, "cannot read %s\n", argv[1]);
		return 1;
	}
	byte buf[65536];
	size_t n;
	while ((n = fread(buf, 1, sizeof buf, f)) > 0)
		data.insert(data.end(), buf, buf + n);
	fclose(f);
	Early::VocabFile vf;
	if (!vf.load(data)) {
		fprintf(stderr, "cannot parse %s\n", argv[1]);
		return 1;
	}
	for (size_t i = 0; i < vf.size(); i++) {
		const Early::VocabEntry &e = vf.entry(i);
		printf("%u\t%u\t%u\t%u\t%s\n", (unsigned)i, e.flags, e.altVocabId, e.logicNum, e.text.c_str());
	}
	return 0;
}
