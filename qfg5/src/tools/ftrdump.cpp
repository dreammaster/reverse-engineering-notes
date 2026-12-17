// ftrdump <CDN.SPK> [id [x y]]: validate every FTR polygon list (type 1); with an id list its polygons, with x y hit test a point
#include "../ftr.h"
#include "../spk.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
	if (argc < 2) {
		fprintf(stderr, "usage: ftrdump <CDN.SPK> [id [x y]]\n");
		return 2;
	}
	SpkArchive ar;
	char err[256];
	if (spkOpen(&ar, argv[1], err, sizeof err) < 0) {
		fprintf(stderr, "%s\n", err);
		return 1;
	}
	int ok = 0, bad = 0, polys = 0, selfHits = 0, selfTried = 0;
	for (size_t i = 0; i < ar.numEntries; i++) {
		const SpkEntry *e = &ar.entries[i];
		if (e->type != 1)
			continue;
		if (argc > 2 && e->id != (uint32_t)atoi(argv[2]))
			continue;
		uint8_t *buf = spkRead(&ar, e);
		if (!buf)
			continue;
		FtrList l;
		std::string msg;
		if (!ftrParse(buf, e->size, &l, &msg)) {
			printf("%u: BAD (%s)\n", e->id, msg.c_str());
			bad++;
		} else {
			ok++;
			polys += (int)l.polygons.size();
			// self test: a polygon's first vertex lies on its outline, so test the bbox centre of simple polygons instead
			for (size_t k = 0; k < l.polygons.size(); k++) {
				const FtrPolygon &p = l.polygons[k];
				if (p.points.size() < 3)
					continue;
				int cx = (p.minX + p.maxX) / 2, cy = (p.minY + p.maxY) / 2;
				if (p.contains(cx, cy)) {
					selfTried++;
					if (l.hit(cx, cy) != 0)
						selfHits++;
				}
			}
			if (argc > 4)
				printf("hit(%d,%d) = %d, flagged = %d\n", atoi(argv[3]), atoi(argv[4]), l.hit(atoi(argv[3]), atoi(argv[4])), l.hitFlagged(atoi(argv[3]), atoi(argv[4])));
			else if (argc > 2)
				for (size_t k = 0; k < l.polygons.size(); k++)
					printf("id %d flag %u points %zu bbox %d,%d - %d,%d\n", l.polygons[k].id, l.polygons[k].flag, l.polygons[k].points.size(),
					       l.polygons[k].minX, l.polygons[k].minY, l.polygons[k].maxX, l.polygons[k].maxY);
		}
		free(buf);
	}
	printf("%d lists ok, %d bad, %d polygons; centre self test %d/%d\n", ok, bad, polys, selfHits, selfTried);
	spkClose(&ar);
	return bad ? 1 : 0;
}
