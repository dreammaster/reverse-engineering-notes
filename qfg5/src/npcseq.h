/* NPC animation sequences: the class animation tables of the original (state -> chain of blocks, each a model animation plus a timeline of entries)
   and the per-frame interpreter (sub_438720 / sub_4395C0). See docs/formats.md "Sequence entry opcodes". */
#ifndef QFG5_NPCSEQ_H
#define QFG5_NPCSEQ_H

#include <stdint.h>

struct SeqEntry {
	int frame;
	int op;       /* 0x3E8..0x403 */
	int args[3];
};

struct SeqBlock {
	int anim;     /* model-local animation index (animation id - objId * 100) */
	int speed;    /* 1 forward, -1 backward, 0 hold */
	int start;    /* first frame (-1 = keep) */
	const SeqEntry *entries;
	int numEntries;
};

struct SeqState {
	const SeqBlock *blocks;
	int numBlocks;
};

/* Class number (4..7 for the market NPCs 0x24..0x27) -> its states (0 to 28; only the dragon's go past 25), or nullptr. */
const int kSeqStates = 29;
const SeqState *npcSeqStates(int cls);
/* The class of an object id (byte_509478), 0 none. */
int npcSeqClass(uint32_t objId);

struct SeqPlayer {
	const SeqState *states;
	const SeqBlock *block;
	int state, anim, speed, frame, frames;
	int idx, wrap;        /* next entry, and where the entry list restarts */
	bool listOn;          /* entries still being consumed */
	uint32_t elapsed, delay;
	SeqPlayer() : states(nullptr), block(nullptr), state(0), anim(0), speed(0), frame(0), frames(0), idx(0), wrap(0), listOn(false), elapsed(0), delay(66) {}
};

#endif
