/* scripttest: runs a hand-built QGScript through the interpreter with a logging host and checks the timeline. */
#include "../script.h"
#include "../nav.h"
#include <stdio.h>
#include <vector>
#include <string>

struct Host : ScriptHost {
	std::vector<std::string> log;
	uint32_t flags[4];
	int locks;
	Host() : locks(0) {
		for (int i = 0; i < 4; i++)
			flags[i] = 0;
	}
	bool flagTest(uint32_t n) {
		return flags[n >> 5] >> (n & 31) & 1;
	}
	void flagSet(uint32_t n, bool v) {
		if (v)
			flags[n >> 5] |= 1u << (n & 31);
		else
			flags[n >> 5] &= ~(1u << (n & 31));
		log.push_back(std::string(v ? "set flag " : "clear flag ") + std::to_string(n));
	}
	void setVar(uint32_t, uint32_t, uint32_t v) {
		log.push_back("setvar " + std::to_string(v));
	}
	void lockControls(int d) {
		locks += d;
		if (locks < 0)
			locks = 0;
		log.push_back("lock " + std::to_string(locks));
	}
	void gameLock(bool on) {
		log.push_back(on ? "gamelock on" : "gamelock off");
	}
	void setRegionState(int r, int p) {
		log.push_back("region " + std::to_string(r) + " " + std::to_string(p));
	}
	int callFn(uint32_t fn, uint32_t, uint32_t) {
		log.push_back("callfn " + std::to_string(fn));
		return fn == 2 ? 0 : 1;
	}
	int execute(ScriptAtom &a) {
		log.push_back("exec type " + std::to_string(a.type));
		return a.type == STEP_SAY ? ST_PENDING : ST_DONE;
	}
};

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main() {
	Host h;
	Script s(&h);
	/* typical cutscene: lock, say (pending), a chained step after the say, flag after 500 ms, unlock */
	s.addAtom(0, 0, STEP_LOCK_CONTROLS);
	ScriptAtom &say = s.addAtom(0, 100, STEP_SAY, 1, 0x01002003);
	(void)say;
	s.addAtom(ST_CHAIN, 50, STEP_SET_FLAG, 7);            /* chained: runs 50 ms after the say finishes */
	s.addAtom(0, 500, STEP_SET_FLAG, 9);                  /* independent: 500 ms from the start */
	s.addAtom(ST_CHAIN, 0, STEP_UNLOCK_CONTROLS);          /* chained to the previous (flag 9) */
	bool done = false;
	s.setCompletion([&](Script &) {
		done = true;
	});
	CHECK(s.update(0));
	CHECK(h.log.size() == 1 && h.log[0] == "lock 1");
	s.update(100);                                          /* say fires -> pending */
	CHECK(h.log.back() == "exec type 40");
	s.update(500);                                          /* flag 9 fires, flag 7 still waiting for the say */
	CHECK(h.flagTest(9) && !h.flagTest(7));
	CHECK(h.locks == 0);                                    /* unlock followed flag 9 immediately (chain with 0 delay) */
	s.stepDone(s.atom(1));                                  /* the say finished */
	s.update(0);                                            /* chain delay 50 ms starts counting */
	CHECK(!h.flagTest(7));
	s.update(60);
	CHECK(h.flagTest(7));
	s.update(0);
	CHECK(done);
	/* CallFn returning 0 keeps the atom pending; room callbacks can take over atoms */
	Host h2;
	Script s2(&h2);
	s2.addAtom(0, 0, STEP_CALLFN1, 2);
	s2.addAtom(0, 0, STEP_SET_REGION_STATE, 52, 1);
	s2.update(0);
	CHECK(h2.log.size() == 2 && h2.log[0] == "callfn 2" && h2.log[1] == "region 52 1");   /* the pending atom does not block the next one */
	CHECK(!s2.atom(0).done() && s2.atom(1).done());
	int calls = 0;
	Script s3(&h2);
	s3.setCallback([&](ScriptAtom & a) {
		calls++;
		return a.type == STEP_SET_FLAG ? 1 : (int)s3.executeAtom(a);
	});
	s3.addAtom(0, 0, STEP_SET_FLAG, 3);
	s3.addAtom(0, 0, STEP_GAME_LOCK, 1);
	s3.update(0);
	CHECK(calls == 2 && h2.flagTest(0) == false);   /* callback returned 1 for SET_FLAG without executing it */
	printf(fails ? "%d failures\n" : "all script tests passed\n", fails);
	return fails != 0;
}
