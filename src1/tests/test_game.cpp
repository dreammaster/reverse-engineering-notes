/* The whole game, SW.EXE's shell and every program it runs, against a yemu reference run made from the original SW.EXE ($YENDOR1_REFG_DIR:
 * trace.txt, trace.txt.events and in/ with the CURRGAME and SAVEGAME.A files the run started with; see tests/refs/README.md). The keys of the
 * original run are delivered when the port has made as many driver calls; the run stops at the first call that differs. */

#include "ReplaySystem.h"
#include "ScriptedInput.h"
#include "TestUtil.h"
#include "sw/Shell.h"
#include "tools/Png.h"
#include "vid/Fonts.h"

#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#include <sys/stat.h>
#define MKDIR(p) mkdir(p, 0755)
#endif

using namespace Yendor1;
using namespace ScriptedInput;

namespace {

bool copyFile(const std::string &from, const std::string &to) {
	FILE *a = fopen(from.c_str(), "rb");
	if (!a)
		return false;
	FILE *b = fopen(to.c_str(), "wb");
	if (!b) { fclose(a); return false; }
	char buf[4096];
	size_t n;
	while ((n = fread(buf, 1, sizeof(buf), a)) > 0)
		fwrite(buf, 1, n, b);
	fclose(a);
	fclose(b);
	return true;
}

} // namespace

TEST_MAIN_BEGIN("the whole game against the original")
	const char *refEnv = getenv("YENDOR1_REFG_DIR");
	if (!refEnv || !TestUtil::haveGameFiles()) {
		printf("  skipped (set YENDOR1_REFG_DIR, see the comment in test_game.cpp)\n");
		return 0;
	}
	const std::string ref = refEnv;
	std::vector<std::string> want;
	{
		const std::vector<std::string> raw = TraceCompare::until(ref + "/trace.txt", "\x01never");
		want = withoutRefresh(raw, true);
	}
	CHECK(!want.empty());

	const std::string work = "test_game_work";
	MKDIR(work.c_str());
	MKDIR((work + "/CURRGAME").c_str());
	MKDIR((work + "/SAVEGAME.A").c_str());
	static const char *files[] = {"PARTY.DAT", "NPC.DAT", "AREA.DAT", "BATPIC.DAT"};
	static const char *dirs[] = {"/CURRGAME/", "/SAVEGAME.A/"};
	// each file comes from the reference, or from the game directory where the reference lacks it: never from an earlier run
	for (size_t d = 0; d < 2; d++)
		for (size_t i = 0; i < 4; i++) {
			const std::string to = work + dirs[d] + files[i];
			remove(to.c_str());
			if (!copyFile(ref + "/in" + dirs[d] + files[i], to))
				copyFile(std::string(TestUtil::gameDir()) + dirs[d] + files[i], to);
		}

	Vid::Video v;
	Vid::Fonts fonts;
	if (!fonts.load("../fonts")) {                       // without the fonts nothing is drawn as text and a comparison proves much less
		printf("  cannot load ../fonts (run from src1/tests, as ctest does)\n");
		return 1;
	}
	fonts.attach(v);
	Recorder rec;
	v.setTrace(&rec);
	std::vector<Step> none;
	KeyReads keys;
	keys.load(ref + "/trace.txt.events", 0);
	Replay sys(v, none, rec, want.size() * 12, 0x1234, &want, keys);
	Shared::Runtime rt(v, sys);
	// YENDOR1_SWAP=n: the reference run was made with PROG4.EXE replaced by PROGn.EXE (a way to reach a program without playing to it)
	class SwapLauncher : public Sw::DefaultLauncher {
	public:
		int target, stub;
		SwapLauncher() : target(0), stub(-1) {}
		int run(int program, Shared::Params &params, Shared::Runtime &rt) {
			if (stub >= 0 && program == 4)
				return stub;                                  // the reference run used a PROG4.EXE that only exits with this code
			const int code = Sw::DefaultLauncher::run(target && program == 4 ? target : program, params, rt);
			if (getenv("YENDOR1_EXITS"))
				fprintf(stderr, "program %d exited with %d\n", program, code);
			return code;
		}
	} launcher;
	if (const char *stub = getenv("YENDOR1_STUB4"))
		launcher.stub = atoi(stub);
	if (const char *swap = getenv("YENDOR1_SWAP")) {
		launcher.target = atoi(swap);
		sys.alias(launcher.target, "PROG4.EXE");
	}
	Sw::Config cfg;
	cfg.dataDir = TestUtil::gameDir();
	cfg.workDir = work;
	Sw::Shell shell(rt, launcher, cfg);
	shell.run();
	v.setTrace(0);

	if (const char *shot = getenv("YENDOR1_SHOT")) { // debugging: the pages as the port leaves them (<shot>_p0.png, <shot>_p1.png)
		for (int page = 0; page < 2; page++) {
			static std::vector<Shared::byte> rgb(640 * 350 * 3);
			v.renderRgb(page, &rgb[0]);
			char name[512];
			snprintf(name, sizeof(name), "%s_p%d.png", shot, page);
			Tools::writePng(name, 640, 350, &rgb[0]);
		}
	}
	std::vector<std::string> got = withoutRefresh(rec.lines, true);
	std::vector<std::string> expect = want;
	const size_t n = got.size() < expect.size() ? got.size() : expect.size();
	got.resize(n);
	expect.resize(n);
	const std::string diff = TraceCompare::compare(expect, got);
	if (const char *dump = getenv("YENDOR1_DUMP")) {
		FILE *f = fopen(dump, "w");
		for (size_t i = 0; f && i < n; i++)
			fprintf(f, "%zu W %s\n%zu G %s\n", i, expect[i].c_str(), i, got[i].c_str());
		if (f)
			fclose(f);
	}
	if (!diff.empty()) {
		printf("  trace mismatch: %s\n", diff.c_str());
		showContext(diff, expect, got);
	}
	CHECK(diff.empty());
	printf("  %zu of %zu calls compared\n", n, want.size());
TEST_MAIN_END()
