/* roomdemo <HDNW.SPK> <CDN.SPK> <panoId> <out-prefix> <heading-deg> <graphicId>...
 * Drives the room-host graphics API like Room200 does (newGraphic, viewAddGraphic, graphicDraw(1)) and renders the view twice with the hero standing in it:
 * <prefix>_before.png (nothing shown) and <prefix>_after.png (the given graphics shown); the game clock then advances 500 ms and <prefix>_later.png shows the animation phase. */
#include "../game.h"
#include "../qgm.h"
#include "../model.h"
#include "../render.h"
#include "../room200.h"
#include "../roomview.h"
#include "pngout.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static uint8_t *load(SpkArchive &ar, uint32_t type, uint32_t id, size_t &size) {
	const SpkEntry *e = spkFindId(&ar, type, id);
	if (!e)
		return NULL;
	size = e->size;
	return spkRead(&ar, e);
}

int main(int argc, char **argv) {
	if (argc < 7) {
		fprintf(stderr, "usage: roomdemo HDNW.SPK CDN.SPK panoId outPrefix headingDeg (ignored; Room200Market chooses the graphics)\n");
		return 2;
	}
	SpkArchive hd, cd;
	char err[128];
	if (spkOpen(&hd, argv[1], err, sizeof(err)) || spkOpen(&cd, argv[2], err, sizeof(err))) {
		fprintf(stderr, "%s\n", err);
		return 1;
	}
	uint32_t pano = atoi(argv[3]);
	size_t sz;
	NodInfo ni;
	ImgPano ip;
	std::vector<uint8_t> zzz;
	uint8_t *nd = load(cd, 4, pano, sz);
	size_t nsz = sz;
	uint8_t *im = load(cd, 3, pano, sz);
	size_t isz = sz;
	uint8_t *zd = load(cd, 8, pano, sz);
	if (!nd || !im || !zd || !nodParse(nd, nsz, ni) || !imgDecode(im, isz, ip) || !zzzDecode(zd, sz, ip.columns, ip.height, zzz)) {
		fprintf(stderr, "panorama unavailable\n");
		return 1;
	}
	MdlModel model;
	AnmAnim anim;
	uint8_t *md = load(hd, 13, 10, sz);
	if (!md || !mdlParse(md, sz, model)) {
		return 1;
	}
	md = load(hd, 12, 1023, sz);
	if (!md || !anmParse(md, sz, anim)) {
		return 1;
	}

	Renderer rd(640, 416);
	rd.setRoom(&ni, &ip, &zzz);
	double heading = atof(argv[5]) * M_PI / 180;   // view direction for the frames
	rd.setHeading(heading);
	double dist = 22;
	double hero[3] = {ni.camera[0] + dist * cos(heading), ni.camera[1] + dist * sin(heading), 0};

	/* Room200 market stall driven by the game clock: renders at 12:00, 19:00 (closed) and again at 06:00 + 45 min (opens at 06:30) */
	Game game;
	{
		size_t rsz;
		uint8_t *rg = load(cd, 6, pano / 10, rsz);
		if (rg)
			game.setNav(rg, rsz);
	}
	ActorCache actors(&hd);
	GraphicCache cache(&cd);
	Room200Market market;
	game.setTimeOfDay(12 * 3600);
	attachActorModels(game, actors);
	market.init(game);
	const double times[4] = {12 * 3600, 19 * 3600, 6 * 3600, 6.75 * 3600};
	const char *names[4] = {"noon", "evening", "dawn", "morning"};
	for (int step = 0; step < 4; step++) {
		if (step == 3)
			game.setTimeOfDay(6.5 * 3600 - 1);   // then let the clock run across 06:30
		else
			game.setTimeOfDay(times[step]);
		game.update(step == 3 ? 2000 : 16);
		market.update(game);
		syncOverlays(game, cache, rd);
		rd.beginFrame();
		drawActors(game, actors, rd);
		if (step < 0)
			rd.drawModel(model, anim, 0, hero, heading + M_PI);
		char name[512];
		snprintf(name, sizeof(name), "%s_%s.png", argv[4], names[step]);
		writePng(name, rd.width(), rd.height(), rd.rgba());
		printf("%s: t=%.0f closed=%d\n", names[step], game.timeOfDay(), market.closed());
	}
	// flag bits: once the vendor (object 0x24) has been met, he is not spawned on the next opening
	{
		// idle director: run 40 s at noon and print every animation change
		game.setTimeOfDay(12 * 3600.0);
		market.update(game);
		uint32_t last[4] = {0, 0, 0, 0};
		for (uint32_t t = 0; t < 40000; t += 16) {
			game.update(16);
			for (int i = 0; i < 4; i++)
				if (game.actors()[i].present && game.actors()[i].anim != last[i]) {
					last[i] = game.actors()[i].anim;
					printf("idle t=%5u ms: actor %d -> anim %u frame %d speed %d\n", t, i, last[i], game.actors()[i].seq.frame, game.actors()[i].seq.speed);
				}
		}
	}
	{
		// musician reactions through script step PostCmd1B (state 25: block 4 ALARM, 6 THANKS, 3 start playing again)
		game.soundHook = [&game](uint32_t id, const double *) {
			printf("sound %u at %u ms\n", id, game.now());
		};
		for (int t = 200; t <= 203; t++) {
			size_t qsz;
			uint8_t *qd = load(cd, 5, t, qsz);
			QgmTree tree;
			std::string qerr;
			if (qd && qgmParse(qd, qsz, &tree, &qerr))
				game.addTree(t, tree);
		}
		printf("musician events: look %d, touch %d, gift %d, unknown verb %d\n", market.musicianEvent(game, 9, 0), market.musicianEvent(game, 13, 0), 1, market.musicianEvent(game, 14, 77));
		market.musicianEvent(game, 14, 9);
		for (int ev = 9; ev <= 13; ev += 4) {
			for (int st = 0; st < 5; st++) {
				market.story = Room200Market::Story();
				market.story.heroType = 20;
				if (st == 0)
					market.story.flagsA4 = 0, market.story.flagsB0 = 0;
				if (st == 1)
					market.story.flagsC0 = 0x400, market.story.flagsB0 = 0x4000000;
				if (st == 2)
					market.story.flagsA4 = 0x20000, market.story.flagsB0 = 0x4000000;
				if (st == 3)
					market.story.flagsB0 = 0x4000000;
				if (st == 4)
					market.story.shopBusy = true;
				market.jugglerEvent(game, ev, 0);
				printf("juggler event %d story %d -> conversation state %d\n", ev, st, market.conversationState());
				if (ev == 9)
					break;
			}
		}
		market.jugglerEvent(game, 14, 0x11);
		market.jugglerEvent(game, 14, 5);
		market.vendorEvent(game, 9);
		{
			Room200Market::Story st0 = market.story;
			Room200Market::Story &st = market.story;
			bool balloon0 = market.lineChosen(203, 1, 29, 48), invaders0 = market.lineChosen(203, 1, 29, 52);
			st.flags94 |= 0x400;
			bool balloon1 = market.lineChosen(203, 1, 29, 48);
			st.flagsC0 |= 0x400;
			bool invaders1 = market.lineChosen(203, 1, 29, 52), rites = market.lineChosen(203, 1, 29, 53);
			market.lineChosen(203, 1, 29, 30);
			market.lineChosen(202, 11, 29, 18);
			bool sign0 = market.lineChosen(202, 13, 4, 79);
			market.lineDone(202, 0x4F);
			bool sign1 = market.lineChosen(202, 13, 4, 79);
			market.hero.classFlags = 1;
			bool lock0 = market.lineChosen(205, 3, 4, 11);
			market.hero.classFlags = 4;
			bool lock1 = market.lineChosen(205, 3, 4, 11);
			printf("lines: balloon %d/%d invaders %d/%d rites %d sign %d/%d lock %d/%d; D8 %X C4 %X D0 %X\n", balloon0, balloon1, invaders0, invaders1, rites, sign0, sign1, lock0, lock1, st.flagsD8, st.flagsC4, st.flagsD0);
			market.story = st0;
		}
		{
			int m;
			market.inventory.add(0x18B35, 1);
			market.inventory.add(0x18B5A, 3);
			for (auto &e : market.vendorBuyList(&m))
				printf("vendor sells %s item 0x%X at %d\n", e.count == 1 ? "one" : "any", e.item, e.price);
			for (auto &e : market.vendorSellList(&m))
				printf("vendor buys item 0x%X at %d\n", e.item, e.price);
			market.inventory.add(Inventory::kDrachmas, 120);
			market.inventory.savings = 30;
			auto wares = market.vendorBuyList(&m);
			bool ok1 = market.confirmTrade(game, wares[1], 2, true);    // 2 x jewelry at 40 = 80
			bool ok2 = market.confirmTrade(game, wares[2], 1, true);    // charm at 200: too dear
			printf("trade: jewelry x2 %d (purse %d, savings %d), charm %d, jewelry owned %d\n", ok1, market.inventory.money(), market.inventory.savings, ok2, market.inventory.count(0x18B42));
			for (auto &e : market.dogWaresList(&m))
				printf("dog sells item 0x%X at %d\n", e.item, e.price);
		}
		for (int vb : {
		            9, 0x11, 0x12, 0x0C, 0x61, 0x55
		        })
			market.vendorEvent(game, 14, vb);
		{
			int v;
			market.story = Room200Market::Story();
			market.dogEvent(game, 9, &v);
			for (int st = 0; st < 7; st++) {
				market.story = Room200Market::Story();
				market.story.heroType = 20;
				switch (st) {
				case 0:
					break;
				case 1:
					market.story.flagsD4 = 0x40000000;
					break;
				case 2:
					market.story.flagsD4 = 0x40000000, market.story.flagsAC = 0x40;
					break;
				case 3:
					market.story.flagsD4 = 0x40000000, market.story.flags98 = 0x20;
					break;
				case 4:
					market.story.flagsD8 = 8;
					break;
				case 5:
					market.story.flagsD4 = 0x40000000, market.story.flagsC0 = 4;
					break;
				case 6:
					market.story.shopBusy = true;
					break;
				}
				market.dogEvent(game, 13, &v);
				printf("dog talk story %d -> state %d\n", st, market.conversationState());
			}
			int verbs[5] = {0x0F, 0x13, 0x6E, 0x0C, 0x55};
			for (int i = 0; i < 5; i++) {
				v = verbs[i];
				market.dogEvent(game, 14, &v);
			}
		}
		market.musicianEvent(game, 14, 9);
		uint32_t t0 = game.now();
		for (uint32_t t = 0; t < 15000; t += 16) {
			game.update(16);
			const GameActor &m = game.actors()[2];
			static uint32_t lastAnim = 0;
			static int lastSpeed = 99;
			if (m.anim != lastAnim || m.seq.speed != lastSpeed) {
				lastAnim = m.anim;
				lastSpeed = m.seq.speed;
				printf("musician t=%5u: anim %u frame %d speed %d\n", game.now() - t0, m.anim, m.seq.frame, m.seq.speed);
			}
		}
		game.soundHook = nullptr;
	}
	{
		NavPoint ep;
		const int slots[4] = {4, 3, 0x16, 1};
		for (int i = 0; i < 4; i++)
			if (game.nav().getEntryPoint(slots[i], &ep, 0, 0))
				printf("npc %d bearing from camera: %.0f deg\n", i, atan2(ep.y - ni.camera[1], ep.x - ni.camera[0]) * 180 / M_PI);
	}
	game.setTimeOfDay(12 * 3600.0);
	market.update(game);
	{
		// kill the musician (object 0x26) and render the body parts flying
		market.killed(game, 2);
		printf("fragments after kill: %d\n", (int)game.fragments().size());
		const uint32_t at[4] = {0, 300, 600, 1500};
		for (int k = 0; k < 4; k++) {
			for (uint32_t t = k ? at[k - 1] : 0; t < at[k]; t += 16)   // 16 ms frames like the original's frame loop
				game.update(16);
			syncOverlays(game, cache, rd);
			rd.beginFrame();
			drawActors(game, actors, rd);
			drawFragments(game, actors, rd);
			drawParticles(game, rd);
			char name[512];
			snprintf(name, sizeof(name), "%s_kill%d.png", argv[4], k);
			writePng(name, rd.width(), rd.height(), rd.rgba());
			printf("t+%u ms: %d fragments, %d particles\n", at[k], (int)game.fragments().size(), (int)game.particles().size());
		}
	}
	market.killed(game, 0);
	game.setTimeOfDay(19 * 3600.0);
	market.update(game);
	game.setTimeOfDay(9 * 3600.0);
	market.update(game);
	{
		// kill lines need the message trees: load 200-203 like Room200's NewMessageTree calls
		for (int t = 200; t <= 203; t++) {
			size_t qsz;
			uint8_t *qd = load(cd, 5, t, qsz);
			QgmTree tree;
			std::string qerr;
			if (qd && qgmParse(qd, qsz, &tree, &qerr))
				game.addTree(t, tree);
		}
		SpkArchive ca;
		bool haveVoices = spkOpen(&ca, argc > 6 ? argv[6] : "", err, sizeof(err)) == 0;
		VoiceBank voices(&ca);
		if (haveVoices)
			attachVoices(game, voices);
		market.killed(game, 2);   // the musician (already dead: no second death, the Say still happens)
		market.killed(game, 0);   // the vendor
		{
			// sub-message cycling (QGMessageTree_NextIndex): 201/16/29/11 has two lines, mode 0 = 1, 2, silent, 1 ...
			size_t base = game.dialog().size();
			int seen[6];
			for (int i = 0; i < 6; i++) {
				size_t before = game.dialog().size();
				game.say(201, 16, 29, 11);
				seen[i] = game.dialog().size() > before ? game.dialog().back().seq : 0;
			}
			printf("201/16/29/11 six times: seq %d %d %d %d %d %d (expected 1 2 0 1 2 0), dialog +%zu\n", seen[0], seen[1], seen[2], seen[3], seen[4], seen[5], game.dialog().size() - base);
			Room200Market::Story st1 = market.story;
			market.story.flagsC8 |= 0x100;
			market.story.flagsC8 &= ~0x100u;   // the balloon picture runs once per game: clear the bit again
			int opened = -1, firstItem = 0;
			market.openTrade = [&](const std::vector<Room200Market::TradeEntry> &w, int mode) {
				opened = (int)w.size();
				firstItem = w.empty() ? 0 : w[0].item;
				(void)mode;
			};
			market.jugglerEvent(game, 14, 0x17);
			game.update(20000);
			printf("juggler balloon picture: talkCounter %d, stand opened with %d wares (first 0x%X)\n", market.talkCounter, opened, firstItem);
			market.story = st1;
		}
		game.update(5000);
		if (haveVoices) {
			// also report a line that is known to be recorded, to show the voice duration path
			game.say(201, 1, 8, 95);
			game.say(200, 5, 16, 0);   // a05k050g.001: a recorded line
			uint32_t probe = voices.durationMs("a05l0108.0n1");
			PcmAudio pcm;
			printf("voice a05l0108.0n1: %u ms (decoded %u ms)\n", probe, voices.decode("a05l0108.0n1", &pcm) ? pcm.durationMs() : 0);
		}
		for (size_t i = 0; i < game.dialog().size(); i++)
			printf("Say %d/%d/%d/%d [%s] %s %u ms: %s\n", game.dialog()[i].tree, game.dialog()[i].noun, game.dialog()[i].verb, game.dialog()[i].cond, game.dialog()[i].voice.c_str(), game.dialog()[i].hasVoice ? "voiced" : "estimated", game.dialog()[i].endMs - game.dialog()[i].startMs, game.dialog()[i].text.c_str());
	}
	printf("after killed(0x24): present = %d %d %d %d (expected 0 1 0 1: vendor and musician killed)\n", game.actors()[0].present, game.actors()[1].present, game.actors()[2].present, game.actors()[3].present);
	return 0;
}
