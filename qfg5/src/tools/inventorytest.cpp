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
	{
		Inventory b;
		b.add(Inventory::kDrachmas, 100);
		int savings = 40;
		if (b.payTrade(200, savings))   // more than purse + savings
			fail++;
		b.payTrade(80, savings);        // 50 spare from the purse, then 30 from savings
		if (b.money() != 50 || savings != 10)
			fail++;
		b.payTrade(55, savings);        // spare 0: savings 10 first, 45 from the purse
		if (b.money() != 5 || savings != 0)
			fail++;
		if (b.pay(6) || !b.pay(5) || b.money() != 0)
			fail++;
	}
	const ItemInfo *i = Inventory::info(0x18B32);
	printf("blackbird: type %d price %d name %d\n", i->type, i->weight, i->name);
	if (i->type != 1 || i->weight != 1800 || i->name != 110)
		fail++;
	printf(fail ? "FAIL %d\n" : "ok\n", fail);
	return fail != 0;
}
