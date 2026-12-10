/* gamedemo <CDN.SPK> [roomSet=200] [fromEntry=0] [toEntry=7]: runs a small cutscene through Game + Script:
 * lock controls, place the hero at an entry point, walk to another one (QGScript step 0x04, assumed meaning), speak a QGM line, set a flag, unlock. */
#include "../game.h"
#include "../spk.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
	if (argc < 2) { fprintf(stderr, "usage: gamedemo CDN.SPK [roomSet [fromEntry [toEntry]]]\n"); return 2; }
	int set = argc > 2 ? atoi(argv[2]) : 200, from = argc > 3 ? atoi(argv[3]) : 0, to = argc > 4 ? atoi(argv[4]) : 7;
	SpkArchive cd; char err[128];
	if (spk_open(&cd, argv[1], err, sizeof(err))) { fprintf(stderr, "%s\n", err); return 1; }
	Game g;
	const SpkEntry *e = spk_find_id(&cd, 6, set);
	uint8_t *rgd = e ? spk_read(&cd, e) : 0;
	if (!rgd) { fprintf(stderr, "no RGD %d\n", set); return 1; }
	g.setNav(rgd, e->size);
	g.nav().enableAll();   /* entry-point regions are disabled by default; see docs/room_api.md */
	const SpkEntry *q = spk_find_id(&cd, 5, set);
	QgmTree tree;
	std::string qerr;
	int noun = 0, verb = 0, cond = 0;
	if (q) {
		uint8_t *qd = spk_read(&cd, q);
		if (qgm_parse(qd, q->size, &tree, &qerr) && !tree.nodes.empty()) {
			g.addTree(set, tree);
			noun = tree.nodes[0].noun; verb = tree.nodes[0].verb; cond = tree.nodes[0].cond;
		}
	}
	const uint32_t HERO = 1;
	g.createObject(HERO, from);
	Script &s = g.newScript();
	s.addAtom(0, 0, STEP_LOCK_CONTROLS);
	s.addAtom(0, 0, 0x04, HERO, 0, to);                                                      /* walk to the entry point */
	s.addAtom(ST_CHAIN, 200, STEP_SAY, set, ((uint32_t)noun << 24) | (verb << 12) | cond);   /* then speak */
	s.addAtom(ST_CHAIN, 0, STEP_SET_FLAG, 12);
	s.addAtom(ST_CHAIN, 0, STEP_UNLOCK_CONTROLS);
	for (int t = 0; t < 40000; t += 250) {
		g.update(250);
		WorldObject *h = g.findObject(HERO);
		if (t % 2000 == 0 || g.flagTest(12))
			printf("t=%5u ms hero (%.1f, %.1f) region %d locks %d flag12 %d dialog %zu\n", g.now(), h->pos.x, h->pos.y, h->region, g.inputLocks(), g.flagTest(12), g.dialog().size());
		if (g.flagTest(12) && g.inputLocks() == 0) break;
	}
	for (size_t i = 0; i < g.dialog().size(); i++)
		printf("dialog: [%u-%u ms] voice %s: %.70s\n", g.dialog()[i].startMs, g.dialog()[i].endMs, g.dialog()[i].voice.c_str(), g.dialog()[i].text.c_str());
	for (size_t i = 0; i < g.unhandled().size(); i++) printf("unhandled %s\n", g.unhandled()[i].c_str());
	return 0;
}
