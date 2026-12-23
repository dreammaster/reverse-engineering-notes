#include "ultima6/talk.h"

#include "files/converse.h"
#include "ultima6/combat.h"
#include "ultima6/session.h"
#include "ultima6/stats_view.h"

#include <algorithm>
#include <cstring>

namespace Ultima6 {
namespace Ultima6 {

// Offsets into ObjList::globals (objlist +0x1BF1 on)
enum {
	G_QUEST = 0x1BF1 - 0x1BF1,
	G_KARMA = 0x1BF9 - 0x1BF1,
	G_GARGISH = 0x1C5F - 0x1BF1,
	G_GENDER = 0x1C71 - 0x1BF1
};

Talk::Talk(World &world, TextWindow &scroll, BorlandRandom &rng, const GameClock &gameClock, int actor)
	: _world(world), _scroll(scroll), _rng(rng), _clock(gameClock), _actor(actor), _portrait(actor) {
}

bool Talk::load(Bytes &script) const {
	ConverseScript s;
	if (!_world.script(_actor, s))
		return false;
	script = s.bytes();
	return true;
}

bool Talk::canTalk(const World &world, int actor) {
	ConverseScript s;
	return world.script(actor, s);
}

std::string Talk::_nameOfActor(int actor) const {
	ConverseScript s;
	if (!_world.script(actor, s))
		return "";
	std::string n = s.name();
	std::replace(n.begin(), n.end(), '_', '.');
	return n;
}

bool Talk::start() {
	Bytes script;
	if (!load(script))
		return false;
	_conv.reset(new Conversation(script, _actor, *this));
	const ObjList &a = _world.actors;
	_conv->setVar(Conversation::VAR_SEX, a.globals[G_GENDER]);
	_conv->setVar(Conversation::VAR_KARMA, a.globals[G_KARMA]);
	_conv->setVar(Conversation::VAR_GARGF, a.globals[G_GARGISH]);
	_conv->setVar(Conversation::VAR_PARTYLIVE, a.partySize > 0 ? a.partySize - 1 : 0);
	_conv->setVar(Conversation::VAR_PARTYALL, a.partySize > 0 ? a.partySize - 1 : 0);
	if (_world.game == GameId::SavageEmpire) // sub_1F79E: variable 0x17 is 0 for a person of the first 0x40 and else 1 to 8 by the kind of creature; 0x18 is the party's size less one
		_conv->setVar(Conversation::VAR_PARTYLIVE, _actor >= 0x40 ? ((_actor - 0x40) & 7) + 1 : 0);
	_conv->setVar(Conversation::VAR_HP, a.hp[1]);
	_conv->setSVar(Conversation::VAR_PARTYLIVE, _nameOfActor(_actor)); // slot 0x17 doubles as the speaker's name
	_conv->setSVar(0x19, playerName());
	_conv->setVar(Conversation::VAR_QUESTF, a.globals[G_QUEST]);
	_conv->setVar(Conversation::VAR_WORKTYPE, a.worktype[_actor]);
	// the rest of the variables talk_to (sub_1EA97) sets, from the member who speaks: dexterity, day, experience, hour, intelligence, month, strength and year
	{
		Combat stats(_world, _rng, _scroll);
		_conv->setVar(0x0A, stats.adjustedDexterity(1));
		_conv->setVar(0x0D, _clock.day);
		_conv->setVar(0x0E, a.exp[1]);
		_conv->setVar(0x11, _clock.hour);
		_conv->setVar(0x12, stats.adjustedIntelligence(1));
		_conv->setVar(0x16, _clock.month);
		_conv->setVar(0x1C, stats.adjustedStrength(1));
		_conv->setVar(0x22, _clock.year);
	}
	advance();
	return true;
}

void Talk::advance() {
	if (_blue && _coloured) { // what was waited for has been given: back to the normal colour
		_scroll.print(std::string(1, (char)TextWindow::MARK_NORMAL));
		_blue = false;
	}
	_state = _conv->run();
	if (_coloured && !_blue && (_state == Conversation::NEED_CHAR || _state == Conversation::NEED_LINE)) { // the single character is typed in blue too
		_scroll.print(std::string(1, (char)TextWindow::MARK_ALT));
		_blue = true;
	}
}

bool Talk::key(int k) {
	if (!_conv)
		return false;
	switch (_state) {
	case Conversation::NEED_KEY:
		_conv->giveKey();
		advance();
		break;
	case Conversation::NEED_CHAR: {
		const std::string &ok = _conv->allowed();
		if (k >= 32 && k < 127 && (ok.empty() || ok.find((char)k) != std::string::npos || ok.find((char)std::toupper(k)) != std::string::npos ||
								   ok.find((char)std::tolower(k)) != std::string::npos)) {
			_scroll.print(std::string(1, (char)k));
			_conv->giveChar(k);
			advance();
		}
		break;
	}
	case Conversation::NEED_LINE:
		if (k == KEY_ENTER) {
			std::string line = _typed;
			_typed.clear();
			_conv->giveLine(line);
			advance();
		} else if (k == KEY_BACKSPACE) {
			if (!_typed.empty()) {
				_typed.erase(_typed.size() - 1);
				_scroll.print("\b");
			}
		} else if (k >= 32 && k < 127 && _typed.size() < 30) {
			_typed += (char)k;
			_scroll.print(std::string(1, (char)k));
		}
		break;
	case Conversation::ENDED:
		break;
	}
	return _state != Conversation::ENDED;
}

// ---- ConversationHost ----

void Talk::print(const std::string &text) {
	if (_coloured && _scroll.lines().size() == 1 && _scroll.lines()[0].empty()) { // the conversation window of Savage Empire starts at its first row ("You see ..." is printed without a line end before it)
		size_t from = text.find_first_not_of('\n');
		if (from != std::string::npos)
			printPage(text.substr(from));
		return;
	}
	printPage(text);
}

// a page break of the script ('*', the last character of what the interpreter hands over): the originals show their "more" mark there, not a star
void Talk::printPage(const std::string &text) {
	if (!text.empty() && text.back() == '*')
		_scroll.print(text.substr(0, text.size() - 1) + (char)TextWindow::MARK_MORE);
	else
		_scroll.print(text);
}

// the prompt of Savage Empire (sub_21998 F7: "\nYou say:" in colour byte_41F50, blue); the other games' is the interpreter's own
void Talk::printPrompt() {
	if (!_coloured) {
		_scroll.print("\nyou say:");
		return;
	}
	_scroll.print("\n");
	_scroll.print(std::string(1, (char)TextWindow::MARK_ALT));
	_blue = true;
	_scroll.print("You say:");
}

std::string Talk::playerName() {
	return (const char *)_world.actors.partyNames[0];
}

std::string Talk::genderTitle() {
	return _world.actors.globals[G_GENDER] ? "milady" : "milord";
}

// APPROX(8): not the original's exact behaviour, see docs/approximations.md
std::string Talk::timeOfDay() {
	return _clock.hour < 12 ? "morning" : _clock.hour < 18 ? "afternoon" : "evening";
}

int Talk::roll(int lo, int hi) {
	return lo + _rng.next() % (hi - lo + 1);
}

std::string Talk::scriptName(int npc) {
	return _nameOfActor(npc);
}

int Talk::rosterIndex(int actor) const {
	const ObjList &a = _world.actors;
	for (int i = 0; i < a.partySize; ++i)
		if (a.partyRoster[i] == actor)
			return i;
	return -1;
}

std::string Talk::partyName(int npc, bool &in) {
	int i = rosterIndex(npc);
	in = i >= 0;
	if (i < 0 || i >= ObjList::PARTY_NAMES)
		return "";
	return (const char *)_world.actors.partyNames[i];
}

int Talk::talkFlags(int npc) {
	return npc >= 0 && npc < ObjList::ACTORS ? _world.actors.talkFlags[npc] : 0;
}

void Talk::setTalkFlags(int npc, int flags) {
	if (npc >= 0 && npc < ObjList::ACTORS)
		_world.actors.talkFlags[npc] = (uint8_t)flags;
}

// conv_read_value 0xC6: of the party (status 0x80), near (member_near), and neither dead (0x10), asleep (4) nor paralysed (2)
bool Talk::inParty(int npc) {
	if (npc < 0 || npc >= ObjList::ACTORS)
		return false;
	const uint8_t st = _world.actors.status[npc];
	return (st & 0x80) && npcNearby(npc) && !(st & 0x16);
}

int Talk::partyMember(int index) {
	const ObjList &a = _world.actors;
	return index >= 0 && index < a.partySize ? a.partyRoster[index] : 0;
}

// APPROX(33): not the original's exact behaviour, see docs/approximations.md
int Talk::joinParty(int npc) {
	return _world.joinParty(npc);
}

int Talk::leaveParty(int npc) {
	ObjList &a = _world.actors;
	int i = rosterIndex(npc);
	if (i < 0)
		return 2;
	for (int j = i; j + 1 < a.partySize; ++j) {
		a.partyRoster[j] = a.partyRoster[j + 1];
		std::memcpy(a.partyNames[j], a.partyNames[j + 1], ObjList::NAME_SIZE);
	}
	--a.partySize;
	a.status[npc] &= ~0x80;
	return 0;
}

bool Talk::npcNearby(int npc) {
	if (onNearby)
		return onNearby(npc);
	int a = _world.actorObject(_actor), b = _world.actorObject(npc);
	if (a < 0 || b < 0)
		return false;
	const World::Obj &p = _world.objects[a], &q = _world.objects[b];
	return p.z == q.z && std::abs(p.x - q.x) < 6 && std::abs(p.y - q.y) < 6;
}

bool Talk::wounded(int npc) {
	return npc >= 0 && npc < ObjList::ACTORS && _world.actors.hp[npc] < ActorStats::maxHealth(_world, npc);
}

bool Talk::poisoned(int npc) {
	return npc >= 0 && npc < ObjList::ACTORS && (_world.actors.status[npc] & 0x08);
}

void Talk::heal(int npc) {
	if (npc >= 0 && npc < ObjList::ACTORS)
		_world.actors.hp[npc] = (uint8_t)ActorStats::maxHealth(_world, npc);
}

void Talk::cure(int npc) {
	if (npc >= 0 && npc < ObjList::ACTORS)
		_world.actors.status[npc] &= ~0x08;
}

void Talk::resurrect(int actor) {
	_world.resurrect(actor);
}

void Talk::setWorktype(int npc, int worktype) {
	if (npc >= 0 && npc < ObjList::ACTORS)
		_world.actors.worktype[npc] = (uint8_t)worktype;
}

int Talk::adjustStat(int npc, int stat, int delta) {
	if (npc < 0 || npc >= ObjList::ACTORS)
		return 0;
	ObjList &a = _world.actors;
	switch (stat) {
	case 0:
		a.exp[npc] = (uint16_t)(a.exp[npc] + delta);
		return a.exp[npc];
	case 1:
		a.level[npc] = (uint8_t)(a.level[npc] + delta);
		return a.level[npc];
	case 2:
		a.strength[npc] = (uint8_t)(a.strength[npc] + delta);
		return a.strength[npc];
	case 3:
		a.intelligence[npc] = (uint8_t)(a.intelligence[npc] + delta);
		return a.intelligence[npc];
	default:
		a.dexterity[npc] = (uint8_t)(a.dexterity[npc] + delta);
		return a.dexterity[npc];
	}
}

// sub_21B03: walks the one chain of a holder, which has what is in its containers after each container (checked against GAME.EXE with a pack of containers)
bool Talk::hasObject(int npc, int obj, int quality, bool checkQuality) {
	std::vector<int> inv;
	_world.inventory(npc, inv, true);
	for (int i : inv) {
		const World::Obj &o = _world.objects[i];
		if (o.type == obj && (!checkQuality || o.quality == quality))
			return true;
	}
	return false;
}

// sub_1B9ED: the same, adding up the quantities
int Talk::countObject(int npc, int obj) {
	std::vector<int> inv;
	_world.inventory(npc, inv, true);
	int n = 0;
	for (int i : inv)
		if (_world.objects[i].type == obj)
			n += _world.quantityOf(_world.objects[i]);
	return n;
}

void Talk::newObject(int npc, int obj, int quality, int quantity) {
	_world.addToInventory(npc, obj, quality, quantity);
}

void Talk::deleteObject(int npc, int obj, int quality, int quantity) {
	_world.removeFromInventory(npc, obj, quality, quantity);
}

// conv_execute_command 0xC9: the thing is found (sub_21B03) in what `from` holds and moved (sub_1B59D, location 0x10) into what `to` holds as it is: its quantity, its quality and what is inside it go with it
void Talk::giveObject(int obj, int quality, int from, int to) {
	std::vector<int> inv;
	_world.inventory(from, inv, true);
	for (int i : inv) {
		World::Obj &o = _world.objects[i];
		if (o.type != obj || (quality != 0 && o.quality != quality))
			continue;
		o.status = (uint8_t)((o.status & ~ObjRecord::LOCATION_MASK) | ObjRecord::IN_INVENTORY);
		o.parent = to;
		return;
	}
}

int Talk::whoHasObject(int obj, int quality) {
	const ObjList &a = _world.actors;
	for (int i = 0; i < a.partySize; ++i)
		if (hasObject(a.partyRoster[i], obj, quality, quality != 0))
			return a.partyRoster[i];
	return -1;
}

// conv_read_value case 0x9A: strength * 200 less ten times what is carried (sub_1DA30 / sub_1D998), or 0
int Talk::maxCarry(int npc) {
	if (npc < 0 || npc >= ObjList::ACTORS)
		return 0;
	int most = _world.actors.strength[npc] * 200, have = _world.carriedWeight(npc) * 10;
	return most > have ? most - have : 0;
}

// case 0x9B: quantity times the block 3 weight; ten times that unless the type is one of the nine reduced ones (gold and reagents)
int Talk::objectWeight(int obj, int quantity) {
	int w = _world.flags.block3[obj & (TileFlags::BLOCK3 - 1)] * quantity;
	bool reduced = obj == 0x58 || (obj >= 0x41 && obj <= 0x48);
	return reduced ? w : w * 10;
}

bool Talk::horsed(int npc) {
	int k = _world.actorObject(npc);
	return k >= 0 && _world.objects[k].type == 0x1AF; // a horse with rider (type 431)
}

void Talk::mount(int npc) {
	if (onMount)
		onMount(npc);
}

void Talk::addKarma(int n) {
	uint8_t &k = _world.actors.globals[G_KARMA];
	k = (uint8_t)std::min(99, k + n);
}

void Talk::subtractKarma(int n) {
	uint8_t &k = _world.actors.globals[G_KARMA];
	k = (uint8_t)std::max(0, k - n);
}

void Talk::sleep() {
	if (onSleep)
		onSleep();
}

void Talk::event(int n) {
	if (onEvent)
		onEvent(n);
}

void Talk::moveObjectTo(int obj, int actor) {
	if (onMoveObject)
		onMoveObject(obj, actor);
}

} // namespace Ultima6
} // namespace Ultima6
