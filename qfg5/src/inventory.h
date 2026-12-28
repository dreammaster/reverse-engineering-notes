/* The hero's inventory (QGInventory, QGGame+0x60): a list of item stacks plus the static item table.
   See docs/formats.md "The inventory". */
#ifndef QFG5_INVENTORY_H
#define QFG5_INVENTORY_H

#include <stdint.h>
#include <vector>

struct ItemInfo {
	int type;    /* 1 misc, 2 weapon, 3 shield, 4 armour, 5 helm, 6 jewellery, 7 bow, 8 food, 9 potion/pills, 10 key item */
	int flags;   /* weapon / armour class variants */
	int weight;  /* what one weighs (hi word of the second field): a hero overloaded tires */
	int power;   /* attack / defence value (lo word) */
	int name;    /* noun id in the item text tree 101 (verb = name, cond 1 = name, cond 5 = description); also the verb used to give the item */
	int icon;
	int aux;
};

struct ItemStack {
	int id;      /* 0x18AED + table index */
	int count;
	int kind;    /* +0x1C */
};

class Inventory {
public:
	enum {
		kFirstItem = 0x18AED,
		kFirstKeyItem = 0x18C7C,   /* from here on items do not stack */
		kDrachmas = 0x18B47,       /* the money is an ordinary item whose count is the purse */
		kMaxCount = 0xFFFF
	};

	/* QGInventory slot +0x10 AddItem(id, count, 0): adds (or, with a negative count, removes) items; a stack that drops to 0 is deleted,
	   counts are capped at 0xFFFF. Returns the stack, or null. */
	ItemStack *add(int id, int count);
	/* The same for the other owners (kind 1 and up): the stock the world is built with, apart from what the hero carries. */
	ItemStack *add(int id, int count, int kind);
	/* Slot +0x18 FindItem(id, kind). */
	ItemStack *find(int id, int kind = 0);
	int count(int id);
	int money() {   /* QGGame+0x1DC GetMoney: the purse */
		return count(kDrachmas);
	}
	/* Deletes an entry whatever it is (the item objects' destructor). */
	void remove(int id);
	void removeStack(int id, int kind);
	/* Slot +0x1C: hands a stack to another owner (0 the hero), where it joins one of the same item. Money left anywhere but with the hero lies in
	   piles of 250 at most. */
	void move(int id, int from, int to);
	/* QGGame+0x1D8 Pay(amount): fails (false) when the purse holds less; a negative amount adds money. */
	bool pay(int amount);
	/* The trade dialog's payment (sub_434380): fails when purse + savings < total; otherwise takes what the purse holds above 50 drachmas first,
	   then the savings (the bank account, QGGame+0x560), then the rest of the purse. */
	bool payTrade(int total, int &savings);
	static const ItemInfo *info(int id);
	/// What the hero carries.
	const std::vector<ItemStack> &items() const {
		return _items;
	}
	/// What the other owners hold.
	const std::vector<ItemStack> &stock() const {
		return _stock;
	}
	void setStock(const std::vector<ItemStack> &stock) {
		_stock = stock;
	}

private:
	std::vector<ItemStack> _items, _stock;
};

#endif
