// The translated handlers and whole turns driven by text commands, for host/test_logic.py and test_play.py to compare with the original.
//
//     hoboken_logic <game folder> <state file>        commands on stdin, one per line
//
//   reset                    the program as started, with the state of the file
//   poke ADDRESS VALUE       sets a word of memory
//   handler OBJECT PHASE     runs the object's handler
//   exit NUMBER PHASE        runs an exit function
//   call NAME A B            runs one of the routines listed in callRoutine below
//   move OBJECT PLACE        puts an object somewhere (before a run)
//   turn VERB DIRECT INDIRECT    a whole turn of the game, the handlers calling on the turn code
//
// Output, for each run: "e name words..." for each screen or input routine reached, "u name" for something not translated, "t hex" (the text
// printed), "m hex" (the message buffer), "d offset:value ..." (the bytes of the saved state the run changed) and "= result".
#include <cstdio>
#include <cstring>

#include "common/files.h"

#include "hoboken/game.h"

class Recorder : public Hoboken::LogicHost {
public:
	std::string text;
	void print(const std::string &s) { text += s; }
	int32 service(const char *name, const Hoboken::Words &args) {
		printf("e %s", name);
		for (size_t i = 0; i < args.size(); i++)
			printf(" %u", args[i]);
		printf("\n");
		return 0;
	}
	void untranslated(const char *name) { printf("u %s\n", name); }
};

static void printHex(const char *tag, const std::string &s) {
	printf("%s ", tag);
	for (size_t i = 0; i < s.size(); i++)
		printf("%02x", (byte)s[i]);
	printf("\n");
}

// the routines test_logic.py calls by name
static int32 callRoutine(Hoboken::Logic &g, const char *name, uint16 a, uint16 b, uint16 c) {
	using namespace Hoboken;
	if (!strcmp(name, "verb_buy"))
		return verb_buy(g);
	if (!strcmp(name, "verb_sell"))
		return verb_sell(g);
	if (!strcmp(name, "sub_5283E"))
		return sub_5283E(g, a);
	if (!strcmp(name, "sub_5C3A2"))
		return sub_5C3A2(g);
	if (!strcmp(name, "sub_6E09E"))
		return sub_6E09E(g);
	if (!strcmp(name, "cmdAttach"))
		return cmdAttach(g, a);
	if (!strcmp(name, "sub_537EC"))          // what lights a room, found by walking everything in it
		return sub_537EC(g, a, b, c);
	return g.untranslated(name);
}

static bool readFile(const char *path, Common::Bytes &out) {
	FILE *f = fopen(path, "rb");
	if (!f)
		return false;
	byte buf[4096];
	size_t n;
	while ((n = fread(buf, 1, sizeof(buf), f)) != 0)
		out.insert(out.end(), buf, buf + n);
	fclose(f);
	return true;
}

int main(int argc, char **argv) {
	Common::Bytes data, exe;
	Common::GameFiles files;
	Hoboken::GameText text;
	Hoboken::GameState state;
	if (argc != 3 || !files.setFolder(argv[1]) || !text.load(files) || !files.load("SLH.EXE", exe) || !readFile(argv[2], data) ||
	    !state.loadProgram(exe) || !state.load(data)) {
		fprintf(stderr, "usage: hoboken_logic <game folder> <state file>\n");
		return 1;
	}
	Recorder host;
	Hoboken::Logic logic(state, text, host);
	Hoboken::Game game(state, text, host);
	Hoboken::ObjectModel objects(state);
	Common::Bytes before;
	state.save(before);
	char line[256];
	while (fgets(line, sizeof(line), stdin)) {
		char command[16] = "";
		long a = 0, b = 0, c = 0;
		sscanf(line, "%15s %li %li %li", command, &a, &b, &c);
		if (!strcmp(command, "reset")) {
			state.loadProgram(exe);
			state.load(data);
			logic.stackTop = 0xFF00;
		} else if (!strcmp(command, "poke")) {
			state.setWord((uint32)a, (uint16)b);
		} else if (!strcmp(command, "move")) {
			objects.move((int)a, (int)b, 0);
		} else if (!strcmp(command, "call")) {
			char name[64] = "";
			long x = 0, y = 0, z = 0;
			sscanf(line, "%*s %63s %li %li %li", name, &x, &y, &z);
			host.text.clear();
			int result = (int)callRoutine(logic, name, (uint16)x, (uint16)y, (uint16)z);
			printHex("t", host.text);
			printHex("m", logic.text(((uint32)(uint16)logic.w(0xA6142) << 16) | 0x391A));
			Common::Bytes after;
			state.save(after);
			printf("d");
			for (size_t i = 0; i < after.size(); i++)
				if (after[i] != before[i])
					printf(" %u:%u", (unsigned)i, after[i]);
			printf("\n= %d\n", result & 0xFFFF);
			fflush(stdout);
		} else if (!strcmp(command, "handler") || !strcmp(command, "exit") || !strcmp(command, "turn")) {
			host.text.clear();
			int result = 0;
			if (command[0] == 't')
				game.execute((int)a, (int)b, (int)c);
			else if (command[0] == 'h')
				result = logic.handler((int)a, (int)b);
			else
				result = (int)logic.call_exit_function((int)a, (int)b);
			printHex("t", host.text);
			printHex("m", logic.text(((uint32)(uint16)logic.w(0xA6142) << 16) | 0x391A));
			Common::Bytes after;
			state.save(after);
			printf("d");
			for (size_t i = 0; i < after.size(); i++)
				if (after[i] != before[i])
					printf(" %u:%u", (unsigned)i, after[i]);
			printf("\n= %d\n", result & 0xFFFF);
			fflush(stdout);
		}
	}
	return 0;
}
