/* gw_strings: dumps every message of a Gateway / Gateway II string file as "id<TAB>text" lines (for comparing against other decoders).
 *
 *   gw_strings <GATESTR.DAT|HOMESTR.DAT> <wide:0|1> > out.txt
 *
 * Gateway message id = (section << 10) | index; Gateway uses u16 section sizes (wide 0), Gateway II u32 (wide 1).
 */
#include <cstdio>
#include <cstdlib>

#include "early/messages.h"

static bool readAll(const char *path, Common::Bytes &out) {
	FILE *f = fopen(path, "rb");
	if (!f)
		return false;
	byte buf[65536];
	size_t n;
	while ((n = fread(buf, 1, sizeof buf, f)) > 0)
		out.insert(out.end(), buf, buf + n);
	fclose(f);
	return true;
}

int main(int argc, char **argv) {
	if (argc < 3) {
		fprintf(stderr, "usage: gw_strings <string file> <wide 0|1>\n");
		return 2;
	}
	Common::Bytes data;
	if (!readAll(argv[1], data)) {
		fprintf(stderr, "cannot read %s\n", argv[1]);
		return 1;
	}
	Early::Messages mf;
	if (!mf.load(data, atoi(argv[2]) != 0 ? Early::Messages::kGateway2 : Early::Messages::kGateway)) {
		fprintf(stderr, "cannot parse %s\n", argv[1]);
		return 1;
	}
	for (size_t sec = 0; sec < mf.sectionCount(); sec++)
		for (size_t i = 0; i < mf.stringCount(sec); i++) {
			std::string s = mf.string(sec, i);
			printf("%05X\t", (unsigned)((sec << 10) | i));
			for (size_t k = 0; k < s.size(); k++) {
				char c = s[k];
				if (c == '\n')
					fputs("\\n", stdout);
				else if (c == '\t')
					fputs("\\t", stdout);
				else if (c != 0)
					fputc(c, stdout);
			}
			fputc('\n', stdout);
		}
	return 0;
}
