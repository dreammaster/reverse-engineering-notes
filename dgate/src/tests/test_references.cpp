// Do the ids in the tables of reversing/analysis exist in the data files? This ties the two together: the tables come from the program, the readers from the files.
//     test_references <game folder> <reversing/analysis> svga|vga
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>

#include "common/files.h"
#include "dgate/datafiles.h"
#include "legend/messages.h"
#include "legend/pic.h"
#include "legend/rgn.h"
#include "tests/check.h"

typedef std::map<std::string, std::string> Row;

static std::vector<Row> readTable(const std::string &path) {
	std::vector<Row> rows;
	std::vector<std::string> header;
	std::ifstream f(path.c_str());
	std::string line, cell;
	while (std::getline(f, line)) {
		if (!line.empty() && line[line.size() - 1] == '\r')
			line.erase(line.size() - 1);
		std::vector<std::string> cells;
		std::istringstream s(line);
		while (std::getline(s, cell, '\t'))
			cells.push_back(cell);
		if (header.empty()) {
			header = cells;
			continue;
		}
		Row r;
		for (size_t i = 0; i < cells.size() && i < header.size(); i++)
			r[header[i]] = cells[i];
		rows.push_back(r);
	}
	CHECK(!rows.empty(), "%s", path.c_str());
	return rows;
}

/** Takes "174-177,180" apart, starting at p; stops at anything else. */
static std::vector<int> readRanges(const char *&p) {
	std::vector<int> out;
	while (*p >= '0' && *p <= '9') {
		char *e;
		long a = strtol(p, &e, 10), b = a;
		if (*e == '-')
			b = strtol(e + 1, &e, 10);
		for (long i = a; i <= b; i++)
			out.push_back((int)i);
		p = *e == ',' ? e + 1 : e;
	}
	return out;
}

class Pictures {
public:
	explicit Pictures(const Common::GameFiles &files) : _files(files) {}
	const Legend::PicFile *file(int n) {
		std::map<int, Legend::PicFile>::iterator it = _pics.find(n);
		if (it == _pics.end()) {
			Common::Bytes d;
			Legend::PicFile p;
			if (!_files.load(DGate::dataFileName(n, "PIC"), d) || !p.load(d, false))
				return nullptr;
			it = _pics.insert(std::make_pair(n, p)).first;
		}
		return &it->second;
	}
	bool image(int n, size_t entry, Legend::PicImage &im) {
		const Legend::PicFile *p = file(n);
		return p && entry < p->size() && p->entry(entry).offset && p->decode(entry, im);
	}

private:
	const Common::GameFiles &_files;
	std::map<int, Legend::PicFile> _pics;
};

int main(int argc, char **argv) {
	Common::GameFiles files;
	if (argc < 4 || !files.setFolder(argv[1]) || !files.exists("DGATESTR.DAT")) {
		printf("skipped: no game files\n");
		return kSkipped;
	}
	const std::string dir = std::string(argv[2]) + "/";
	const bool svga = !strcmp(argv[3], "svga");
	Common::Bytes d;
	Legend::MessageFile text;
	DGate::MusFile mus;
	DGate::VocFile voc;
	Pictures pics(files);
	CHECK(files.load("DGATESTR.DAT", d) && text.load(d), "DGATESTR.DAT");
	CHECK(files.load("DGATE001.MUS", d) && mus.load(d), "DGATE001.MUS");
	CHECK(voc.open(files, "DGATE001.VOC") == svga, "DGATE001.VOC");

	// room pictures and tunes
	std::vector<Row> rows = readTable(dir + "rooms.tsv");
	int roomPics = 0;
	for (size_t i = 0; i < rows.size(); i++) {
		Row &r = rows[i];
		Legend::PicImage im;
		if (!r["picture_file"].empty()) {
			CHECK(pics.image(atoi(r["picture_file"].c_str()), atoi(r["picture_entry"].c_str()), im), "picture of room %s", r["room"].c_str());
			CHECK(im.width == (svga ? 528 : 264) && im.height == (svga ? 293 : 122), "picture of room %s: %ux%u", r["room"].c_str(), im.width, im.height);
			roomPics++;
		}
		if (!r["music"].empty())
			CHECK(atoi(r["music"].c_str()) < (int)mus.trackCount(), "music of room %s", r["room"].c_str());
	}
	printf("%d room pictures\n", roomPics);

	// icons of the objects: file << 8 | entry
	rows = readTable(dir + "objects.tsv");
	size_t objects = rows.size();
	int icons = 0;
	for (size_t i = 0; i < rows.size(); i++) {
		int icon = atoi(rows[i]["icon"].c_str());
		Legend::PicImage im;
		if (icon <= 0)
			continue;
		CHECK(pics.image(icon >> 8, icon & 0xFF, im), "icon of object %s", rows[i]["id"].c_str());
		icons++;
	}
	printf("%d icons\n", icons);

	// regions: every id is an object or, for ids the program gives a meaning of its own, outside the range
	size_t regions = 0, scenes = 0, foreign = 0;
	for (int n = 0; n < 1000; n++) {
		Legend::RgnFile rgn;
		if (!files.load(DGate::dataFileName(n, "RGN"), d) || !rgn.load(d))
			continue;
		const Legend::PicFile *pf = pics.file(n);
		CHECK(pf && rgn.size() == pf->size() + 1,          // both have an entry per picture, this one also for the end mark
		       "%s: %u entries, the picture file has %u", DGate::dataFileName(n, "RGN").c_str(), (unsigned)rgn.size(), pf ? (unsigned)pf->size() : 0);
		for (size_t i = 0; i < rgn.size(); i++) {
			scenes += rgn.scene(i).present;
			for (size_t k = 0; k < rgn.scene(i).regions.size(); k++) {
				int id = rgn.scene(i).regions[k].id;
				regions++;
				foreign += id < 1 || id > (int)objects;
			}
		}
	}
	printf("%u regions in %u pictures, %u with an id that is no object\n", (unsigned)regions, (unsigned)scenes, (unsigned)foreign);

	// messages and voices of the handlers
	rows = readTable(dir + "handler_features.tsv");
	int messages = 0, voices = 0;
	for (size_t i = 0; i < rows.size(); i++) {
		const std::string cells = rows[i]["messages"];
		for (const char *p = cells.c_str(); *p;) {
			char *e;
			long block = strtol(p, &e, 10);
			if (e == p || *e != ':') {
				p++;
				continue;
			}
			p = e + 1;
			std::vector<int> ids = readRanges(p);
			for (size_t k = 0; k < ids.size(); k++) {
				CHECK(ids[k] < (int)text.stringCount(block), "message %ld:%d of %s", block, ids[k], rows[i]["function"].c_str());
				messages++;
			}
		}
		const std::string v = rows[i]["voice_lines"];
		for (const char *p = v.c_str(); svga && *p;) {
			std::vector<int> ids = readRanges(p);
			for (size_t k = 0; k < ids.size(); k++) {
				CHECK(voc.size(ids[k]) > 0, "voice %d of %s", ids[k], rows[i]["function"].c_str());
				voices++;
			}
			if (*p)
				p++;
		}
	}

	// messages and voices of the conversations
	const char *const tables[] = { "dialog_lines.tsv", "dialog_texts.tsv" };
	for (int t = 0; t < 2; t++) {
		rows = readTable(dir + tables[t]);
		for (size_t i = 0; i < rows.size(); i++) {
			const std::string cell = rows[i]["message"], v = rows[i]["voice"];
			for (size_t p = cell.find("msg("); p != std::string::npos; p = cell.find("msg(", p + 1)) {
				int block = 0, index = 0;
				if (sscanf(cell.c_str() + p, "msg(%d:%d)", &block, &index) != 2)
					continue;
				CHECK(index < (int)text.stringCount(block), "%s row %u", tables[t], (unsigned)i);
				messages++;
			}
			if (svga && !v.empty() && v.find_first_not_of("0123456789") == std::string::npos) {
				CHECK(voc.size(atoi(v.c_str())) > 0, "%s row %u: voice %s", tables[t], (unsigned)i, v.c_str());
				voices++;
			}
		}
	}
	printf("%d references to messages, %d to voices\n", messages, voices);
	return checkResult("test_references");
}
