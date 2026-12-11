/* navtest <CDN.SPK> [rgdId [entryA entryB]]: load the Nav of every RGD (or one) and check entry points / path finding.
 * ENABLE_ALL=1 first enables every region (entry points mostly sit in regions that stay disabled, see docs/room_api.md). Without ids it reports, per room set, how many entry points are in an enabled region and reachable from entry 0 through enabled regions. */
#include "../nav.h"
#include "../spk.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

int main(int argc, char **argv) {
	if (argc < 2) { fprintf(stderr, "usage: navtest CDN.SPK [rgdId [entryA entryB]]\n"); return 2; }
	SpkArchive a; char err[128];
	if (spk_open(&a, argv[1], err, sizeof(err))) { fprintf(stderr, "%s\n", err); return 1; }
	int totE = 0, totIn = 0, totReach = 0, bad = 0;
	for (size_t i = 0; i < a.numEntries; i++) {
		if (a.entries[i].type != 6) continue;
		uint32_t id = a.entries[i].id;
		if (argc > 2 && id != (uint32_t)atoi(argv[2])) continue;
		uint8_t *d = spk_read(&a, &a.entries[i]);
		Nav nav;
		if (!d || !nav.load(d, a.entries[i].size)) { printf("%u: load failed\n", id); bad++; free(d); continue; }
		if (getenv("ENABLE_ALL")) nav.enableAll();
		if (getenv("CHECK_TABLES")) {   /* planner tables: hubs = flag bit1 regions, link matrix = adjacent hubs with the connecting edge */
			const RgdFile &f = nav.rgd();
			size_t nb1 = 0, bad = 0, links = 0;
			for (size_t r = 0; r < f.regions.size(); r++) if (f.regions[r].flags & 2) nb1++;
			if (f.hasPlannerTables) for (size_t i = 0; i < f.special.size(); i++) for (size_t j = 0; j < f.special.size(); j++) {
				int e = nav.specialLinkEdge((int)i, (int)j);
				if (i == j || e < 0) continue;
				links++;
				const RgdRegion &ri = f.regions[f.special[i]];
				bool adj = false;
				for (size_t k = 0; k < ri.neighbour.size(); k++) adj |= ri.neighbour[k] == (int)f.special[j];
				(void)e;
				if (!adj) bad++;
			}
			printf("%u: planner tables %s, %zu hubs, %zu flag-bit1 regions, %zu links, %zu links between regions that are not adjacent\n", id, f.hasPlannerTables ? "yes" : "no", f.special.size(), nb1, links, bad);
		}
		int in = 0, reach = 0;
		NavPoint p0; double o; int r0;
		nav.getEntryPoint(0, &p0, &o, &r0);
		for (size_t k = 0; k < nav.numEntryPoints(); k++) {
			NavPoint p; int r;
			nav.getEntryPoint((int)k, &p, &o, &r);
			if (nav.findRegion(p.x, p.y, p.z, 1.0) == r) in++;
			std::vector<NavPoint> wp; std::vector<int> seq;
			if (nav.findPath(p0, p, wp, &seq)) {
				reach++;
				if (argc > 4 && (int)k == atoi(argv[4])) {
					double len = 0, px = p0.x, py = p0.y;
					for (size_t w = 0; w < wp.size(); w++) { len += hypot(wp[w].x - px, wp[w].y - py); px = wp[w].x; py = wp[w].y; }
					printf("  path entry %s -> %zu: %zu regions, %zu waypoints, length %.1f ft\n", argv[3], k, seq.size(), wp.size(), len);
				}
			}
		}
		totE += (int)nav.numEntryPoints(); totIn += in; totReach += reach;
		if (argc <= 2 || argc > 3) printf("%u: %zu entries, %d in an enabled region, %d reachable from entry 0\n", id, nav.numEntryPoints(), in, reach);
		free(d);
	}
	printf("total: %d entries, %d in enabled regions, %d reachable from entry 0, %d load failures\n", totE, totIn, totReach, bad);
	return bad != 0;
}
