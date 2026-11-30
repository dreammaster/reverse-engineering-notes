/* gw_savedump: checks a Gateway savegame against the layout tables (parse + serialize must reproduce the file) and prints the named globals.
 *
 *   gw_savedump GATE001.SAV [-all]       (-all also lists the per-entity records)
 */
#include <cstdio>
#include <cstring>

#include "gateway/savegame.h"

static bool readAll(const char *path, Common::Bytes &out) {
	FILE *f = fopen(path, "rb");
	if (!f)
		return false;
	byte buf[65536];
	size_t n;
	while ((n = fread(buf, 1, sizeof buf, f)) > 0)
		out.insert(out.end(), buf, buf + n);
	fclose(f);
	return true;
}

int main(int argc, char **argv) {
	if (argc < 2) {
		fprintf(stderr, "usage: gw_savedump <save file> [-all]\n");
		return 2;
	}
	Common::Bytes data;
	if (!readAll(argv[1], data)) {
		fprintf(stderr, "cannot read %s\n", argv[1]);
		return 1;
	}
	Gateway::SaveGame sg;
	if (!sg.parse(data)) {
		fprintf(stderr, "size %u does not fit the layout (fixed part %u + 4 per queue entry)\n", (unsigned)data.size(), (unsigned)Gateway::SaveGame::fixedSize());
		return 1;
	}
	bool same = sg.serialize() == data;
	printf("description \"%s\", %u bytes, queue entries %u, round trip %s\n", sg.description().c_str(), (unsigned)data.size(), (unsigned)sg.queue.size(), same ? "identical" : "DIFFERENT");
	for (int i = 0; i < Gateway::kNumSaveFields; i++) {
		const Gateway::SaveField &f = Gateway::saveFields[i];
		printf("field %3d %04X:%04X %-28s", i, f.segment, f.offset, f.name);
		for (size_t b = 0; b < sg.fields[i].size() && b < 16; b++)
			printf(" %02X", sg.fields[i][b]);
		printf("\n");
	}
	if (argc > 2 && !strcmp(argv[2], "-all"))
		for (int i = 0; i < Gateway::kNumEntities; i++) {
			printf("entity %3d:", i);
			for (size_t b = 0; b < sg.entities[i].size(); b++)
				printf(" %02X", sg.entities[i][b]);
			printf("\n");
		}
	return same ? 0 : 1;
}
