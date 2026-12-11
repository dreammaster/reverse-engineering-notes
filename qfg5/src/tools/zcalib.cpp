/* zcalib <CDN.SPK>: per panorama, the median ratio of the ZZZ byte to the predicted ground distance rho = ppr * camZ / (row - 200) (floor rows only), next to the NOD depth doubles. */
#include "../gfx.h"
#include "../spk.h"
#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <vector>

int main(int argc, char **argv) {
	if (argc < 2)
		return 2;
	SpkArchive a;
	char err[128];
	if (spkOpen(&a, argv[1], err, sizeof(err)))
		return 1;
	for (size_t i = 0; i < a.numEntries; i++) {
		if (a.entries[i].type != 8)
			continue;
		uint32_t id = a.entries[i].id;
		const SpkEntry *en = spkFindId(&a, 4, id), *ei = spkFindId(&a, 3, id);
		if (!en || !ei)
			continue;
		uint8_t *nd = spkRead(&a, en), *im = spkRead(&a, ei), *zd = spkRead(&a, &a.entries[i]);
		NodInfo ni;
		ImgPano pano;
		std::vector<uint8_t> z;
		if (nodParse(nd, en->size, ni) && imgDecode(im, ei->size, pano) && zzzDecode(zd, a.entries[i].size, pano.columns, pano.height, z)) {
			std::vector<double> ratios;
			for (uint32_t x = 0; x < pano.columns; x += 7)
				for (uint32_t y = 230; y < 330; y += 5) {
					uint8_t v = z[(size_t)y * pano.columns + x];
					if (v == 0 || v >= 250)
						continue;
					double rho = 636.62 * ni.camera[2] / (y - 200.0);
					ratios.push_back(v / rho);
				}
			std::sort(ratios.begin(), ratios.end());
			if (ratios.size() > 50)
				printf("%u cols %u camZ %.2f  ratio median %.3f (q25 %.3f q75 %.3f)  nod: 38=%.1f near=%.1f far=%.1f  255/near=%.3f 255/far=%.3f\n", id, pano.columns, ni.camera[2], ratios[ratios.size() / 2], ratios[ratios.size() / 4], ratios[ratios.size() * 3 / 4], ni.unknown38, ni.nearDepth, ni.farDepth, 255 / ni.nearDepth, 255 / ni.farDepth);
		}
		free(nd);
		free(im);
		free(zd);
	}
	return 0;
}
