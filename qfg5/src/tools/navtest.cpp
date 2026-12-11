/* navtest <CDN.SPK> [rgdId [entryA entryB]]: load the Nav of every RGD (or one) and check entry points / path finding.
 * OPEN_ALL=1 first opens every region (clears the closed bit). Without ids it reports, per room set, how many entry points are in an enabled region and reachable from entry 0 through enabled regions. */
#include "../nav.h"
#include "../spk.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <vector>

int main(int argc, char **argv) {
	if (argc < 2) {
		fprintf(stderr, "usage: navtest CDN.SPK [rgdId [entryA entryB]]\n");
		return 2;
	}
	SpkArchive a;
	char err[128];
	if (spkOpen(&a, argv[1], err, sizeof(err))) {
		fprintf(stderr, "%s\n", err);
		return 1;
	}
	int totE = 0, totIn = 0, totReach = 0, bad = 0;
	for (size_t i = 0; i < a.numEntries; i++) {
		if (a.entries[i].type != 6)
			continue;
		uint32_t id = a.entries[i].id;
		if (argc > 2 && id != (uint32_t)atoi(argv[2]))
			continue;
		uint8_t *d = spkRead(&a, &a.entries[i]);
		Nav nav;
		if (!d || !nav.load(d, a.entries[i].size)) {
			printf("%u: load failed\n", id);
			bad++;
			free(d);
			continue;
		}
		if (getenv("OPEN_ALL"))
			nav.openAll();
		if (getenv("COMPARE") && argc > 2) {   /* COMPARE=<navtrace output file>: path length of the original planner vs Nav::findPath for the same queries */
			FILE *f = fopen(getenv("COMPARE"), "r");
			char line[8192];
			int n = 0, found = 0;
			double sumRatio = 0, worst = 1, best = 1;
			while (f && fgets(line, sizeof(line), f)) {
				int ra, rb, legs;
				double sx, sy, sz, ex, ey, ez;
				char ok[8];
				int off = 0;
				if (sscanf(line, "%d %d S(%lf,%lf,%lf) E(%lf,%lf,%lf) %7s legs %d:%n", &ra, &rb, &sx, &sy, &sz, &ex, &ey, &ez, ok, &legs, &off) < 10 || strcmp(ok, "ok"))
					continue;
				const char *bar = strchr(line, '|');
				if (!bar)
					continue;
				double len = 0, px = 0, py = 0;
				bool first = true;
				for (const char *q = strchr(bar, '('); q; q = strchr(q + 1, '(')) {
					double x, y;
					if (sscanf(q, "(%lf,%lf)", &x, &y) != 2)
						break;
					if (!first)
						len += hypot(x - px, y - py);
					px = x;
					py = y;
					first = false;
				}
				std::vector<NavPoint> wp;
				NavPoint a0 = {sx, sy, sz}, b0 = {ex, ey, ez};
				n++;
				std::vector<int> seqv;
				if (!nav.findPath(a0, b0, wp, &seqv) || wp.size() < 2) {
					if (getenv("VERBOSE"))
						printf("  no A* path %d -> %d (regions %d, %d)\n", ra, rb, nav.findRegion(sx, sy, sz, 1.0), nav.findRegion(ex, ey, ez, 1.0));
					continue;
				}
				double my = 0;
				for (size_t k = 1; k < wp.size(); k++)
					my += hypot(wp[k].x - wp[k - 1].x, wp[k].y - wp[k - 1].y);
				found++;
				if (getenv("VERBOSE") && my > 1.5 * len + 1) {
					printf("  long %d -> %d: A* %.1f engine %.1f  seq:", ra, rb, my, len);
					for (size_t k = 0; k < seqv.size(); k++)
						printf(" %d", seqv[k]);
					printf("\n");
				}
				double ratio = my / (len > 1e-9 ? len : 1e-9);
				sumRatio += ratio;
				if (ratio > worst)
					worst = ratio;
				if (ratio < best)
					best = ratio;
			}
			if (f)
				fclose(f);
			printf("compare: %d engine paths, A* found %d, mean length ratio (A*/engine) %.3f, min %.3f, max %.3f\n", n, found, found ? sumRatio / found : 0, best, worst);
			free(d);
			continue;
		}
		if (getenv("CHECK_TABLES")) {   /* planner tables: hubs = flag bit1 regions, link matrix = adjacent hubs with the connecting edge */
			const RgdFile &f = nav.rgd();
			size_t nb1 = 0, bad = 0, links = 0;
			for (size_t r = 0; r < f.regions.size(); r++)
				if (f.regions[r].flags & 2)
					nb1++;
			if (f.hasPlannerTables)
				for (size_t i = 0; i < f.special.size(); i++)
					for (size_t j = 0; j < f.special.size(); j++) {
						int e = nav.specialLinkEdge((int)i, (int)j);
						if (i == j || e < 0)
							continue;
						links++;
						const RgdRegion &ri = f.regions[f.special[i]];
						bool adj = false;
						for (size_t k = 0; k < ri.neighbour.size(); k++)
							adj |= ri.neighbour[k] == (int)f.special[j];
						(void)e;
						if (!adj)
							bad++;
					}
			printf("%u: planner tables %s, %zu hubs, %zu flag-bit1 regions, %zu links, %zu links between regions that are not adjacent\n", id, f.hasPlannerTables ? "yes" : "no", f.special.size(), nb1, links, bad);
		}
		int in = 0, reach = 0;
		NavPoint p0;
		double o;
		int r0;
		nav.getEntryPoint(0, &p0, &o, &r0);
		for (size_t k = 0; k < nav.numEntryPoints(); k++) {
			NavPoint p;
			int r;
			nav.getEntryPoint((int)k, &p, &o, &r);
			if (nav.findRegion(p.x, p.y, p.z, 1.0) == r)
				in++;
			std::vector<NavPoint> wp;
			std::vector<int> seq;
			if (nav.findPath(p0, p, wp, &seq)) {
				reach++;
				if (argc > 4 && (int)k == atoi(argv[4])) {
					double len = 0, px = p0.x, py = p0.y;
					for (size_t w = 0; w < wp.size(); w++) {
						len += hypot(wp[w].x - px, wp[w].y - py);
						px = wp[w].x;
						py = wp[w].y;
					}
					printf("  path entry %s -> %zu: %zu regions, %zu waypoints, length %.1f ft\n", argv[3], k, seq.size(), wp.size(), len);
				}
			}
		}
		totE += (int)nav.numEntryPoints();
		totIn += in;
		totReach += reach;
		if (argc <= 2 || argc > 3)
			printf("%u: %zu entries, %d in an enabled region, %d reachable from entry 0\n", id, nav.numEntryPoints(), in, reach);
		free(d);
	}
	printf("total: %d entries, %d in enabled regions, %d reachable from entry 0, %d load failures\n", totE, totIn, totReach, bad);
	return bad != 0;
}
