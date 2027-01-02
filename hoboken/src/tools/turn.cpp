// The turn code driven by text commands, for host/test_turn.py to compare with the original. What it asks of its host is printed.
//
//     hoboken_turn <state file>        commands on stdin, one per line
//
//   room N / actor N / as N          the current room, the selected hero, who carries out the command
//   message VERB                     the message of a default verb that only prints one
//   answer N VALUE                   the Nth thing asked in each following command answers VALUE (0 = none does)
//   run VERB DIRECT INDIRECT         execute VERB DIRECT INDIRECT
//   walk DIRECTION PHASE             mask            go ROOM
//   save FILE                        writes the state
//
// Output: "h object phase", "x function phase", "s verb", "d verb", "cannot", "repeated", "left", "entered room list", "message id", "time h n", and "= result" after each command.
#include <cstdio>
#include <cstring>

#include "hoboken/turn.h"

class Printer : public Hoboken::TurnHost {
public:
	Printer() : answerAt(0), answer(0), asked(0) {}
	int answerAt, answer, asked;

	int reply() { return ++asked == answerAt ? answer : 0; }
	int objectHandler(int object, int phase) { printf("h %d %d\n", object, phase); return reply(); }
	int exitFunction(int function, int phase) { printf("x %d %d\n", function, phase); return reply(); }
	int specialVerb(int verb) { printf("s %d\n", verb); return reply(); }
	int defaultVerb(int verb) { printf("d %d\n", verb); return reply(); }
	void cannotGo() { printf("cannot\n"); }
	void repeatedCommand() { printf("repeated\n"); }
	void leaving(int) { printf("left\n"); }
	void roomEntered(int room, bool list) { printf("entered %d %d\n", room, list ? 1 : 0); }
	void message(uint32 id) { printf("message %u\n", (unsigned)id); }
	void advanceTime(int hours, int amount) { printf("time %d %d\n", hours, amount); }
};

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
	Common::Bytes data;
	Hoboken::GameState state;
	if (argc != 2 || !readFile(argv[1], data) || !state.load(data)) {
		fprintf(stderr, "usage: hoboken_turn <state file>\n");
		return 1;
	}
	Printer host;
	Hoboken::Turn turn(state, host);
	char line[512];
	while (fgets(line, sizeof(line), stdin)) {
		char command[16] = "", path[400] = "";
		int a = 0, b = 0, c = 0;
		sscanf(line, "%15s %d %d %d", command, &a, &b, &c);
		host.asked = 0;
		if (!strcmp(command, "room")) {
			state.setWord(0xA0610, (uint16)a);
		} else if (!strcmp(command, "actor")) {
			turn.setActor(a);
		} else if (!strcmp(command, "as")) {
			turn.setActingAs(a);
		} else if (!strcmp(command, "message")) {
			printf("= %u\n", (unsigned)Hoboken::Turn::plainVerbMessage(a));
		} else if (!strcmp(command, "answer")) {
			host.answerAt = a;
			host.answer = b;
		} else if (!strcmp(command, "run")) {
			printf("= %d\n", turn.runCommand(a, b, c));
		} else if (!strcmp(command, "execute")) {
			turn.execute(a, b, c);
			printf("= 0\n");
		} else if (!strcmp(command, "walk")) {
			printf("= %d\n", turn.moveDirection(a, b));
		} else if (!strcmp(command, "mask")) {
			printf("= %d\n", turn.exitMask());
		} else if (!strcmp(command, "go")) {
			printf("= %d\n", turn.goToRoom(a) ? 1 : 0);
		} else if (sscanf(line, "save %399s", path) == 1) {
			Common::Bytes out;
			state.save(out);
			FILE *f = fopen(path, "wb");
			if (!f || fwrite(&out[0], 1, out.size(), f) != out.size())
				return 1;
			fclose(f);
		} else if (command[0]) {
			fprintf(stderr, "unknown command: %s", line);
			return 1;
		}
	}
	return 0;
}
