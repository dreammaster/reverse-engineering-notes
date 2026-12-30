// The game without a window and without waiting: a script moves the mouse and takes screenshots, so that they can be compared with the original's.
//
//     play GAMEFOLDER SCRIPT.ts OUTFOLDER [--save DGATE000.SAV] [--saves FOLDER] [--seed N] [--ask] [--still] [--trace]
//
// The scripts are those of the oracle (oracle/run.py): "+<ms> key NAME | type TEXT | move X Y | click | rdown | rup | shot FILE | state FILE | exit". The clock
// only runs when the game waits. --saves: where the game saves and finds
// its savegames, OUTFOLDER otherwise. --ask: "Restore?" is asked if there are any. --still: without animations, like F7. The introduction isn't there: "include first_room.ts" takes its screenshot and state when the first room is shown.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <map>
#include <vector>

#include "dgate/game.h"
#include "frontend/savefolder.h"

using namespace DGate;

namespace {

struct Step {
	uint32 wait;
	std::string what, arg;
	int x, y;
};

class ScriptHost : public Host {
public:
	ScriptHost(const std::string &out, bool trace) : game(nullptr), _out(out), _trace(trace), _now(1000), _next(0), _due(1000), _x(320), _y(240), _done(false),
		_pointer(nullptr), _screen(nullptr) {}

	bool load(const std::string &file) {
		std::ifstream in(file.c_str());
		if (!in)
			return false;
		std::string line;
		while (std::getline(in, line)) {
			std::istringstream words(line);
			std::string time, what;
			if (!(words >> time) || time[0] == '#')
				continue;
			Step s = {0, "", "", 0, 0};
			if (time == "include") {
				words >> what;
				if (what == "first_room.ts") {
					add(2000, "shot", "room.dgs");
					add(0, "state", "room.state");
				} else if (!load(file.substr(0, file.find_last_of("/\\") + 1) + what))
					return false;
				continue;
			}
			s.wait = (uint32)atoi(time.c_str() + (time[0] == '+' ? 1 : 0));
			words >> s.what;
			if (s.what == "move")
				words >> s.x >> s.y;
			else
				words >> s.arg;
			_steps.push_back(s);
		}
		_due = _now + (_steps.empty() ? 0 : _steps[0].wait);
		return true;
	}

	uint32 time() override { return _now; }
	void movePointer(int x, int y) override {
		_x = x;
		_y = y;
	}
	std::vector<int> saves() override { return folder.list(); }
	bool readSave(int number, Common::Bytes &data) override { return folder.read(number, data); }
	bool writeSave(int number, const Common::Bytes &data) override { return folder.write(number, data); }
	void deleteSave(int number) override { folder.remove(number); }
	SaveFolder folder;
	void sleep(uint32 ms) override { _now += ms ? ms : 1; }
	void show(const Screen &screen, const Pointer *pointer) override {
		_screen = &screen;
		_pointer = pointer;
	}
	void playSound(int id, bool loop) override { trace("sound", id, loop); }
	void stopSound(int id) override { trace("stop", id, 0); }
	void playMusic(int tune) override { trace("music", tune, 0); }

	Event nextEvent() override {
		if (!_queue.empty()) {
			const Event e = _queue.front();
			_queue.erase(_queue.begin());
			return e;
		}
		if (_done || _next >= _steps.size()) {
			_done = true;
			return Event(Event::kQuit);
		}
		if ((int32)(_now - _due) < 0)
			return Event();
		const Step s = _steps[_next++];
		if (_next < _steps.size())
			_due = _now + _steps[_next].wait;
		if (_trace)
			printf("%u %s %s\n", _now, s.what.c_str(), s.arg.c_str());
		if (s.what == "move") {
			_x = s.x;
			_y = s.y;
			return Event(Event::kMove, _x, _y);
		}
		if (s.what == "click") {
			_queue.push_back(Event(Event::kNone));
			_queue.push_back(Event(Event::kRelease, _x, _y, Event::kLeft));
			return Event(Event::kPress, _x, _y, Event::kLeft);
		}
		if (s.what == "down" || s.what == "up")
			return Event(s.what == "down" ? Event::kPress : Event::kRelease, _x, _y, Event::kLeft);
		if (s.what == "rdown" || s.what == "rup")
			return Event(s.what == "rdown" ? Event::kPress : Event::kRelease, _x, _y, Event::kRight);
		if (s.what == "key")
			return Event(Event::kKey, keyCode(s.arg));
		if (s.what == "type") {
			for (size_t i = 1; i < s.arg.size(); i++)
				_queue.push_back(Event(Event::kKey, (uint8)s.arg[i]));
			return Event(Event::kKey, (uint8)s.arg[0]);
		}
		if (s.what == "shot")
			shot(_out + "/" + s.arg);
		else if (s.what == "things" && game)
			things();
		else if (s.what == "talk" && game)
			game->logic().setOnlyConversation((int)(strtoul(s.arg.c_str(), nullptr, 10) >> 16), (int)(strtoul(s.arg.c_str(), nullptr, 10) & 0xFFFF));
		else if (s.what == "state" && game) {
			const Common::Bytes data = game->state().save();
			write(_out + "/" + s.arg + ".sav", data.empty() ? nullptr : &data[0], data.size());
		} else if (s.what == "exit") {
			_done = true;
			return Event(Event::kQuit);
		}
		return Event();
	}

	Game *game;

private:
	void add(uint32 wait, const char *what, const char *arg) {
		const Step s = {wait, what, arg, 0, 0};
		_steps.push_back(s);
	}
	void trace(const char *what, int id, int n) {
		if (_trace)
			printf("%u %s %d %d\n", _now, what, id, n);
	}
	/** What can be clicked, with a place where it is that far from its edges. */
	void things() {
		std::map<int, std::pair<int, std::pair<int, int> > > best;
		const RegionMap &r = game->screen().regions();
		auto id = [&r](int x, int y) {
			const RegionMap::Hit h = r.find(x, y);
			return h.what ? h.what->id : 0;
		};
		for (int y = 0; y < Screen::kHeight; y += 4) {
			for (int x = 0; x < Screen::kWidth; x += 4) {
				const int thing = id(x, y);
				int size = 0;
				while (thing > 0 && size < 40 && id(x - size, y) == thing && id(x + size, y) == thing && id(x, y - size) == thing && id(x, y + size) == thing)
					size += 2;
				if (size > best[thing].first)
					best[thing] = std::make_pair(size, std::make_pair(x, y));
			}
		}
		for (const auto &b : best) {
			if (b.second.first)
				printf("%d at %d %d (%d)\n", b.first, b.second.second.first, b.second.second.second, b.second.first);
		}
	}
	static int keyCode(const std::string &name) {
		static const struct { const char *name; int key; } kNames[] = {{"ESC", kKeyEscape}, {"ENTER", kKeyEnter}, {"SPACE", ' '}, {"UP", kKeyUp}, {"DOWN", kKeyDown},
			{"LEFT", kKeyLeft}, {"RIGHT", kKeyRight}, {"HOME", kKeyHome}, {"END", kKeyEnd}, {"PGUP", kKeyPageUp}, {"PGDN", kKeyPageDown}, {"INS", kKeyInsert},
			{"DEL", kKeyDelete}};
		for (size_t i = 0; i < sizeof(kNames) / sizeof(kNames[0]); i++) {
			if (name == kNames[i].name)
				return kNames[i].key;
		}
		if (name.size() > 1 && name[0] == 'F')
			return kKeyF1 + atoi(name.c_str() + 1) - 1;
		return name.empty() ? 0 : (uint8)name[0];
	}
	static void write(const std::string &file, const void *data, size_t size) {
		if (FILE *f = fopen(file.c_str(), "wb")) {
			if (size)
				fwrite(data, 1, size, f);
			fclose(f);
		}
	}
	void shot(const std::string &file) {
		if (!_screen)
			return;
		const Legend::Surface &s = _screen->surface();
		std::vector<byte> pixels(s.pixels(), s.pixels() + s.width() * s.height());
		// The pointer uses two colours that are always there
		for (int y = 0; _pointer && y < 16; y++) {
			for (int x = 0; x < 16; x++) {
				const int px = _x * s.width() / Screen::kWidth + x - _pointer->x, py = _y * s.height() / Screen::kHeight + y - _pointer->y;
				if (px < 0 || py < 0 || px >= s.width() || py >= s.height())
					continue;
				if (!(_pointer->mask[y] >> (15 - x) & 1))
					pixels[(size_t)(py * s.width() + px)] = (byte)(_pointer->image[y] >> (15 - x) & 1 ? Screen::kLight : 0);
			}
		}
		std::vector<byte> out;
		char head[40];
		const int n = sprintf(head, "DGSHOT1\n%d %d\n", s.width(), s.height());
		out.insert(out.end(), head, head + n);
		out.insert(out.end(), _screen->shownPalette(), _screen->shownPalette() + 768);
		out.insert(out.end(), pixels.begin(), pixels.end());
		write(file, &out[0], out.size());
	}

	std::string _out;
	bool _trace;
	uint32 _now;
	std::vector<Step> _steps;
	size_t _next;
	uint32 _due;
	int _x, _y;
	bool _done;
	std::vector<Event> _queue;
	const Pointer *_pointer;
	const Screen *_screen;
};

} // namespace

int main(int argc, char **argv) {
	if (argc < 4) {
		fprintf(stderr, "play GAMEFOLDER SCRIPT.ts OUTFOLDER [--save FILE] [--saves FOLDER] [--seed N] [--ask] [--still] [--trace]\n");
		return 2;
	}
	bool ask = false;
	std::string save, saves = argv[3];
	bool trace = false, still = false;
	uint32 seed = 1;
	for (int i = 4; i < argc; i++) {
		if (!strcmp(argv[i], "--trace"))
			trace = true;
		else if (!strcmp(argv[i], "--still"))
			still = true;
		else if (!strcmp(argv[i], "--save") && i + 1 < argc)
			save = argv[++i];
		else if (!strcmp(argv[i], "--ask"))
			ask = true;
		else if (!strcmp(argv[i], "--saves") && i + 1 < argc)
			saves = argv[++i];
		else if (!strcmp(argv[i], "--seed") && i + 1 < argc)
			seed = (uint32)atoi(argv[++i]);
	}
	ScriptHost host(argv[3], trace);
	host.folder.set(saves);
	if (!host.load(argv[2])) {
		fprintf(stderr, "can't read %s\n", argv[2]);
		return 2;
	}
	Game game(host, argv[1]);
	if (!game.load()) {
		fprintf(stderr, "%s\n", game.error().c_str());
		return 2;
	}
	host.game = &game;
	game.random().setSeed(seed);
	game.setStill(still);
	Common::Bytes data;
	if (!save.empty()) {
		std::ifstream in(save.c_str(), std::ios::binary);
		data.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
	}
	game.run(save.empty() ? nullptr : &data, ask);
	return 0;
}
