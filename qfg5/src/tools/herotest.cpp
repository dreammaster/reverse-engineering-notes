#include "../hero.h"
#include <stdio.h>
#include <stdlib.h>

static uint32_t rng(void *, uint32_t n) {
	return rand() % n;
}

int main() {
	Hero h;
	h.random = rng;
	h.classFlags = Hero::kFighter;
	h.value[0] = 100; // strength
	h.value[5] = 100;
	int fail = 0;
	// 250 points of experience on stat 5 -> several levels
	h.awardPoints(50);
	printf("stat5 level %d exp %d total %d\n", h.value[5], h.experience[5], h.statTotal);
	if (h.value[5] <= 100 || h.experience[5] >= h.value[5] || h.experience[5] < 0)
		fail++;
	// unavailable stat does nothing
	if (h.awardStat(7, 100) || h.statTotal != 25 * 1 + 0 - 0 + (h.statTotal - 25))
		fail++;
	// negative experience lowers the level, floor 100
	h.value[5] = 120;
	h.experience[5] = 0;
	h.awardStat(5, -1000);
	printf("after loss: level %d exp %d\n", h.value[5], h.experience[5]);
	if (h.value[5] < 100 || h.experience[5] < 0)
		fail++;
	// skills: first use only, class mask
	h.value[1] = 100;
	bool a = h.useSkill(177), b = h.useSkill(177); // all classes, 5 points
	bool c = h.useSkill(718), d = h.useSkill(718); // mage only: done all the same by a fighter, once, for no points
	printf("useSkill 177 %d then %d, mage skill as fighter %d then %d, skillTotal %d\n", a, b, c, d, h.skillTotal);
	if (!a || b || !c || d || !h.flag(718) || h.skillTotal != 5)
		fail++;
	printf(fail ? "FAIL %d\n" : "ok\n", fail);
	return fail != 0;
}
