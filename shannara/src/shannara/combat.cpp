// Combat. start_encounter? and the combat engine around it (combat_loop?, the per-combatant rules, the fifteen encounter hooks) are translated mechanically
// (tools/gen_combat.py, game_out/gen_combat.cpp). Here are the services that code calls: the random generator, the clock (the loop's own "now" is a round counter, so no
// real time is needed), keys fed by the front end, and a guard that ends a fight nobody finishes.
#include "shannara/game.h"
#include <cctype>
#include <cstdio>
#include <string>
#include <cstdlib>

namespace Shannara {

#ifdef SHANNARA_GEN_COMBAT
uint32_t combat_hook_notify_(Game &g, uint32_t eax, uint32_t argp);
uint32_t combat_draw_anim_frame_(Game &g, uint32_t eax, uint32_t argp);
uint32_t combat_do_defend_(Game &g, uint32_t eax, uint32_t argp);
#endif

#ifdef SHANNARA_GEN_COMBAT
uint32_t start_encounter_(Game &g, uint32_t eax, uint32_t argp);
uint32_t sub_13AC4(Game &g, uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t argp);
uint32_t combat_help_menu_(Game &g, uint32_t argp);
uint32_t help_menu_(Game &g, uint32_t argp);
uint32_t sub_1F554(Game &g, uint32_t ecx, uint32_t argp);
#endif

uint32_t Game::start_encounter_(uint32_t eax, uint32_t s) {
	(void)s;
#ifdef SHANNARA_GEN_COMBAT
	_fightSteps = 0;
	inFight = true;
	restoreWanted = false;
	fightsStarted++;
	lastFight = eax;
	const uint32_t oldKey = autoKey;
	if (!combatHost && !autoKey && combatKeys.empty())
		autoKey = 'a';              // nobody can press anything: the hero keeps attacking
	if (combatHost)
		combatHost->begin();
	speakQueued();                                   // (what led to the fight is heard first)
	uint32_t r = Shannara::start_encounter_(*this, eax, 0);
	if (combatHost)
		combatHost->end();
	autoKey = oldKey;
	combatKeys.clear();
	inFight = false;
	return r;
#else
	(void)eax;
	return 0;
#endif
}

// rand: 0..32767
uint32_t Game::rand_(uint32_t, uint32_t) {
	_randCalls++;
	_combatRand = _combatRand * 1103515245u + 12345u;
	return (_combatRand >> 16) & 0x7FFF;      // (the C library's rand: the callers take the remainder themselves)
}

// msleep: waits eax milliseconds; counts the waits and, past the limit, kills the party so that the loop ends
uint32_t Game::msleep(uint32_t eax, uint32_t, uint32_t) {
	_clockMs += eax;
	if (combatHost)
		combatHost->pump(eax);
	if (getenv("SHANNARA_TRACE_FIGHT") && _fightSteps % 2000 == 0)
	{
		fprintf(stderr, "msleep %u (rand %u, keys asked %u):", _fightSteps, _randCalls, _eventCalls);
		for (uint32_t i = 0; i < 23; i++)
			if (uint32_t cb = rd32(0xCCA44u + 4 * i)) {
				fprintf(stderr, " [id %u side %u hp %u anim %u next %u hit %u dodge %u pow %u tgt %X]", rd16(cb), rd16(cb + 0x38), rd16(cb + 0x3A), rd16(cb + 0x40), rd32(cb + 0x46), rd16(cb + 0xA), rd16(cb + 0xC), rd16(cb + 0xE), rd32(cb + 0x4E));
				if (uint32_t rec = rd32(cb + 0x1A))
					fprintf(stderr, " {rec %X type %X frames %d impact %d res %d frame %d}", rec, rd16(rec), (int16_t)rd16(rec + 4), (int16_t)rd16(rec + 6), rd32(rec + 8), (int16_t)rd16(rec + 16));
			}
		fprintf(stderr, "\n");
	}
	// A fight goes on as long as the player lets it, and every frame of it calls placeholder services: the budget that ends a command which waits for
	// something that cannot come (Game::stub) is per wait here, not per command
	if (inFight && _fightSteps < fightStepLimit)
		_stubBudget = 200000;
	if (++_fightSteps > fightStepLimit) {
		for (uint32_t i = 0; i < 23; i++) {
			uint32_t c = rd32(0xCCA44u + 4 * i);
			if (c && rd16(c + 0x38) == 0)
				wr16(c + 0x3A, 0);
		}
	}
	return 0;
}

uint32_t Game::get_clock(uint32_t, uint32_t) {
	_clockMs += 10;                 // (every look at the clock lets a little time pass: the waits for a key time out)
	return _clockMs;
}

// get_event(mask, record): the keys the front end queued for the fight, then nothing
uint32_t Game::get_event(uint32_t eax, uint32_t edx, uint32_t) {
	if (onMap() && eax == 8)
		return 1;         // (the map's loops wait for the mouse button to be let go; 8 is that event's mask)
	_eventCalls++;
	if (combatHost)
		combatHost->pump(0);
	uint32_t k = eax == 7 ? 0 : autoKey;       // (7: flush_events?, which reads until nothing is left)
	if (!combatKeys.empty()) {
		k = combatKeys.front();
		combatKeys.erase(combatKeys.begin());
	}
	if (!k)
		return 0;
	if (k & 0x80000000u) {          // the event record: kind 4 = a click, x at +4 and y at +8 ...
		wr32(edx, 4);
		wr32(edx + 4, (k >> 12) & 0xFFF);
		wr32(edx + 8, k & 0xFFF);
		wr32(edx + 12, 0);
	} else {                        // ... kind 1 = a key, the key at +12
		wr32(edx, 1);
		wr32(edx + 12, k);
	}
	return 1;
}

// new_pointer(handle, size): a zeroed block of the game's memory (a bump allocator over an unused range; nothing is ever given back)
uint32_t Game::new_pointer(uint32_t, uint32_t ecx, uint32_t) {
	uint32_t p = _heapTop;
	_heapTop += (ecx + 15u) & ~15u;
	for (uint32_t i = 0; i < ecx; i += 4)
		wr32(p + i, 0);
	return p;
}

uint32_t Game::kill_pointer(uint32_t, uint32_t) {
	return 0;
}

// The animations of a fight. The engine only keeps the file and the frame number; the front end decodes and draws (CombatHost::video).
// sub_8447C(player state, file name) opens an FLC (0 = opened, the frame count in the state's word +6), sub_84688 steps to the next frame, sub_84590 closes it.
std::string Game::readName(uint32_t addr) {
	std::string name;
	for (uint32_t i = 0; i < 64 && rd8(addr + i); i++)
		name += (char)rd8(addr + i);
	return name;
}

uint32_t Game::sub_8447C(uint32_t eax, uint32_t edx, uint32_t) {
	Anim &a = _flics[eax];
	a.file = readName(edx);
	a.frame = 0;
	uint32_t frames = animFrames ? animFrames(a.file) : 0;
	wr16(eax + 6, frames ? frames : 8);
	return 0;
}

uint32_t Game::sub_84688(uint32_t eax, uint32_t, uint32_t) {
	std::map<uint32_t, Anim>::iterator it = _flics.find(eax);
	if (it != _flics.end())
		it->second.frame++;
	return 0;
}

uint32_t Game::sub_84590(uint32_t eax, uint32_t) {
	_flics.erase(eax);
	return 0;
}

uint32_t Game::drawFlic(uint32_t state, uint32_t rect) {
	std::map<uint32_t, Anim>::iterator it = _flics.find(state);
	if (it != _flics.end() && combatHost)
		combatHost->video(it->second.file, it->second.frame, (int16_t)rd16(rect), (int16_t)rd16(rect + 2), (int16_t)rd16(rect + 4), (int16_t)rd16(rect + 6));
	return 0;
}

std::string Game::readText(uint32_t addr) {
	std::string text;
	for (uint32_t i = 0; addr && i < 4000 && rd8(addr + i); i++)
		text += (char)rd8(addr + i);
	return text;
}

uint32_t Game::choose(uint32_t title, uint32_t list) {
	std::vector<std::string> items;
	for (uint32_t i = 0; list && i < 16; i++) {
		const uint32_t p = rd32(list + 4 * i);
		if (!p || !rd8(p))
			break;
		std::string item = readText(p);
		if (!item.empty() && item[0] == '~')        // the original's mark for a left aligned button
			item.erase(0, 1);
		items.push_back(item);
	}
	if (items.empty()) {              // no list: the plain yes / no
		items.push_back("Yes");
		items.push_back("No");
	}
	// (the original leaves the help menu for the tutorial by a long jump: here the menu is answered with its way out)
	int k = chooser && hostRequest != kTutorial ? chooser(readText(load_string_(title, 0, 0)), items) : 0;
	return k >= 1 && k <= (int)items.size() ? (uint32_t)k : (uint32_t)items.size();
}

uint32_t Game::load_game_(uint32_t eax, uint32_t) {
	if (eax == 3) {
		if (undoLoad)
			undoLoad();
	} else
		hostRequest = eax == 1 ? kRestart : kRestore;
	return 1;
}

uint32_t Game::save_game_(uint32_t, uint32_t, uint32_t) {
	hostRequest = kSave;
	return 1;
}

uint32_t Game::sub_254F4(uint32_t) {
	hostRequest = kQuit;
	return 0;
}

// The conversations and printed text of a command are queued for the front end to show when it is over. What stops in the middle of a command (a
// fight, the game-over question) has to have them shown first, as the original, which shows each as it comes, does.
// sub_15C24: what some monsters' fights do at their turns (the encounter hooks call it with the combatant and the event).
uint32_t Game::sub_15C24(uint32_t eax, uint32_t edx, uint32_t) {
#ifdef SHANNARA_GEN_COMBAT
	const uint32_t who = eax;
	const int what = (int16_t)edx;
	const bool special = who == 0xACB5C;
	if (special && what == 9) {
		bool act = true;
		if ((int16_t)rd16(who + 0x18) == 4) {
			if (rd16(0xA81A4) == 0) {
				show_dialog_(0xC28, 0, 0);
				wr16(who + 0x18, 1);
				act = false;
			} else
				wr32(who + 4, 0xA8D8C);
		} else
			wr32(who + 4, 0xA8CF0);
		if (act) {
			Shannara::combat_hook_notify_(*this, who, 0);
			Shannara::combat_draw_anim_frame_(*this, who, 0);
		}
	}
	if (special && what == 5 && (int16_t)rd16(who + 0x18) == 4)
		wr16(0xA81A4, rd16(0xA81A4) + 1);
	if (special && what == 10 && (int16_t)rd16(who + 0x40) == 1 && (int16_t)rd16(who + 0x18) == 4) {
		wr16(who + 0x3A, (uint16_t)((int16_t)rd16(who + 0x3A) / 3));
		wr32(who + 4, 0xA8CF0);
		Shannara::combat_do_defend_(*this, who, 0);
		Shannara::combat_draw_anim_frame_(*this, who, 0);
		wr16(who + 0x18, 3);
	}
#else
	(void)edx;
#endif
	return eax;
}

void Game::speakQueued() {
	if (!combatHost)
		return;
	if (!textAfterDialogs().empty()) {
		Dialog told;
		told.id = 0xFFFF;                        // no spoken line: only the text before it
		told.flags = 0;
		queueDialog(told);
	}
	if (_dialogs.empty())
		return;
	const std::vector<Dialog> lines = _dialogs;
	_dialogs.clear();
	conversed = true;
	combatHost->say(lines);
}

uint32_t Game::gameOver(uint32_t eax) {
#ifdef SHANNARA_GEN_COMBAT
	static const HostRequest what[4] = {kRestart, kRestore, kUndo, kQuit};
	if (hostRequest != kNoRequest)        // (the fight's own question already settled it: the original never gets here then)
		return eax;
	const uint32_t save = sp;
	speakQueued();
	gameOverShown = true;
	const uint32_t k = Shannara::sub_1F554(*this, 0, 0);       // its question
	gameOverShown = false;
	sp = save;
	if (k >= 1 && k <= 4)
		hostRequest = what[k - 1];
#endif
	return eax;
}

uint32_t Game::showHelp(uint32_t id) {
	std::string text = readText(load_string_(id, 0, 0));
	size_t at = 0;                              // a page starts with its layout, "x, y, width, "
	for (int n = 0; n < 3; n++) {
		size_t i = at;
		while (i < text.size() && isdigit((unsigned char)text[i]))
			i++;
		if (i == at || i >= text.size() || text[i] != ',')
			break;
		at = i + 1;
		while (at < text.size() && text[at] == ' ')
			at++;
	}
	if (chooser)
		chooser(text.substr(at), std::vector<std::string>(1, "OK"));
	return 0;
}

// set_offsets?(x, y) / load_pic / display_pic as the combat screen uses them
uint32_t Game::set_offsets_(uint32_t eax, uint32_t edx, uint32_t) {
	_cbX = (int16_t)eax;
	_cbY = (int16_t)edx;
	return 0;
}

uint32_t Game::display_pic(uint32_t, uint32_t) {
	if (inFight && combatHost)
		combatHost->picture(_cbPic, _cbX, _cbY);
	return 0;
}

// gxSaveColors(0, color): the colour of the rectangles that follow
uint32_t Game::gxSaveColors(uint32_t, uint32_t edx, uint32_t) {
	_cbColor = edx & 0xFF;
	return 0;
}

// gxDirtyDisplay(x1, y1, x2, y2, mode): mode 2 fills, mode 1 outlines
uint32_t Game::gxDirtyDisplay(uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t s) {
	if (combatHost)
		combatHost->rect((int16_t)eax, (int16_t)edx, (int16_t)ebx, (int16_t)ecx, (int)_cbColor, rd32(s) == 2);
	return 0;
}

// send_event?(kind) goes to the handlers at once: during a fight sub_13AC4 (0x10 = set the screen up, 0x20 and 0x40 = draw it);
// 0x1000 (Help, H, F1) is the help menu of the screen that is up
uint32_t Game::send_event_(uint32_t eax, uint32_t, uint32_t, uint32_t, uint32_t) {
#ifdef SHANNARA_GEN_COMBAT
	uint32_t save = sp;
	if (onMap() && eax != 0x1000)
		mapEvent(eax, 0);
	else if (eax == 0x1000) {
		if (inFight)
			Shannara::combat_help_menu_(*this, 0);
		else
			Shannara::help_menu_(*this, 0);
	} else if (inFight)
		Shannara::sub_13AC4(*this, eax, 0, 0, 0);
	sp = save;
#else
	(void)eax;
#endif
	return 0;
}

// q_open(file name): the Q video of a monster's animation (its frame count goes to _qHeader + 0xA), q_load the next frame
uint32_t Game::q_open(uint32_t eax, uint32_t, uint32_t) {
	_qAnim.file = readName(eax);
	_qAnim.frame = 0;
	uint32_t frames = animFrames ? animFrames(_qAnim.file) : 0;
	wr16(0xE85CAu, frames ? frames : 8);
	return 0;
}

uint32_t Game::q_load(uint32_t) {
	_qAnim.frame++;
	return 0;
}

uint32_t Game::q_close(uint32_t) {
	_qAnim = Anim();
	return 0;
}

uint32_t Game::sub_850DC(uint32_t, uint32_t ebx, uint32_t) {
	if (!_qAnim.file.empty() && combatHost)
		combatHost->video(_qAnim.file, _qAnim.frame, (int16_t)rd16(ebx), (int16_t)rd16(ebx + 2), (int16_t)rd16(ebx + 4), (int16_t)rd16(ebx + 6));
	return 0;
}

} // namespace Shannara
