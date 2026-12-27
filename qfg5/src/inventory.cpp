#include "inventory.h"

namespace {

const ItemInfo kItems[] = {
#include "inventory_items.inc"
};

} // namespace

const ItemInfo *Inventory::info(int id) {
	int i = id - kFirstItem;
	if (i < 0 || i >= (int)(sizeof(kItems) / sizeof(kItems[0])))
		return 0;
	return &kItems[i];
}

ItemStack *Inventory::find(int id, int kind) {
	for (ItemStack &s : kind ? _stock : _items) {
		if (s.id == id && s.kind == kind)
			return &s;
	}
	return 0;
}

ItemStack *Inventory::add(int id, int count, int kind) {
	if (!kind)
		return add(id, count);
	ItemStack *s = find(id, kind);
	if (s && id < kFirstKeyItem) {
		s->count += count;
		if (s->count > kMaxCount)
			s->count = kMaxCount;
		if (s->count <= 0) {
			_stock.erase(_stock.begin() + (s - &_stock[0]));
			return 0;
		}
	}
	if (count > 0 && !s) {
		const ItemStack n = {id, count > kMaxCount ? (int)kMaxCount : count, kind};
		_stock.push_back(n);
		return &_stock.back();
	}
	return s;
}

int Inventory::count(int id) {
	ItemStack *s = find(id);
	return s ? s->count : 0;
}

ItemStack *Inventory::add(int id, int count) {
	ItemStack *s = find(id);
	if (s && id < kFirstKeyItem) {
		s->count += count;
		if (s->count <= 0) {
			for (size_t i = 0; i < _items.size(); i++) {
				if (&_items[i] == s) {
					_items.erase(_items.begin() + i);
					break;
				}
			}
			return 0;
		}
		if (s->count > kMaxCount)
			s->count = kMaxCount;
	}
	if (count > 0 && !s) {
		ItemStack n = {id, count > kMaxCount ? (int)kMaxCount : count, 0};
		_items.push_back(n);
		return &_items.back();
	}
	return s;
}

void Inventory::remove(int id) {
	for (size_t i = 0; i < _items.size(); i++) {
		if (_items[i].id == id) {
			_items.erase(_items.begin() + i);
			return;
		}
	}
}

bool Inventory::pay(int amount) {
	if (amount > money())
		return false;
	if (amount)
		add(kDrachmas, -amount);
	return true;
}

bool Inventory::payTrade(int total, int &savings) {
	if (money() + savings < total)
		return false;
	int spare = money() - 50;
	if (total <= spare) {
		pay(total);
	} else {
		if (spare > 0) {
			pay(spare);
			total -= spare;
		}
		if (total <= savings) {
			savings -= total;
		} else {
			pay(total - savings);
			savings = 0;
		}
	}
	return true;
}
