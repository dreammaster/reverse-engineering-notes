/* gw_savedump: checks an Early-engine savegame against the layout tables (parse + serialize must reproduce the file) and prints the named globals.
 *
 *   gw_savedump [-2] GATE001.SAV [-all]    (-2 = Gateway II layout; -all also lists the per-entity records)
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
	int a = 1;
	const Gateway::SaveLayout *layout = &Gateway::kGatewayLayout;
	if (a < argc && !strcmp(argv[a], "-2")) {
		layout = &Gateway::kGateway2Layout;
		a++;
	}
	if (a >= argc) {
		fprintf(stderr, "usage: gw_savedump [-2] <save file> [-all]\n");
		return 2;
	}
	const char *path = argv[a++];
	bool all = a < argc && !strcmp(argv[a], "-all");
	Common::Bytes data;
	if (!readAll(path, data)) {
		fprintf(stderr, "cannot read %s\n", path);
		return 1;
	}
	Gateway::SaveGame sg(*layout);
	if (!sg.parse(data)) {
		fprintf(stderr, "size %u does not fit the %s layout (fixed part %u + 4 per queue entry)\n", (unsigned)data.size(), layout->game, (unsigned)sg.fixedSize());
		return 1;
	}
	bool same = sg.serialize() == data;
	printf("%s: description \"%s\", %u bytes, queue entries %u, round trip %s\n", layout->game, sg.description().c_str(), (unsigned)data.size(), (unsigned)sg.queue.size(), same ? "identical" : "DIFFERENT");
	for (int i = 0; i < layout->numFields; i++) {
		const Gateway::SaveField &f = layout->fields[i];
		printf("field %3d %04X:%04X %-28s", i, f.segment, f.offset, f.name);
		for (size_t b = 0; b < sg.fields[i].size() && b < 16; b++)
			printf(" %02X", sg.fields[i][b]);
		printf("\n");
	}
	printf("extra:");
	for (size_t b = 0; b < sg.extra.size(); b++)
		printf(" %02X", sg.extra[b]);
	printf("\n");
	if (all)
		for (int i = 0; i < layout->numEntities; i++) {
			printf("entity %3d:", i);
			for (size_t b = 0; b < sg.entities[i].size(); b++)
				printf(" %02X", sg.entities[i][b]);
			printf("\n");
		}
	return same ? 0 : 1;
}
