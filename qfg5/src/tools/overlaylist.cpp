/* overlaylist <CDN.SPK> <idFrom> <idTo>: list GRA overlay sprites (mode, frame count, per-frame x y w h, sub-frame count). */
#include "../gfx.h"
#include "../spk.h"
#include "pngout.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
	if (argc < 4)
		return 2;
	SpkArchive a;
	char err[128];
	if (spkOpen(&a, argv[1], err, sizeof(err)))
		return 1;
	uint32_t lo = atoi(argv[2]), hi = atoi(argv[3]);
	for (size_t i = 0; i < a.numEntries; i++) {
		if (a.entries[i].type != 2 || a.entries[i].id < lo || a.entries[i].id > hi)
			continue;
		uint8_t *d = spkRead(&a, &a.entries[i]);
		GraImage g;
		if (d && graDecode(d, a.entries[i].size, g, true)) {
			printf("%u mode %u frames %zu:", a.entries[i].id, g.mode, g.frames.size());
			for (size_t f = 0; f < g.frames.size() && f < 4; f++)
				printf(" [%d,%d %dx%d subs %zu delay %u]", g.frames[f].x, g.frames[f].y, g.frames[f].w, g.frames[f].h, g.frames[f].subs.size(), g.frames[f].delay);
			printf("\n");
		} else
			printf("%u decode failed\n", a.entries[i].id);
		if (d && getenv("COMPARE") && g.frames.size() && g.frames[0].subs.size()) {   /* overlay pixels vs the panorama (COMPARE=<panoId>) */
			uint32_t pid = atoi(getenv("COMPARE"));
			const SpkEntry *ei = spkFindId(&a, 3, pid), *en = spkFindId(&a, 4, pid);
			uint8_t *im = spkRead(&a, ei), *nd = spkRead(&a, en);
			ImgPano ip;
			NodInfo ni;
			if (imgDecode(im, ei->size, ip) && nodParse(nd, en->size, ni)) {
				const GraFrame &f = g.frames[0];
				if (getenv("CROP")) {   /* panorama crop (left) next to the overlay (right) */
					int W2 = f.w * 2 + 8;
					std::vector<uint8_t> out((size_t)W2 * f.h * 4, 0);
					for (int y = 0; y < f.h; y++)
						for (int x = 0; x < f.w; x++) {
							int cx = ((f.x + x) % (int)ip.circumference) - (int)ip.firstColumn, cy = f.y + y;
							uint8_t *o = &out[((size_t)y * W2 + x) * 4], *o2 = &out[((size_t)y * W2 + f.w + 8 + x) * 4];
							if (cx >= 0 && cx < (int)ip.columns && cy >= 0 && cy < (int)ip.height)
								rgb555(ni.palette[ip.pix[(size_t)cx * ip.height + cy]], o[0], o[1], o[2]);
							uint8_t idx = f.subs[0][(size_t)y * f.w + x];
							if (!(g.mode >= 3 && idx == GRA_TRANSPARENT))
								rgb555(g.palette[idx], o2[0], o2[1], o2[2]);
							o[3] = o2[3] = 255;
						}
					writePng(getenv("CROP"), W2, f.h, out);
				}
				for (size_t s = 0; s < f.subs.size() && s < 2; s++) {
					size_t same = 0, tot = 0;
					for (int y = 0; y < f.h; y++)
						for (int x = 0; x < f.w; x++) {
							uint8_t idx = f.subs[s][(size_t)y * f.w + x];
							if (g.mode >= 3 && idx == GRA_TRANSPARENT)
								continue;
							int from = ((f.x - (int)ip.firstColumn) % (int)ip.circumference + (int)ip.circumference) % (int)ip.circumference;   /* mirrored header x */
							if (from > (int)ip.columns)
								from -= (int)ip.circumference;
							int cx = (int)ip.columns - (from + f.w) + x, cy = f.y + y;
							if (ip.columns == ip.circumference)
								cx = (cx + (int)ip.columns) % (int)ip.columns;
							if (cx < 0 || cx >= (int)ip.columns || cy < 0 || cy >= (int)ip.height)
								continue;
							uint8_t pr, pg, pb, orr, og, ob;
							rgb555(ni.palette[ip.pix[(size_t)cx * ip.height + cy]], pr, pg, pb);
							rgb555(g.palette[idx], orr, og, ob);
							tot++;
							same += abs(pr - orr) + abs(pg - og) + abs(pb - ob) < 24;
						}
					printf("   sub %zu: %zu/%zu overlay pixels equal the panorama\n", s, same, tot);
					if (getenv("SEARCH") && s == 0) {   /* best offset */
						size_t best = 0;
						int bdx = 0, bdy = 0;
						for (int dy = -30; dy <= 30; dy += 1)
							for (int dx = (getenv("WIDE") ? -2000 : -60); dx <= (getenv("WIDE") ? 2000 : 60); dx += 1) {
								size_t sm = 0;
								for (int y = 0; y < f.h; y += 3)
									for (int x = 0; x < f.w; x += 3) {
										uint8_t idx = f.subs[0][(size_t)y * f.w + x];
										if (g.mode >= 3 && idx == GRA_TRANSPARENT)
											continue;
										int cx = (f.x + x + dx + 4000) % 4000 - (int)ip.firstColumn, cy = f.y + y + dy;
										if (cx < 0 || cx >= (int)ip.columns || cy < 0 || cy >= (int)ip.height)
											continue;
										uint8_t pr, pg, pb, orr, og, ob;
										rgb555(ni.palette[ip.pix[(size_t)cx * ip.height + cy]], pr, pg, pb);
										rgb555(g.palette[idx], orr, og, ob);
										sm += abs(pr - orr) + abs(pg - og) + abs(pb - ob) < 24;
									}
								if (sm > best) {
									best = sm;
									bdx = dx;
									bdy = dy;
								}
							}
						printf("   best offset dx %d dy %d: %zu of %d sampled\n", bdx, bdy, best, (f.w / 3) * (f.h / 3));
					}
				}
			}
			free(im);
			free(nd);
		}
		free(d);
	}
	return 0;
}
