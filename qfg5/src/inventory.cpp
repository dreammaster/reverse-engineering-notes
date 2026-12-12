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
	for (ItemStack &s : _items) {
		if (s.id == id && s.kind == kind)
			return &s;
	}
	return 0;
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
