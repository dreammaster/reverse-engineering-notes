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
	return bad != 0;
}
