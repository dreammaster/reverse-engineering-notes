/* What a RoomEngine needs from the game's archives: the message trees (CDN.SPK holds the rooms' trees, HDN.SPK the shared ones) and the
   sounds of HDN.SPK. */
#ifndef QFG5_TOOLS_SPKTREES_H
#define QFG5_TOOLS_SPKTREES_H

#include "../gfx.h"
#include "../qgm.h"
#include "../roomengine.h"
#include "../spk.h"
#include <functional>
#include <map>
#include <memory>
#include <stdio.h>
#include <stdlib.h>

class SpkTrees : public RoomClient {
public:
	/// The archives must stay open while the trees and sounds are used.
	SpkTrees(const SpkArchive *cdn, const SpkArchive *hdn) : output(0), _cdn(cdn), _hdn(hdn), _sounds(hdn) {
	}

	SoundPtr sound(uint32_t id) override {
		return _sounds.get(id);
	}
	Mixer *mixer() override {
		return output;
	}
	Mixer *output;        ///< where the sounds go, NULL for nowhere
	std::function<int(const std::string &)> measure;   ///< how wide the host draws a line

	int textWidth(const std::string &text) override {
		return measure ? measure(text) : RoomClient::textWidth(text);
	}

	bool graphicInfo(uint32_t id, int *subs, int *delayMs) override {
		const SpkEntry *e = spkFindId(_cdn, 2, id);
		uint8_t *data = e ? spkRead(_cdn, e) : NULL;
		GraImage g;
		const bool ok = data && graDecode(data, e->size, g, true) && !g.frames.empty() && !g.frames[0].subs.empty();
		if (ok) {
			*subs = (int)g.frames[0].subs.size();
			*delayMs = g.frames[0].delay ? (int)g.frames[0].delay : 100;
		}
		free(data);
		return ok;
	}

	const QgmTree *tree(int number) override {
		std::map<int, std::unique_ptr<QgmTree> >::iterator it = _cache.find(number);
		if (it != _cache.end())
			return it->second.get();
		std::unique_ptr<QgmTree> t;
		const SpkArchive *ar = _cdn;
		const SpkEntry *e = spkFindId(ar, 5, number);
		if (!e) {
			ar = _hdn;
			e = spkFindId(ar, 5, number);
		}
		uint8_t *data = e ? spkRead(ar, e) : NULL;
		if (data) {
			std::unique_ptr<QgmTree> parsed(new QgmTree());
			std::string err;
			if (qgmParse(data, e->size, parsed.get(), &err))
				t = std::move(parsed);
		}
		free(data);
		return (_cache[number] = std::move(t)).get();
	}

private:
	const SpkArchive *_cdn, *_hdn;
	std::map<int, std::unique_ptr<QgmTree> > _cache;
	SoundBank _sounds;
};

/// The whole of a file, such as a room DLL. False if it cannot be read.
inline bool readFile(const std::string &path, std::vector<uint8_t> *out) {
	FILE *f = fopen(path.c_str(), "rb");
	if (!f)
		return false;
	out->clear();
	uint8_t block[16384];
	for (size_t n; (n = fread(block, 1, sizeof(block), f)) > 0;)
		out->insert(out->end(), block, block + n);
	fclose(f);
	return true;
}

#endif
