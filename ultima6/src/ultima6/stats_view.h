#ifndef ULTIMA6_ULTIMA6_STATS_VIEW_H
#define ULTIMA6_ULTIMA6_STATS_VIEW_H

#include "engine/framebuffer.h"
#include "ultima6/magic.h"
#include "ultima6/world.h"

#include <functional>
#include <vector>

namespace Ultima6 {
namespace Ultima6 {

/** The numbers GAME.EXE's panel shows for an actor (sub_2B4D1, sub_2B519, sub_2B549). */
struct ActorStats {
	static int level(const World &w, int actor) {
		return w.actors.level[actor];
	}
	/** 30 hit points a level, at least 1 and at most 255. */
	static int maxHealth(const World &w, int actor);
	/** The Avatar has twice his intelligence in magic points, the two kinds of mage (types 0x17A, 0x179 and 0x182) as much or half. */
	static int maxMagic(const World &w, int actor);
};

/**
 * The default panel of the play screen (sub_1D4DA): a party member's name over his or her portrait,
 * strength, dexterity, intelligence, magic, health, level and experience, and the four arrow
 * buttons below the portrait, at the 17 x 12 character window (176, 8) of the right-hand column.
 */
/** The statistics page of a member (`minuteOfDay`: hour * 60 + minute, for the backdrop of Savage Empire's portraits). */
void drawStatsView(Framebuffer &screen, const World &world, int member, int minuteOfDay = 0);

/**
 * `draw_party_list_view` (GAME.EXE 1D25C, the panel's mode 0x91): the members from `top` to `top` + 4, each as the tile of its picture (over tile 0x19B) at (176, 24 + 16 n), the hit points
 * right-aligned in the column 36 of the row above the name, the name in column 25 (colour 0x48; the hit points green while poisoned, red under 10), and the arrows of the scroll (character
 * 0x18 / 0x19) when there are members above or below.
 */
void drawPartyListView(Framebuffer &screen, const World &world, int top);

/**
 * The inventory panel: the objects a party member carries as their 16 x 16 tiles in a grid of eight columns (readied ones first),
 * with the selected object's name and its weight under the grid and the member's carried weight against what he or she can carry.
 * `selected` indexes the list returned in `items` (indices into World::objects).
 */
/** The objects the inventory panel lists for a member: readied ones first. */
void inventoryItems(const World &world, int member, std::vector<int> &items, int holder = -1);

/** sub_1595D / sub_2F712: a thing of the pack that a click opens to show what it holds (Ultima VI). */
bool isPackContainer(const World &world, int idx);

/** sub_2F712: the nine types of things that hold things (0x62, 0x63, 0x39, 0xBA, 0xBC, 0xBF, 0xC0, 0x153, 0x3E). */
bool isContainerType(int type);

/** sub_1DF06: a weight in tenths of a stone as the whole stones the inventory shows (rounded at half a stone, but anything under one stone counts as one). */
int weightInStones(int tenths);

/** sub_15371 / sub_152BD / sub_15250: the quantity of a thing in a pack place as 4 x 4 pixel digits at the foot of the 16 x 16 cell at (x, y), and the letter of a key. */
void drawPackQuantity(Framebuffer &screen, int x, int y, int quantity);
void drawPackKey(Framebuffer &screen, int x, int y, int quality);

void drawInventoryView(Framebuffer &screen, const World &world, int member, int selected, std::vector<int> &items, int &scroll, int holder = -1,
                       const std::function<int(int)> &shown = nullptr);

/** sub_21671 / sub_21833: the spellbook's page that cmd_cast shows over the panel: the book's picture, the spells of the page with the reagents on hand, the marker at the chosen one, the arrows and the circle. */
void drawSpellbookView(Framebuffer &screen, const World &world, const Magic::BookView &view);

/** The panel while talking: the speaker's portrait. */
void drawActorView(Framebuffer &screen, const World &world, int actor, const std::string &name,
				   const std::function<void()> &behind = std::function<void()>()); // (behind: drawn on the cleared panel, under the person)
void drawTalkView(Framebuffer &screen, const World &world, int actor);

} // namespace Ultima6
} // namespace Ultima6

#endif
