/*
 * The shop windows of RoomEngine (QGGame +0x80, QGMenuDlg): a room says whether the hero buys or sells, adds the wares with their prices and shows
 * the window. The port lists them as the choices of a menu; each pick trades one item (QGMenuDlg_ConfirmTrade, 0x434380) and "Done" closes it.
 */
#include "combat.h"
#include "hero.h"
#include "roomengine.h"
#include <stdio.h>

namespace {
enum {
	kItemTree = 101, kGameTree = 160, kNoMoneyNoun = 0x74, kTradeSound = 0xEB8C, kJewelry = 0x18B42, kHerasRing = 0x18B37, kRingPrice = 500
};
} // End of anonymous namespace

uint32_t RoomEngine::shopCall(int offset, uint32_t self, const uint32_t *a) {
	const std::map<uint32_t, ShopDialog>::iterator it = _shops.find(self);
	if (it == _shops.end())
		return 0;
	ShopDialog &shop = it->second;
	switch (offset) {
	case 0x04:   // what to call when it is closed
		shop.fn = a[0];
		shop.arg = a[1];
		break;
	case 0x20: { // AddEntry(item, price, count, aux)
		const Ware w = {(int)a[0], (int)a[1], (int)a[2], (int)a[3]};
		shop.wares.push_back(w);
		break;
	}
	case 0x24:   // Show
		if (_options.moreRings && shop.buying) {
			// Room 200's jeweller leaves Hera's ring out once the hero has one or is married: put it back among the wares
			bool jeweller = false, offered = false;
			for (const Ware &w : shop.wares) {
				jeweller |= w.item == kJewelry;
				offered |= w.item == kHerasRing;
			}
			if (jeweller && !offered) {
				const Ware ring = {kHerasRing, kRingPrice, 1, -1};
				shop.wares.push_back(ring);
			}
		}
		if (!shop.wares.empty()) {
			_shop = self;
			listShop();
		}
		break;
	default:
		break;
	}
	return 0;
}

std::string RoomEngine::itemName(int item) {
	const ItemInfo *info = Inventory::info(item);
	// spells and abilities are items too, but their texts are filed apart; the abilities' are past the item table, nouns 169 on
	const bool gift = item >= combat::kHeal && item <= combat::kAwe;
	const int noun = info ? info->name : gift ? 169 + item - combat::kHeal : 0;
	const QgmTree *t = noun ? _client->tree(kItemTree) : 0;
	const QgmNode *name = t ? qgmFind(*t, combat::spellData(item) || gift ? 2 : 1, noun, 1, 1) : 0;
	if (name)
		return name->text;
	char text[24];
	snprintf(text, sizeof text, "Item %X", item);
	return text;
}

void RoomEngine::listShop() {
	const std::map<uint32_t, ShopDialog>::const_iterator it = _shops.find(_shop);
	if (it == _shops.end())
		return;
	const ShopDialog &shop = it->second;
	_choices.clear();
	_shopRows.clear();
	for (size_t i = 0; i < shop.wares.size(); i++) {
		const Ware &w = shop.wares[i];
		// one can only sell what one has
		if (!w.count || (!shop.buying && !_inventory.find(w.item)))
			continue;
		char price[32];
		snprintf(price, sizeof price, " - %d drachma%s", w.price, w.price == 1 ? "" : "s");
		const RoomDialogChoice c = {0, 0, 0, (shop.buying ? "Buy: " : "Sell: ") + itemName(w.item) + price};
		_choices.push_back(c);
		_shopRows.push_back(i);
	}
	char done[64];
	snprintf(done, sizeof done, "Done (you carry %d drachmas)", _inventory.money());
	const RoomDialogChoice c = {0, 0, 0, done};
	_choices.push_back(c);
	_menuTree = 0;
	_menuSerial++;
}

void RoomEngine::trade(size_t row) {
	const std::map<uint32_t, ShopDialog>::iterator it = _shops.find(_shop);
	if (it == _shops.end() || row >= _shopRows.size()) {
		closeMenu();
		return;
	}
	ShopDialog &shop = it->second;
	Ware &w = shop.wares[_shopRows[row]];
	if (shop.buying) {
		int savings = bankMoney();
		const bool paid = _inventory.payTrade(w.price, savings);
		setBankMoney(savings);
		if (!paid) {
			speak(newMessageTree(kGameTree), kNoMoneyNoun, 0, 0, later(0));
			return;
		}
		_inventory.add(w.item, 1);
	} else {
		_inventory.pay(-w.price);
		if (w.item < Inventory::kFirstKeyItem)
			_inventory.add(w.item, -1);
	}
	if (w.count > 0)
		w.count--;
	if (w.aux != -1 && !Hero::isSkillId(w.aux))
		setFlag(w.aux, true);
	const uint32_t sound = newSound(kTradeSound);
	if (sound)
		startSound(sound, 0);
	listShop();
}

void RoomEngine::closeMenu() {
	_choices.clear();
	_searching = false;
	closeContainer();
	const std::map<uint32_t, ShopDialog>::iterator it = _shops.find(_shop);
	_shop = 0;
	if (it != _shops.end() && isCode(it->second.fn))
		call(it->second.fn, 0, 2, it->first, it->second.arg);
}
