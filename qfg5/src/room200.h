/*
 * Room200 (the Shapeir market square, panorama 2000): the stall that is closed outside opening hours, ported from Room200.dll (see docs/formats.md).
 * Closed state = time of day before 06:30 or from 18:00; entering it closes the stall's walk regions and shows the closed-stall graphics (200097-200099);
 * leaving it reopens the regions 0x50/0x51 and hides the graphics.
 */
#ifndef QFG5_ROOM200_H
#define QFG5_ROOM200_H

#include <functional>
#include <vector>
#include "hero.h"
#include "inventory.h"
#include "game.h"

class Room200Market {
public:
	Room200Market() : talkCounter(0), _closed(false), _created(false), _conv(0), _bubble(false), _gifts(0) {
		_gfx[0] = _gfx[1] = _gfx[2] = 0;
		_npc[0] = _npc[1] = _npc[2] = _npc[3] = 0;
		_spawned[0] = _spawned[1] = _spawned[2] = _spawned[3] = false;
	}
	void init(Game &game);     /* creates the graphics and applies the initial state */
	void update(Game &game);   /* call every frame: switches the state when the time of day crosses an opening hour */
	/* The room's market NPCs: present only inside opening hours (the originals also test one global flag bit each; those bits are not mapped yet, so `dismiss` stands in for them). */
	void dismiss(Game &game, int index);
	/* The room's shared NPC event handler (0x10006D50) is the "character killed" callback: it sends the NPC command 0x1A (die), sets that NPC's bit in QGGame+0xAC
	   (so it is never spawned again this session) and Says the kill line (killLine). `index` 0..3 = objects 0x24-0x27. The actor is replaced by flying body-part fragments (Game::killActor). */
	struct SayKey {
		int tree, noun, verb, cond;   // message tree id, noun/verb/cond of the QGM key (sequence 1)
	};
	static SayKey killLine(int index);
	void killed(Game &game, int index);   // see above
	static uint32_t killedBit(int index);
	/* The musician's event handler (callback 0x10005CD0). `event` 9 = look, 13 = touch/talk, 14 = verb event with `verb` (the item or action used on her). Says noun 25 with the
	   event's verb and plays her sequences (state 25) through PostCmd1B steps. Verbs 9 and 0x2F (the gifts she thanks with a song) and every verb not handled otherwise (refusal, verb 0x10) are
	   ported; verb 0x61 (the money handling with the hero's inventory and rolls) is not. Returns false if the event is not handled here. */
	bool musicianEvent(Game &game, int event, int verb);
	/* Story state the NPC handlers read (QGGame flag words and a few hero fields); the port has no hero or story engine yet, so the caller sets them. */
	struct Story {
		uint32_t flagsA4, flagsB0, flagsBC, flagsC0, flagsC8, flagsC4, flagsD0, flagsB4, flagsB8, flags98, flagsAC, flagsD4, flagsD8, flags94;
		int roomField8;
		bool shopBusy;        /* [QGGame+0x64]+8: another conversation / shop is active */
		bool soundPlaying;    /* sound 0x18B40 is playing */
		int heroType;         /* QGHeroChar +0x2C: 10, 20 or 25 pick the greeting */
		Story() : flagsA4(0), flagsB0(0), flagsBC(0), flagsC0(0), flagsC8(0), flagsC4(0), flagsD0(0), flagsB4(0), flagsB8(0), flags98(0), flagsAC(0), flagsD4(0), flagsD8(0), flags94(0), roomField8(0), shopBusy(false), soundPlaying(false), heroType(0) {}
	};
	Story story;
	/* The fruit seller's handler (object 0x25, callback 0x10005700; tree 201, noun 23 for looking, nouns 3 and 12-15 for the greeting). Event 9 look, 13 talk (greeting picked from the story flags,
	   `conversationState`), 14 verb: 0x11 (fruit gift), 0x17 (the balloon picture), others refuse (201/1/8/1). Verb 0x61 (haggling / theft) is not ported (returns false). */
	bool jugglerEvent(Game &game, int event, int verb);
	/* The dog's handler (object 0x27 = Wolfie, callback 0x100063F0; tree 203, noun 1). Event 9 look, 13 talk (seven greeting states from the story flags), 14 verbs 0xF / 0x13 / 0x6E (gifts: first-time
	   flag + reward, sound, then the default line noun 1 / verb), 0x61 (hero line, not spoken here) and the refusals 0xC / other (203/1/12 and 203/1/18). `*verb` may be rewritten (0x6E -> 0xB9). */
	Inventory inventory;   /* QGGame+0x60 */
	int savings = 0;       /* QGGame+0x560: the bank account */
	Hero hero;   /* the hero's experience model (QGGame+0x80) */
	bool dogEvent(Game &game, int event, int *verb);
	/* The vendor (object 0x24, noun 8 of tree 202) has no event callback of its own, so her events go to the room's generic handler 0x10003C00: look (event 9, inferred default),
	   verb events of type 0x4F ('use item on her', only during opening hours 06:30-18:00 and while the 0x800000 flag is clear): gifts 9 flower / 0x11 anchovies (first time each: 100 points, flags C4 0x40000 / 0x80000)
	   and 0x12 basket (100 points and UseSkill 0xB1), refusals for item verbs 0xA-0x10 (202/8/verb/0), 0x61 (202/14/8/0x52), 0x34 jewellery and 0x86 shell (open the trade dialog, not ported), anything else 202/8/8/0x2A.
	   `*verb` is the item verb. Returns true when the event was handled. */
	/* The trade dialogs (QGGame slot +0x80 = QGMenuDlg, fed by AddEntry(item, price, count, aux)): which wares are listed. `mode` is the dialog's mode word (0..2). */
	struct TradeEntry {
		int item;
		int price;    /* drachmas each */
		int count;    /* -1 = every one the hero has / unlimited, 1 = a single item */
		int aux;      /* -1 or a message / flag id */
	};
	/* The dialog's confirm button (QGMenuDlg sub_434380): unit price * quantity; buying needs purse + savings (else tree 160 noun 0x74 line, cond 0x6D for several items), gives the item(s)
	   and counts the entry down; selling needs the item. A skill id in `aux` is used (UseSkill), any other aux sets that game flag bit. Returns true when the trade happened. */
	bool confirmTrade(Game &game, TradeEntry &entry, int quantity, bool buying);
	/* Marrak's food stand (0x10009770): fruit 1, 0x18B17 5, pizza 10, 0x18B1A 15, 0x18B18 20 drachmas (unlimited), plus the basket-quest item 0x18B59 for 100 (count 1, aux 0x4A) once
	   flag C8 & 0x100 is set and 98 & 0x400 is not. Dialog mode 1. */
	std::vector<TradeEntry> jugglerWaresList(int *mode);
	/* Called when the original would open a trade dialog (QGGame slot +0x80) with the given wares; the host shows it and calls confirmTrade per purchase. */
	std::function<void(const std::vector<TradeEntry> &, int)> openTrade;
	/* Hero field +0x58C (the player's 'talking' counter): incremented when the juggler starts the balloon-picture line, cleared when it ends. */
	int talkCounter;
	std::vector<TradeEntry> vendorBuyList(int *mode);    /* 0x10009B40: what the vendor sells */
	std::vector<TradeEntry> vendorSellList(int *mode);         /* 0x10009D90: what the hero may sell her (half price, only items owned) */
	std::vector<TradeEntry> dogWaresList(int *mode);           /* 0x10009FD0: Wolfie's wares */
	/* The room's message-line callback (0x10008090, stored in the hero-choice page's +0x54), phase 1 = a line was chosen: records conversation progress flags and says whether the
	   line is selectable (203 conds 48 and 52 never; 53 only with flag C0 bit 0x400). Phase 2 = a closing line (cond 0x4F) was said: sets the 'talked to' bit of the NPC in D0 and returns false. */
	bool lineChosen(int tree, int noun, int verb, int cond);
	/* Phase 1 only decides availability of the hero's choice lines without side effects (steal / lock-pick / thief-sign entries). */
	bool lineDone(int tree, int cond);
	bool vendorEvent(Game &game, int event, int verb = 0);
	int conversationState() const {
		return _conv;
	}
	bool closed() const {
		return _closed;
	}

private:
	void apply(Game &game, bool closed);
	bool _closed, _created;
	int _conv;
	bool _bubble;          /* the note bubble above the musician (room +0x11C): created by the first gift */
	int _gifts;            /* gifts so far (QGGame+0x66C) */
	bool _spawned[4];
	int _gfx[3];
	int _npc[4];   /* actor handles for objects 0x24-0x27 */
};

#endif
