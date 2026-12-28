/*
 * Searching a body (QGCharacter_Search, slot +0x2C: message 0x1C to QGCharacter_ApplyCommand, and the page it opens, QGSearchPage_ctor). The hand or an item used
 * on a fallen creature goes through it, and a room may order the same. What is found is the hero's at once; the page only shows it, which the port
 * does with the rows of a menu.
 */
#include "combat.h"
#include "roomengine.h"
#include <stdio.h>

namespace {
enum {
	kGameTree = 160, kOkayNoun = 1, kSearchNoun = 175, kSearchVerb = 8, kNothingThere = 121, kNotInCombat = 122,
	kFoundMoney = 0xEB8C, kFoundThings = 0xEB36, kObjClickable = 0x78, kCharSearched = 0x5B8
};
} // End of anonymous namespace

/* The page's own table (QGSearchPage_ctor), by the model searched: the purse first, then the things, in the order it shows them. */
void RoomEngine::searchFinds(int model, std::vector<std::pair<int, int> > &finds) {
	int money = 0, first = 0, second = 0;
	std::vector<std::pair<int, int> > more;   // those it adds to what the creature carries
	switch (model) {
	case 31:
		first = 0x18AF8;
		break;
	case 33:
		money = 100;
		first = 0x18B3B;
		second = 0x18B3A;
		more.push_back(std::make_pair(0x18B0D, 5));
		more.push_back(std::make_pair(0x18AF8, 1));
		break;
	case 47:
		money = 250;
		first = 0x18AF7;
		break;
	case 69:
		money = 25 + (int)random(21);
		first = 0x18AFD;
		break;
	case 74:
		switch (random(4)) {
		case 0:
			first = 0x18B01;
			break;
		case 1:
			more.push_back(std::make_pair(0x18AFC, 5 + (int)random(11)));
			break;
		default:
			money = 30 + (int)random(21);
			break;
		}
		second = 0x18AED;
		break;
	case 75:
		money = 50;
		first = 0x18AEF;
		second = 0x18B07;
		break;
	case 76:
		money = 45;
		first = 0x18AF7;
		second = 0x18B68;
		break;
	case 77:
		more.push_back(std::make_pair(0x18B48, 3));
		more.push_back(std::make_pair(0x18B49, 5));
		break;
	case 78:
		first = 0x18B08;
		break;
	case 79:
		money = 20 + (int)random(31);
		switch (random(3)) {
		case 0:
			first = 0x18B06;
			break;
		case 1:
			first = 0x18B0F;
			break;
		default:
			more.push_back(std::make_pair(0x18B0C, 1 + (int)random(5)));
			break;
		}
		break;
	case 86:
		money = 30 + (int)random(31);
		more.push_back(std::make_pair(0x18B09, 1 + (int)random(5)));
		break;
	case 87:
		money = 40 + (int)random(31);
		more.push_back(std::make_pair(0x18B0B, 1 + (int)random(5)));
		break;
	case 88:
		money = 50 + (int)random(31);
		first = random(2) ? 0x18B0E : 0x18B0D;
		break;
	case 89:
		money = 10 + (int)random(16);
		more.push_back(std::make_pair(0x18B5C, 1 + (int)random(5)));
		break;
	case 90:
		money = 15 + (int)random(16);
		switch (random(3)) {
		case 0:
			first = 0x18AFD;
			break;
		case 1:
			more.push_back(std::make_pair(0x18B5C, 1 + (int)random(5)));
			break;
		default:
			more.push_back(std::make_pair(0x18B0B, 1 + (int)random(5)));
			break;
		}
		break;
	case 91:
		money = 25 + (int)random(11);
		switch (random(3)) {
		case 0:
			first = 0x18AF2;
			break;
		case 1:
			more.push_back(std::make_pair(0x18B5C, 1 + (int)random(5)));
			break;
		default:
			more.push_back(std::make_pair(0x18B09, 1 + (int)random(5)));
			break;
		}
		break;
	case 92: {
		money = 30 + (int)random(11);
		const int id = random(2) ? 0x18B0B : 0x18B5C;
		more.push_back(std::make_pair(id, 1 + (int)random(5)));
		break;
	}
	case 93:
		money = 35 + (int)random(11);
		switch (random(4)) {
		case 0:
			first = 0x18AFD;
			break;
		case 1:
			first = 0x18AF2;
			break;
		case 2:
			more.push_back(std::make_pair(0x18B0B, 1 + (int)random(5)));
			break;
		default:
			more.push_back(std::make_pair(0x18B09, 1 + (int)random(5)));
			break;
		}
		break;
	case 94: {
		money = 40 + (int)random(11);
		const int ids[3] = {0x18AF0, 0x18B0D, 0x18B0E};
		first = ids[random(3)];
		break;
	}
	case 95:
		money = 35 + (int)random(16);
		break;
	case 97:
		switch (random(3)) {
		case 0:
			money = 20 + (int)random(21);
			break;
		case 1:
			first = 0x18B0D;
			break;
		default:
			first = 0x18B0E;
			break;
		}
		break;
	case 102: {
		money = 60 + (int)random(21);
		const int ids[3] = {0x18AF1, 0x18B0D, 0x18B0E};
		first = ids[random(3)];
		break;
	}
	case 114:
		money = 20 + (int)random(31);
		break;
	default:
		break;
	}
	if (money)
		finds.push_back(std::make_pair((int)Inventory::kDrachmas, money));
	if (first)
		finds.push_back(std::make_pair(first, 1));
	if (second)
		finds.push_back(std::make_pair(second, 1));
	finds.insert(finds.end(), more.begin(), more.end());
}

void RoomEngine::search(Foe &f) {
	newMessageTree(kGameTree);   // its lines, and the word to close the list with
	if (f.fighting && !f.dead) {   // a room's order for one still up: the original tells this by its posture
		sayLine(kGameTree, kSearchNoun, kSearchVerb, kNotInCombat, later(0));
		return;
	}
	std::vector<std::pair<int, int> > finds;
	if (f.monster.searchable && !f.searched)
		searchFinds(f.model, finds);
	// gone through once: rooms can see that it has been, and it is clicked no more
	f.searched = true;
	write32(f.obj + kCharSearched, 1);
	write32(f.obj + kObjClickable, 0);
	if (finds.empty()) {
		sayLine(kGameTree, kSearchNoun, kSearchVerb, kNothingThere, later(0));
		return;
	}
	_choices.clear();
	bool money = false;
	for (size_t i = 0; i < finds.size(); i++) {
		_inventory.add(finds[i].first, finds[i].second);
		money = money || finds[i].first == Inventory::kDrachmas;
		char count[24] = "";
		if (finds[i].second > 1)
			snprintf(count, sizeof count, " (%d)", finds[i].second);
		const RoomDialogChoice c = {0, 0, 0, "You find: " + itemName(finds[i].first) + count};
		_choices.push_back(c);
	}
	const QgmTree *t = _client->tree(kGameTree);
	const QgmNode *okay = t ? qgmFind(*t, kOkayNoun, 0, 0, 1) : 0;
	const RoomDialogChoice c = {0, 0, 0, okay ? okay->text : std::string("Okay")};
	_choices.push_back(c);
	_shop = 0;
	_menuTree = 0;
	_searching = true;
	_menuSerial++;
	heroSound(money ? kFoundMoney : kFoundThings);
}
