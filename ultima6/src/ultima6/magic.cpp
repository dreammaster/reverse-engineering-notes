#include "ultima6/magic.h"

#include <algorithm>

namespace Ultima6 {
namespace Ultima6 {

#include "ultima6/spell_table.inc"

static const int REAGENT_TYPE[8] = {69, 70, 65, 66, 71, 67, 68, 72};
static const char *const REAGENT_NAME[8] = {"mandrake root", "nightshade", "black pearl", "blood moss", "spider silk", "garlic", "ginseng", "sulfurous ash"};

const Magic::SpellInfo *Magic::find(int circle, const std::string &invocation) {
	for (const SpellInfo &s : SPELLS)
		if (s.circle == circle && invocation == s.invocation)
			return &s;
	return nullptr;
}

const Magic::SpellInfo *Magic::byIndex(int index) {
	for (const SpellInfo &s : SPELLS)
		if (s.index() == index)
			return &s;
	return nullptr;
}

bool Magic::bookHas(int caster, int spellIndex) {
	std::vector<int> inv;
	_world.inventory(caster, inv, true);
	bool any = false;
	for (int i : inv) {
		const World::Obj &o = _world.objects[i];
		if (o.type == SPELL && (o.quality == ALL_SPELLS || o.quality == spellIndex))
			any = true;
	}
	return any;
}


bool Magic::checkSpells(int caster) {
	std::vector<int> inv;
	_world.inventory(caster, inv, true);
	for (int i : inv)
		if (_world.objects[i].type == SPELL)
			return true;
	_scroll.print("No spells in the spellbook!\n");
	return false;
}

static const char *const WORDS[26] = {"An", "Bet", "Corp", "Des", "Ex", "Flam", "Grav", "Hur", "In", "Jux", "Kal", "Lor", "Mani",
									  "Nox", "Ort", "Por", "Quas", "Rel", "Sanct", "Tym", "Uus", "Vas", "Wis", "Xen", "Ylem", "Zu"}; // ds:0BF0 table

bool Magic::findBooks(int caster, int *books) {
	// check_spellbook: the readied books among what the caster holds (status & 0x18 == 0x18, type 57); the first two count
	std::vector<int> inv;
	_world.inventory(caster, inv, false);
	int found[2] = {-1, -1};
	for (int i : inv)
		if (_world.objects[i].type == SPELLBOOK && _world.objects[i].location() == ObjRecord::READIED) {
			if (found[0] < 0)
				found[0] = i;
			else if (found[1] < 0)
				found[1] = i;
		}
	if (books) {
		books[0] = found[0];
		books[1] = found[1];
	}
	return found[0] >= 0;
}

bool Magic::checkBook(int caster, int *books) {
	if (findBooks(caster, books))
		return true;
	_scroll.print("No spellbook is readied.\n");
	return false;
}

// the spells inside a book (what lies in it, in the order of the objects)
static void spellsOf(const World &w, int book, std::vector<int> &out) {
	out.clear();
	for (size_t i = 0; i < w.objects.size(); ++i) {
		const World::Obj &o = w.objects[i];
		if (!o.deleted && o.location() == ObjRecord::IN_CONTAINER && o.parent == book && o.type == Magic::SPELL)
			out.push_back((int)i);
	}
}

// sub_213E1
void Magic::buildView(BookView &v) {
	for (uint16_t &m : v.masks)
		m = 0;
	bool all = false;
	std::vector<int> kids;
	for (int b = 0; b < 2; ++b) {
		if (v.book[b] < 0)
			continue;
		int first = 0; // var_C: the first spell this book adds
		spellsOf(_world, v.book[b], kids);
		for (int k : kids) {
			int q = _world.objects[k].quality;
			if (q == ALL_SPELLS) {
				all = true;
				break;
			}
			if (!(v.masks[q >> 4] >> (q & 15) & 1)) {
				if (!first)
					first = q;
				v.masks[q >> 4] = (uint16_t)(v.masks[q >> 4] | 1 << (q & 15));
			}
		}
		// a book whose chosen spell is still 0 and which has no spell 0 chooses the first it adds
		World::Obj &bo = _world.objects[v.book[b]];
		if (bo.quality == 0) {
			bool has0 = false;
			for (int k : kids)
				has0 |= _world.objects[k].quality == 0;
			if (!has0)
				bo.quality = (uint8_t)first;
		}
	}
	for (uint16_t &m : v.masks)
		m = (uint16_t)((all ? 0xFFFF : m) & 0x3FF);
	v.selected = v.book[0] >= 0 || v.book[1] >= 0 ? _world.objects[v.book[0] >= 0 ? v.book[0] : v.book[1]].quality : 0;
	// the page that holds the chosen spell: the first page of its circle, or the second if it is the ninth or tenth
	v.skip = 0xFF;
	int seen = 0, circle = v.selected / 16;
	for (int c = 0; c <= circle; ++c)
		for (int a = 0; a < 16; ++a) {
			if (!(v.masks[c] >> a & 1))
				continue;
			if (c == circle) {
				if (v.skip == 0xFF)
					v.skip = seen;
				if (c * 16 + a == v.selected) {
					if (v.skip + 8 <= seen)
						v.skip += 8;
					c = 8; // (jumps out of both loops)
					break;
				}
			}
			++seen;
		}
}

int Magic::reagentCount(int caster, int spellIndex) const {
	const SpellInfo *s = byIndex(spellIndex);
	if (!s)
		return 0;
	int mask = s->reagents;
	if (!mask && spellIndex != 7 && spellIndex != 0x70)
		return 0;
	int best = 99;
	std::vector<int> inv;
	_world.inventory(caster, inv, false);
	for (int b = 0; b < 8; ++b) {
		if (!(mask >> b & 1))
			continue;
		int sum = 0; // sub_2137E: the quantities of what the caster holds of the reagent whose quality is 0
		for (int i : inv) {
			const World::Obj &o = _world.objects[i];
			if (o.type == REAGENT_TYPE[b] && o.quality == 0)
				sum += o.quantity;
		}
		best = std::min(best, sum);
	}
	if (spellIndex == 7 || spellIndex == 0x70)
		best = 1;
	return best;
}

// sub_21833 (the drawing is the view's)
void Magic::layoutView(BookView &v, int caster) {
	for (int &f : v.flags)
		f = 255;
	int lastC = -1, lastA = -1, firstSkipped = -1, firstListed = -1, seen = 0, rows = 0;
	for (int c = 0; c < 8; ++c)
		for (int a = 0; a < 16; ++a) {
			if (!(v.masks[c] >> a & 1))
				continue;
			if (v.skip > seen) { // before the page
				++seen;
				if (firstSkipped == -1)
					firstSkipped = c;
				lastC = c;
				lastA = a;
				continue;
			}
			if (firstListed == -1)
				firstListed = c;
			if (rows < 8 && c == firstListed) {
				if (c == lastC && a > lastA && rows == 0)
					v.flags[1] = 2;
				if (c > firstSkipped && rows == 0)
					v.flags[0] = (lastC - (v.flags[1] == 255 ? 0 : v.flags[1])) & 255;
				if (v.flags[0] != 255 && v.flags[1] == 255)
					v.flags[1] = 1;
				int e = c * 16 + a;
				v.slots[rows] = e;
				v.counts[rows] = reagentCount(caster, e) & 0x7F;
				if (v.selected == e)
					v.counts[rows] |= 0x80;
				lastC = c;
				lastA = a;
				++rows;
			} else { // after the page
				if (v.flags[2] == 255 && c == lastC && a > lastA)
					v.flags[2] = 2;
				if (v.flags[2] == 255)
					v.flags[2] = 1;
				if (v.flags[3] == 255 && c > lastC)
					v.flags[3] = c;
			}
		}
	v.rows = rows;
	v.firstCircle = firstListed;
}

int Magic::viewRow(const BookView &v, int spell) {
	for (int i = 0; i < 8; ++i)
		if (v.slots[i] == spell)
			return i;
	return -1;
}

void Magic::chooseSpell(BookView &v, int spell) {
	v.selected = spell;
	for (int b : v.book)
		if (b >= 0)
			_world.objects[b].quality = (uint8_t)spell;
}

// the number of spells in the circles before a circle
static int spellsBefore(const Magic::BookView &v, int circle) {
	int n = 0;
	for (int c = 0; c < circle && c < 8; ++c)
		for (int a = 0; a < 16; ++a)
			n += v.masks[c] >> a & 1;
	return n;
}

bool Magic::viewDirection(BookView &v, int caster, int dir) {
	if (dir == 0 || dir == 4) { // sub_16016: the marker one row up or down
		int row = viewRow(v, v.selected);
		if (row < 0)
			row = 0;
		if (dir == 0) {
			if (row == 0)
				return false;
			chooseSpell(v, v.slots[row - 1]);
		} else {
			if (v.rows - 1 <= row || row >= 7)
				return false;
			chooseSpell(v, v.slots[row + 1]);
		}
		layoutView(v, caster);
		return true;
	}
	if (dir == 6 && v.flags[1] != 255) { // read_command_key 17299: back
		if (v.flags[1] == 2)
			v.skip -= 8;
		else {
			int old = v.skip;
			v.skip = spellsBefore(v, v.flags[0]);
			if (old - v.skip > 8)
				v.skip += 8;
		}
	} else if (dir == 2 && v.flags[2] != 255) { // 17303: on
		if (v.flags[2] == 2)
			v.skip += 8;
		else
			v.skip = spellsBefore(v, v.flags[3]);
	} else
		return false;
	layoutView(v, caster);
	chooseSpell(v, v.slots[0]); // sub_17056: the first spell of the new page is chosen, and the marker put beside it
	v.counts[0] |= 0x80;
	return true;
}

int Magic::spellOfLetters(const BookView &v, uint32_t letters) const {
	for (int i = 0; i < 0x80; ++i) {
		if (!(v.masks[i >> 4] >> (i & 15) & 1))
			continue;
		const SpellInfo *s = byIndex(i);
		if (!s)
			continue;
		uint32_t set = 0;
		for (size_t k = 0; s->invocation[k]; ++k)
			set |= 1u << (s->invocation[k] - 'a');
		if (set == letters)
			return i;
	}
	return -1;
}

std::string Magic::syllable(int letter) {
	return letter >= 0 && letter < 26 ? WORDS[letter] : "?";
}

std::string Magic::announce(const SpellInfo &spell) const {
	std::string out = std::string(spell.name) + "\n\"";
	for (size_t i = 0; spell.invocation[i]; ++i) {
		int c = spell.invocation[i] - 'a';
		out += std::string(i ? " " : "") + (c >= 0 && c < 26 ? WORDS[c] : "?");
	}
	return out + "\"";
}

// the syllables of a spell as the staffs and Enchant print them: "Kal Wis Ylem" (sub_32BC7)
std::string Magic::words(const SpellInfo &spell) {
	std::string out;
	for (size_t i = 0; spell.invocation[i]; ++i) {
		int c = spell.invocation[i] - 'a';
		out += std::string(i ? " " : "") + (c >= 0 && c < 26 ? WORDS[c] : "?");
	}
	return out;
}

bool Magic::checkCost(int caster, const SpellInfo &spell) {
	if (_world.actors.level[caster] < spell.circle) {
		_scroll.print("\n\nYour level is not high enough.\n");
		return false;
	}
	if (_world.actors.unknown13f1[caster] < spell.circle) {
		_scroll.print("\n\nNot enough magic points.\n");
		return false;
	}
	if (!reagentCount(caster, spell.index())) { // cmd_cast 25C74: the count of the spell's row, which is the scarcest reagent's
		_scroll.print("\n\nNo Reagents.\n");
		return false;
	}
	return true;
}

bool Magic::canCast(int caster, const SpellInfo &spell) {
	std::vector<int> inv;
	_world.inventory(caster, inv, false);
	bool book = false;
	for (int i : inv)
		book |= _world.objects[i].type == SPELLBOOK && _world.objects[i].location() == ObjRecord::READIED;
	if (!book) {
		_scroll.print("\nNo spellbook is readied.\n");
		return false;
	}
	if (!bookHas(caster, spell.index())) {
		_scroll.print("\nThat spell is not in thy spellbook!\n");
		return false;
	}
	if (_world.actors.level[caster] < std::min(8, spell.circle)) {
		_scroll.print("\nYour level is not high enough.\n");
		return false;
	}
	if (_world.actors.unknown13f1[caster] < spell.circle) {
		_scroll.print("\nNot enough magic points.\n");
		return false;
	}
	std::vector<int> all;
	_world.inventory(caster, all, true);
	for (int b = 0; b < 8; ++b) {
		if (!(spell.reagents & (1 << b)))
			continue;
		bool has = false;
		for (int i : all)
			has |= _world.objects[i].type == REAGENT_TYPE[b];
		if (!has) {
			_scroll.print(std::string("\nNo ") + REAGENT_NAME[b] + ".\n");
			return false;
		}
	}
	return true;
}

void Magic::pay(int caster, const SpellInfo &spell) {
	_world.actors.unknown13f1[caster] = (uint8_t)(_world.actors.unknown13f1[caster] - spell.circle);
	// sub_217AF: one off the first thing of each reagent's type that the caster holds (not what lies in a bag)
	std::vector<int> inv;
	_world.inventory(caster, inv, false);
	for (int b = 0; b < 8; ++b) {
		if (!(spell.reagents & (1 << b)))
			continue;
		for (int i : inv) {
			World::Obj &o = _world.objects[i];
			if (o.deleted || o.type != REAGENT_TYPE[b])
				continue;
			int have = _world.quantityOf(o);
			if (have <= 1)
				_world.deleteObject(i);
			else
				_world.setQuantity(o, have - 1);
			break;
		}
	}
}

// APPROX(24): not the original's exact behaviour, see docs/approximations.md
bool Magic::cast(int caster, const SpellInfo &spell, int target) {
	ObjList &a = _world.actors;
	int tk = target >= 0 ? _world.actorObject(target) : -1;
	bool haveTarget = tk >= 0 && !_world.objects[tk].deleted;
	std::string name = std::string(spell.name);
	int index = spell.index();
	std::vector<uint8_t> &g = a.globals;
	switch (index) {
	case 5: // Harm (sub_21CB4): resisted, else 1-10 points
		if (!haveTarget)
			break;
		if (_combat.resists(target, caster)) {
			_scroll.print("\nFailed\n");
			return true;
		}
		{
			int dmg = roll(1, 10);
			_combat.applyDamage(caster, target, dmg);
			_combat.reactToAttack(caster, target, dmg); // (spell_harm calls react_to_attack after the hurt)
		}
		return true;
	case 6: // Heal
		if (!haveTarget || (a.status[target] & 0x10)) // (spell_heal: the dead are "No effect")
			break;
		a.hp[target] = (uint8_t)std::min<int>(std::max(1, std::min(255, a.level[target] * 30)), a.hp[target] + roll(1, 30));
		return true;
	case 52: // Great Heal
		if (!haveTarget || (a.status[target] & 0x10)) // (spell_heal: the dead are "No effect")
			break;
		a.hp[target] = (uint8_t)std::max(1, std::min(255, a.level[target] * 30));
		return true;
	case 9: // Light
		g[0x12 + TIMER_LIGHT] = 100;
		return true;
	case 35: // Great Light
		g[0x12 + TIMER_LIGHT] = 255;
		return true;
	case 16: // Infravision
		g[0x12 + TIMER_INFRAVISION] = 20;
		return true;
	case 17: { // Magic Arrow (sub_21C45, sub_21338): a miss when half the target's dexterity + 30 less the caster's intelligence, halved, beats a roll of 1-30; else 1-10 points
		if (!haveTarget)
			break;
		int x = (_combat.adjustedDexterity(target) / 2 + 30 - _combat.adjustedIntelligence(caster)) / 2;
		if (x > roll(1, 30)) {
			_scroll.print("\nFailed\n");
			return true;
		}
		int dmg = roll(1, 10);
		_combat.applyDamage(caster, target, dmg);
		_combat.reactToAttack(caster, target, dmg);
		return true;
	}
	case 18: { // Poison (sub_21BF2, sub_212F2): immune creatures (flag 4) say "No effect"; the target resists when half its strength + 30 less the caster's intelligence, halved, beats a roll of 1-30
		if (!haveTarget)
			break;
		const CreatureStats *s = Combat::stats(_world.objects[tk].type);
		if (s && (s->flags & 4)) {
			_scroll.print("\nNo effect\n");
			return true;
		}
		int x = (_combat.adjustedStrength(target) / 2 + 30 - _combat.adjustedIntelligence(caster)) / 2;
		if (x > roll(1, 30)) {
			_scroll.print("\nFailed\n");
			return true;
		}
		a.status[target] |= 0x08;
		return true;
	}
	case 34: { // Fireball (sub_222F2): creatures with flag 8 are untouched ("No effect"), those with flag 0x10 take double of the roll 1-20
		if (!haveTarget)
			break;
		const CreatureStats *cs = Combat::stats(_world.objects[tk].type);
		if (cs && (cs->flags & 8))
			break;
		int dmg = roll(1, 20);
		if (cs && (cs->flags & 0x10))
			dmg *= 2;
		_combat.applyDamage(caster, target, dmg);
		_combat.reactToAttack(caster, target, dmg);
		return true;
	}
	case 68: // Lightning
		if (!haveTarget)
			break;
	{
		int dmg = roll(1, 30);
		_combat.applyDamage(caster, target, dmg);
		_combat.reactToAttack(caster, target, dmg);
	}
		return true;
	default:
		break;
	}
	_scroll.print("\nNo effect\n");
	return false;
}

} // namespace Ultima6
} // namespace Ultima6
