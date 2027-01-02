// The object model driven by text commands, for host/test_engine.py to compare with the original.
//
//     hoboken_model <state file>        commands on stdin, one per line
//
//   query                    one line per object: id location slot next verb handler head0 head1 head2 attributes...
//   move ID PARENT SLOT      set ID ATTR      clear ID ATTR      verb ID VERB
//   save FILE                writes the state
#include <cstdio>
#include <cstring>

#include "hoboken/objects.h"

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

static void query(const Hoboken::ObjectModel &m) {
	for (int id = 1; id <= m.count(); id++) {
		printf("%d %d %d %d %d %d %d %d %d", id, m.location(id), m.slot(id), m.nextSibling(id), m.defaultVerb(id), m.handlerIndex(id),
		       m.listHead(id, 0), m.listHead(id, 1), m.listHead(id, 2));
		for (int a = 1; a < 64; a++)
			if (m.hasAttribute(id, a))
				printf(" %d", a);
		printf("\n");
	}
}

int main(int argc, char **argv) {
	Common::Bytes data;
	Hoboken::GameState state;
	if (argc != 2 || !readFile(argv[1], data) || !state.load(data)) {
		fprintf(stderr, "usage: hoboken_model <state file>\n");
		return 1;
	}
	Hoboken::ObjectModel objects(state);
	char line[512];
	while (fgets(line, sizeof(line), stdin)) {
		char command[16] = "", path[400] = "";
		int a = 0, b = 0, c = 0;
		sscanf(line, "%15s %d %d %d", command, &a, &b, &c);
		if (!strcmp(command, "query")) {
			query(objects);
		} else if (!strcmp(command, "move")) {
			objects.move(a, b, c);
		} else if (!strcmp(command, "set")) {
			objects.setAttribute(a, b);
		} else if (!strcmp(command, "clear")) {
			objects.clearAttribute(a, b);
		} else if (!strcmp(command, "verb")) {
			objects.setDefaultVerb(a, b);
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
