// roomsweep <CDN.SPK>: load every room view (panorama) with RoomAssets and report missing parts and nouns without a look line
#include "../roomassets.h"
#include <stdio.h>
#include <set>

int main(int argc, char **argv) {
	if (argc < 2) {
		fprintf(stderr, "usage: roomsweep <CDN.SPK>\n");
		return 2;
	}
	SpkArchive cd;
	char err[256];
	if (spkOpen(&cd, argv[1], err, sizeof err) < 0) {
		fprintf(stderr, "%s\n", err);
		return 1;
	}
	int views = 0, bad = 0, noZzz = 0, noRgd = 0, noTree = 0, nouns = 0, looked = 0;
	for (size_t i = 0; i < cd.numEntries; i++) {
		if (cd.entries[i].type != 3)
			continue;
		RoomAssets a;
		std::string msg;
		if (!a.load(cd, cd.entries[i].id, &msg)) {
			printf("%u: %s\n", cd.entries[i].id, msg.c_str());
			bad++;
			continue;
		}
		views++;
		noZzz += a.zzz.empty();
		noRgd += !a.hasRgd;
		noTree += a.context.nodes.empty();
		std::set<int> ids;
		for (size_t k = 0; k < a.ftr.polygons.size(); k++)
			ids.insert(a.ftr.polygons[k].id);
		for (std::set<int>::iterator it = ids.begin(); it != ids.end(); ++it) {
			nouns++;
			looked += !a.look(*it).empty();
		}
	}
	printf("%d views loaded (%d failed), %d without depth map, %d without walk regions, %d without context tree\n", views, bad, noZzz, noRgd, noTree);
	printf("%d of %d outlined nouns (per view) have a look line\n", looked, nouns);
	spkClose(&cd);
	return bad ? 1 : 0;
}
