// The Q video decoder on every .Q file of a folder (SHANNARA_QDIR=<folder>; skipped without it): each file loads and decodes frames up to its end chunk, and the picture is not blank.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>

#include "common/files.h"
#include "legend/qvideo.h"

int main() {
	const char *dir = getenv("SHANNARA_QDIR");
	if (!dir) {
		printf("test_qvideo: SHANNARA_QDIR not set, skipped\n");
		return 0;
	}
	Common::GameFiles files;
	if (!files.setFolder(dir)) {
		printf("test_qvideo: cannot open %s\n", dir);
		return 1;
	}
	std::vector<std::string> names = files.list(".Q");
	int failures = 0, frames = 0;
	for (size_t i = 0; i < names.size(); i++) {
		Common::Bytes d;
		Legend::QVideo q;
		if (!files.load(names[i].c_str(), d) || !q.load(d)) {
			printf("FAIL %s: does not load\n", names[i].c_str());
			failures++;
			continue;
		}
		Legend::QFrame f;
		int n = 0;
		size_t lit = 0;
		while (q.nextFrame(f))
			n++;
		const Common::Bytes &v = q.video();
		for (size_t k = 0; k < v.size(); k++)
			lit += v[k] != 0;
		if (n == 0 || lit == 0) {
			printf("FAIL %s: %d frames, %u lit pixels\n", names[i].c_str(), n, (unsigned)lit);
			failures++;
		}
		frames += n;
	}
	printf("test_qvideo: %u files, %d frames, %d failures\n", (unsigned)names.size(), frames, failures);
	return failures ? 1 : 0;
}
