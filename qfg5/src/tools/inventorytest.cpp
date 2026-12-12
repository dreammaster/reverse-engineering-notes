#include "../inventory.h"
#include <stdio.h>

int main() {
	Inventory inv;
	int fail = 0;
	inv.add(Inventory::kDrachmas, 300);
	inv.add(0x18B1D, 2);
	inv.add(0x18B1D, -1);
	if (inv.money() != 300 || inv.count(0x18B1D) != 1)
		fail++;
	inv.add(0x18B1D, -1);
	if (inv.find(0x18B1D))
		fail++;
	inv.add(Inventory::kDrachmas, 70000);
	if (inv.money() != 0xFFFF)
		fail++;
	const ItemInfo *i = Inventory::info(0x18B32);
	printf("blackbird: type %d price %d name %d\n", i->type, i->price, i->name);
	if (i->type != 1 || i->price != 1800 || i->name != 110)
		fail++;
	printf(fail ? "FAIL %d\n" : "ok\n", fail);
	return fail != 0;
}
