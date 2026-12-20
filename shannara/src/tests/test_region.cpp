// Region point test against vectors from the original in_region_ (reversing/scripts/region_fuzz_gen.py): SHANNARA_REGION_VECTORS=<file>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

#include "shannara/region.h"

using namespace Shannara;

int main() {
	const char *path = getenv("SHANNARA_REGION_VECTORS");
	if (!path) {
		printf("test_region: SHANNARA_REGION_VECTORS not set, skipped\n");
		return 0;
	}
	std::ifstream f(path);
	std::string line;
	int total = 0, bad = 0;
	while (std::getline(f, line)) {
		std::istringstream is(line);
		Region r;
		int n, qx, qy, want;
		is >> r.type >> r.x1 >> r.y1 >> r.x2 >> r.y2 >> n;
		for (int i = 0; i < n; i++) {
			RegionPoint p;
			is >> p.x >> p.y;
			r.poly.push_back(p);
		}
		is >> qx >> qy >> want;
		total++;
		if (r.contains(qx, qy) != (want != 0) && bad++ < 5)
			printf("different: %s\n", line.c_str());
	}
	printf("test_region: %d vectors, %d different\n", total, bad);
	if (const char *sp = getenv("SHANNARA_REGIONSET_VECTORS")) {
		std::ifstream g(sp);
		RegionSet set;
		int queries = 0, qbad = 0;
		while (std::getline(g, line)) {
			std::istringstream is(line);
			std::string tag;
			is >> tag;
			if (tag == "T") {
				set.windows.clear();
			} else if (tag == "W") {
				RegionSet::Window w;
				int n;
				is >> w.x1 >> w.y1 >> w.x2 >> w.y2 >> n;
				set.windows.push_back(w);
			} else if (tag == "R") {
				Region r;
				int n;
				is >> r.type >> r.flags >> r.x1 >> r.y1 >> r.x2 >> r.y2 >> n;
				for (int i = 0; i < n; i++) {
					RegionPoint p;
					is >> p.x >> p.y;
					r.poly.push_back(p);
				}
				set.windows.back().regions.push_back(r);
			} else if (tag == "Q") {
				int x, y, found, type, win, idx, t = -1, w = -1, i = -1;
				is >> x >> y >> found >> type >> win >> idx;
				bool f = set.find(x, y, t, w, i);
				queries++;
				bool ok = f == (found != 0) && (!f || (t == type && w == win && i == idx));
				if (!ok && qbad++ < 5)
					printf("regionset different: %s (ours %d %d %d %d)\n", line.c_str(), f, t, w, i);
			}
		}
		printf("test_region: %d region queries, %d different\n", queries, qbad);
		bad += qbad;
	}
	return bad != 0;
}
