#include "npcseq.h"
#include "game.h"

#include "npcseq_data.inc"

const SeqState *npcSeqStates(int cls) {
	return cls >= 0 && cls < (int)(sizeof kSeqClasses / sizeof kSeqClasses[0]) ? kSeqClasses[cls] : nullptr;
}

int npcSeqClass(uint32_t objId) {
	return objId < sizeof kSeqClassOf / sizeof kSeqClassOf[0] ? kSeqClassOf[objId] : 0;
}

void Game::seqSetAnim(GameActor &a, int anim, int speed, int start) {
	SeqPlayer &p = a.seq;
	p.anim = anim;
	p.speed = speed;
	uint32_t id = a.objId * 100 + anim;
	p.frames = animFrames ? (int)animFrames(id) : 1;
	if (p.frames < 1)
		p.frames = 1;
	p.delay = (animLengthMs && animFrames && p.frames) ? animLengthMs(id) / p.frames : 66;
	if (!p.delay)
		p.delay = 66;
	if (start < 0)
		start = p.frame >= p.frames ? 0 : p.frame;
	if (start >= p.frames)
		start = p.frames - 1;
	p.frame = start;
	p.elapsed = 0;
	a.anim = id;
}

/* Start block `block` of state `state` (sub_43A9A0 / sub_43AA20). */
bool Game::seqStart(int h, int state, int block) {
	if (h < 1 || h > (int)_actors.size())
		return false;
	GameActor &a = _actors[h - 1];
	SeqPlayer &p = a.seq;
	if (!p.states || state < 0 || state >= kSeqStates || !p.states[state].blocks)
		return false;
	if (block < 0 || block >= p.states[state].numBlocks)
		block = p.states[state].numBlocks - 1;
	p.state = state;
	p.block = &p.states[state].blocks[block];
	p.idx = p.wrap = 0;
	p.listOn = p.block->numEntries > 0;
	seqSetAnim(a, p.block->anim, p.block->speed, p.block->start);
	a.seqOn = true;
	a.animStartMs = _clock;
	seqEntries(a, &a.seq.frame);
	return true;
}

void Game::seqSkip(int h) {
	if (h < 1 || h > (int)_actors.size())
		return;
	GameActor &a = _actors[h - 1];
	SeqPlayer &p = a.seq;
	std::function<void(uint32_t, const double[3])> heard, seen;
	heard.swap(soundHook);
	seen.swap(effectHook);
	const size_t struck = strikes.size();
	for (int guard = 0; a.seqOn && p.speed && guard < 4096; guard++) {
		p.frame += p.speed;
		int f = p.frame;
		if (p.listOn)
			seqEntries(a, &f);
		p.frame = f;
		if (p.frame >= p.frames || p.frame < 0) {
			p.frame = p.frame < 0 ? 0 : p.frames - 1;
			p.speed = 0;
		}
	}
	p.elapsed = 0;
	strikes.resize(struck);
	heard.swap(soundHook);
	seen.swap(effectHook);
}

/* sub_4395C0: consume the entries that are due at *frame (it may rewrite *frame). */
void Game::seqEntries(GameActor &a, int *frame) {
	SeqPlayer &p = a.seq;
	int guard = 0;
	int startIdx = p.idx;
	while (p.listOn && guard++ < 64) {
		const SeqBlock *b = p.block;
		if (p.idx >= b->numEntries) {
			p.listOn = false;
			break;
		}
		SeqEntry e = b->entries[p.idx];
		if (p.speed > 0 && e.frame > p.frames)
			e.frame = p.frames;
		if (p.speed < 0 && e.frame > p.frames - 1)
			e.frame = p.frames - 1;
		if (e.frame != *frame) {
			bool ahead = e.frame > *frame, forward = p.speed > 0;
			if (ahead == forward)
				break;      // not reached yet
			// already passed: skip it
		} else {
			bool advanced = false;
			switch (e.op) {
			case 0x3E8:
				p.speed = 0;
				break;
			case 0x3E9:
				p.speed = -p.speed;
				break;
			case 0x3EE:
				a.cycleNextMs = _clock;
				break;
			case 0x3EF:
				a.cycleNextMs = _clock + jitter(a.waitSpec);
				break;
			case 0x3F0:
				*frame = e.args[0] < p.frames ? e.args[0] : p.frames - 1;
				p.frame = *frame;
				p.elapsed = 0;
				break;
			case 0x3F1:
				seqStart((int)(&a - &_actors[0]) + 1, p.state, e.args[0]);
				return;
			case 0x3F6:
				p.delay = e.args[0];
				break;
			case 0x3FE:   // the callback: in an attack, the blow lands here with this much behind it
				strikes.push_back(std::make_pair((int)(&a - &_actors[0]) + 1, e.args[0]));
				break;
			case 0x402:   // the moment a casting animation lets the spell go
				strikes.push_back(std::make_pair((int)(&a - &_actors[0]) + 1, -1));
				break;
			case 0x3FF: {
				int n = e.args[0] > 0 ? e.args[0] : 1;
				if (n > 2)
					n = 2;
				uint32_t id = (uint32_t)e.args[1 + (int)rnd((uint32_t)n)];
				if (soundHook) {
					double o = 0, pos[3] = {0, 0, 0};
					actorPlace((int)(&a - &_actors[0]) + 1, pos, &o);
					soundHook(id, pos);
				}
				break;
			}
			case 0x403: {
				// next entry becomes the restart point; play another animation of the same model
				p.idx++;
				p.wrap = p.idx;
				startIdx = p.idx;
				advanced = true;
				if (p.idx >= b->numEntries)
					p.listOn = false;
				seqSetAnim(a, e.args[0], e.args[1], e.args[2]);
				*frame = p.frame;
				break;
			}
			default:
				break;   // other opcodes (model / character hooks) are not needed by the market NPCs
			}
			if (advanced)
				continue;
		}
		p.idx++;
		if (p.idx >= b->numEntries)
			p.idx = p.wrap;
		if (p.idx == startIdx)
			break;
	}
}

/* sub_438720: advance the playhead of every sequence by `dt` ms. */
void Game::stepSeq(uint32_t dt) {
	for (size_t i = 0; i < _actors.size(); i++) {
		GameActor &a = _actors[i];
		SeqPlayer &p = a.seq;
		if (!a.objId || !a.seqOn || p.speed == 0)
			continue;
		uint32_t left = dt;
		int guard = 0;
		while (p.speed != 0 && guard++ < 256) {
			uint32_t need = p.delay > p.elapsed ? p.delay - p.elapsed : 0;
			if (left < need) {
				p.elapsed += left;
				break;
			}
			left -= need;
			p.frame += p.speed;
			p.elapsed = 0;
			int f = p.frame;
			if (p.listOn)
				seqEntries(a, &f);
			p.frame = f;
			if (p.frame >= p.frames) {
				p.frame = p.frames - 1;
				p.speed = 0;
			}
			if (p.frame < 0) {
				p.frame = 0;
				p.speed = 0;
			}
			if (p.speed == 0 && a.seqWaiting) {
				a.seqWaiting->time = ST_DONE;
				a.seqWaiting = nullptr;
			}
		}
	}
}
