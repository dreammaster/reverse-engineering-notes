/* Carries out commands on the game state, one per line from stdin, and prints the result of each on a line of its own. tests/compare_state.py gives the
 * same commands to the original's functions.
 *
 *     state_ops <game folder>
 */
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>

#include "common/files.h"
#include "dgate/random.h"
#include "dgate/text.h"

using namespace DGate;

static std::string unhex(const std::string &s) {
	std::string out;
	for (size_t i = 0; i + 1 < s.size(); i += 2)
		out.push_back((char)strtol(s.substr(i, 2).c_str(), nullptr, 16));
	return out;
}

static std::string hex(const std::string &s) {
	std::string out;
	char b[4];
	for (size_t i = 0; i < s.size(); i++) {
		snprintf(b, sizeof(b), "%02x", (byte)s[i]);
		out += b;
	}
	return out.empty() ? "-" : out;
}

class Recorder : public ObjectVisitor {
public:
	explicit Recorder(int stopAfter) : _left(stopAfter) {}
	bool visit(int obj, int depth, int relation) override {
		_out << obj << ',' << depth << ',' << relation << ' ';
		return --_left == 0;
	}
	std::string text() const { return _out.str(); }

private:
	std::ostringstream _out;
	int _left;
};

static bool readFile(const std::string &name, Common::Bytes &out) {
	std::ifstream f(name.c_str(), std::ios::binary);
	out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
	return f.is_open();
}

static int32 field(const World &w, const std::string &name, int obj, int slot) {
	if (name == "location") return w.location(obj);
	if (name == "slot") return w.slot(obj);
	if (name == "next_sibling") return w.next(obj);
	if (name == "list_head") return w.first(obj, slot);
	if (name == "size") return w.size(obj);
	if (name == "capacity") return w.capacity(obj, slot);
	if (name == "points") return w.points(obj);
	if (name == "icon") return w.icon(obj);
	if (name == "default_verb") return w.defaultVerb(obj);
	if (name == "handler_index") return w.handler(obj);
	return -9999;
}

static void setField(World &w, const std::string &name, int obj, int slot, int32 v) {
	if (name == "location") w.setLocation(obj, v);
	else if (name == "slot") w.setSlot(obj, v);
	else if (name == "next_sibling") w.setNext(obj, v);
	else if (name == "list_head") w.setFirst(obj, slot, v);
	else if (name == "size") w.setSize(obj, v);
	else if (name == "capacity") w.setCapacity(obj, slot, v);
	else if (name == "points") w.setPoints(obj, v);
	else if (name == "icon") w.setIcon(obj, v);
	else if (name == "default_verb") w.setDefaultVerb(obj, v);
}

int main(int argc, char **argv) {
	Common::GameFiles files;
	Common::Bytes data;
	Legend::MessageFile messages;
	ObjectDat names;
	ProgramText program;
	if (argc < 2 || !files.setFolder(argv[1]) || !files.load("DGATESTR.DAT", data) || !messages.load(data) || !files.load("OBJECT.DAT", data) || !names.load(data) ||
			!files.load("DGATE.EXE", data) || !program.load(data)) {
		fprintf(stderr, "state_ops <game folder>\n");
		return 77;
	}
	GameState state;
	World world(state);
	Text text(messages, names, program, world);
	Random random;

	std::string line;
	while (std::getline(std::cin, line)) {
		std::istringstream in(line);
		std::string op, s;
		in >> op;
		int a = 0, b = 0, c = 0, d = 0;
		std::ostringstream out;
		if (op == "reset") {
			state.reset();
		} else if (op == "load") {
			in >> s;
			out << (readFile(s, data) && state.load(data));
		} else if (op == "save") {
			in >> s;
			const Common::Bytes save = state.save();
			std::ofstream f(s.c_str(), std::ios::binary);
			f.write((const char *)&save[0], save.size());
			out << save.size();
		} else if (op == "title") {
			std::getline(in >> std::ws, s);
			state.setTitle(s);
			out << state.title();
		} else if (op == "get") {
			in >> s >> a >> b;
			out << field(world, s, a, b);
		} else if (op == "set") {
			in >> s >> a >> b >> c;
			setField(world, s, a, b, c);
		} else if (op == "has") {
			in >> a >> b;
			out << world.hasAttr(a, b);
		} else if (op == "mark") {
			in >> a >> b;
			world.setAttr(a, b);
		} else if (op == "unmark") {
			in >> a >> b;
			world.clearAttr(a, b);
		} else if (op == "move") {
			in >> a >> b >> c;
			world.move(a, b, c);
		} else if (op == "inside") {
			in >> a >> b;
			out << world.isInside(a, b);
		} else if (op == "isin") {
			in >> a >> b >> c;
			out << world.isIn(a, b, c);
		} else if (op == "fit") {
			in >> a >> b >> c;
			out << world.checkFit(a, b, c);
		} else if (op == "visible") {
			in >> a >> b;
			out << world.contentsVisible(a, b);
		} else if (op == "reachable") {
			in >> a >> b;
			out << world.contentsReachable(a, b);
		} else if (op == "walk") {
			in >> a >> b >> c;
			Recorder r(c);
			world.walk(a, b != 0, r);
			out << r.text();
		} else if (op == "menu") {
			in >> a;
			const std::vector<int> verbs = world.verbMenu(a);
			for (size_t i = 0; i < verbs.size(); i++)
				out << verbs[i] << ' ';
		} else if (op == "addverb") {
			in >> a >> b;
			out << world.addVerb(a, b);
		} else if (op == "removeverb") {
			in >> a >> b;
			world.removeVerb(a, b);
		} else if (op == "clearverbs") {
			in >> a;
			world.clearVerbs(a);
		} else if (op == "name") {
			in >> a;
			out << hex(text.name(a));
		} else if (op == "display") {
			in >> a;
			out << hex(text.displayName(a));
		} else if (op == "object") {
			in >> a >> b >> s;
			out << hex(text.object(a, b, s == "-" ? "" : unhex(s).c_str()));
		} else if (op == "message") {
			in >> s;
			out << hex(text.message((uint32)strtoul(s.c_str(), nullptr, 16)));
		} else if (op == "fill") {               // fill FORMAT(hex) then t<hex> for a text or n<number>
			std::string format;
			in >> format;
			std::vector<TextArg> args;
			while (in >> s)
				args.push_back(s[0] == 't' ? TextArg(unhex(s.substr(1))) : TextArg((int)strtoll(s.c_str() + 1, nullptr, 10)));
			out << hex(text.fill(unhex(format), args));
		} else if (op == "score") {
			in >> a >> b >> c;
			s = text.addScore(a, b != 0, c != 0);
			out << hex(s) << ' ' << state.vars.score;
		} else if (op == "seed") {
			in >> a;
			random.setSeed((uint32)a);
		} else if (op == "random") {
			in >> d;
			out << (d ? random.next(d) : random.next());
		} else if (op == "pending") {
			in >> a;
			out << state.eventPending(a);
		} else {
			fprintf(stderr, "unknown command: %s\n", line.c_str());
			return 1;
		}
		std::cout << out.str() << '\n';
	}
	return 0;
}
