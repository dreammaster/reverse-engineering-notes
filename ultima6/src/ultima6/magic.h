#ifndef ULTIMA6_ULTIMA6_MAGIC_H
#define ULTIMA6_ULTIMA6_MAGIC_H

#include "engine/random.h"
#include "ultima6/combat.h"
#include "ultima6/text_window.h"
#include "ultima6/world.h"

#include <string>

namespace Ultima6 {
namespace Ultima6 {

/**
 * Casting. A spell is named by its circle (1-8) and the first letters of its syllables ("im" is Heal, "vz" Mass Sleep). The caster must
 * have a spellbook readied that holds the spell (spell objects, type 58, whose quality is (circle - 1) * 16 + number - 1;
 * quality 255 stands for every spell), a level of at least the circle, as many magic points as the circle, and one of each reagent
 * the spell needs. The points and reagents are used up. Not all spells have their effect here yet: the others say "No effect".
 */
class Magic {
public:
	enum Select { SEL_NONE, SEL_LOCATION, SEL_LOCATION_PROJ, SEL_ACTOR, SEL_ACTOR_PROJ, SEL_OBJ, SEL_OBJ_PROJ, SEL_ACTOR_OR_OBJ, SEL_ACTOR_OR_OBJ_PROJ };
	enum { SPELLBOOK = 57, SPELL = 58, ALL_SPELLS = 255 };
	enum Timer { TIMER_LIGHT = 0, TIMER_INFRAVISION = 1 };

	/**
	 * The spellbook's page that cmd_cast shows (panel mode 0xA1; sub_213E1, sub_21833, sub_16016 and the page keys of sub_16399): the spells the readied books hold as a bit mask
	 * per circle (ds:EB9A, ten spells to a circle), the spell chosen (byte_4C403, kept in the quality of the books), how many spells come before the page (byte_4C401), what
	 * the page arrows do (bytes 4C3FD-4C400) and the eight rows of the page (spell, reagents on hand).
	 */
	struct BookView {
		int book[2] = {-1, -1};   // word_4C3E6, word_4C3E8: the readied books (object indices)
		uint16_t masks[8] = {};   // ds:EB9A
		int selected = 0;         // byte_4C403
		int skip = 0;             // byte_4C401
		int flags[4] = {255, 255, 255, 255}; // byte_4C3FD (the circle to go back to), 4C3FE (1 back a circle, 2 back a page), 4C3FF (1 on a circle, 2 on a page), 4C400 (the circle to go on to); 255 = none
		int rows = 0;             // byte_4C3FA
		int slots[8] = {};        // ds:EBB6: the spell on each row
		int counts[8] = {};       // ds:EBBE: the reagents on hand for each row
		int firstCircle = -1;     // var_4 of sub_21833: the circle the page is of
		bool empty() const {
			for (uint16_t m : masks)
				if (m)
					return false;
			return true;
		}
	};

	struct SpellInfo {
		const char *name;
		const char *invocation;
		int reagents;
		int circle, number;
		Select select;
		int index() const {
			return (circle - 1) * 16 + (number - 1);
		}
	};

	Magic(World &world, Combat &combat, BorlandRandom &rng, TextWindow &scroll) : _world(world), _combat(combat), _rng(rng), _scroll(scroll) {
	}

	static const SpellInfo *find(int circle, const std::string &invocation);
	static const SpellInfo *byIndex(int index);

	/** The readied spellbooks of the caster (the first two), in `books` (-1 for none); false if there is none. */
	bool findBooks(int caster, int *books);
	/** check_spellbook (25D19-25D79): the readied spellbooks (type 57, at most two) of the caster, in `books`; prints "No spellbook is readied." if there is none. */
	bool checkBook(int caster, int *books = nullptr);
	/** sub_213E1: the masks of the spells the books hold and the page that shows the book's chosen spell. */
	void buildView(BookView &v);
	/** sub_21833 without the drawing: the rows of the page, the arrows and the reagents on hand. */
	void layoutView(BookView &v, int caster);
	/** sub_2178A: the row of a spell on the page, -1 if it is not there. */
	static int viewRow(const BookView &v, int spell);
	/** sub_15FD1: chooses a spell (kept in the quality of the books). */
	void chooseSpell(BookView &v, int spell);
	/** sub_16016: the arrow keys of the page: north and south move the marker, east and west turn the page; false if nothing happened. */
	bool viewDirection(BookView &v, int caster, int dir);
	/** sub_15F18: the spell the letters typed (bit n for letter n of the alphabet) stand for among the spells of the books; -1 if there is none. */
	int spellOfLetters(const BookView &v, uint32_t letters) const;
	/** sub_216F9: the reagents on hand for a spell, as many as the scarcest of its reagents has (99 at most); 1 for the two spells that need none. */
	int reagentCount(int caster, int spellIndex) const;
	/** cmd_cast: "No spells in the spellbook!" when the books hold nothing. */
	bool checkSpells(int caster);
	/** The words of power of a spell as cmd_cast prints them: the name, then the quoted syllables (An, Bet, Corp ... Zu for the letters A-Z). */
	std::string announce(const SpellInfo &spell) const;
	static std::string words(const SpellInfo &spell);
	/** The checks cmd_cast makes after printing the spell, in its order: level ("Your level is not high enough."), magic points, reagents ("No Reagents."). */
	bool checkCost(int caster, const SpellInfo &spell);
	/** Checks the caster can cast; prints the reason and returns false if not. Nothing is used up. */
	bool canCast(int caster, const SpellInfo &spell);
	/** Uses the magic points and reagents. */
	void pay(int caster, const SpellInfo &spell);
	/** Works the spell on an actor (target < 0: no actor) or, for those that need none, on the caster. Returns whether it did anything. */
	bool cast(int caster, const SpellInfo &spell, int target);

	/** The syllable of a letter: An, Bet, Corp ... Zu (ds:0BF0). */
	static std::string syllable(int letter);

	/** Whether the spellbooks the caster carries hold a spell (a book with all the spells or the spell itself). */
	bool bookHas(int caster, int spellIndex);

private:
	int roll(int lo, int hi) {
		return lo + _rng.next() % (hi - lo + 1);
	}

	World &_world;
	Combat &_combat;
	BorlandRandom &_rng;
	TextWindow &_scroll;
};

} // namespace Ultima6
} // namespace Ultima6

#endif
