// Shops (KEH shopLoop/shopBuy/shopSell, script op 37) and paid services (serviceLoop, op 45).
#include "fod/progress.h"
#include <algorithm>
#include <cstdio>

namespace fod {

namespace {

uint32_t rd32(const uint8_t *p) { return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24); }
std::string fixedStr(const uint8_t *p, size_t n) { return std::string(reinterpret_cast<const char *>(p), strnlen(reinterpret_cast<const char *>(p), n)); }

struct ShopGuard {   // KEH showShopHeader: the picture and name stay up while the screen is open
	Host &h;
	ShopGuard(Host &host, int picture, const std::string &name) : h(host) { h.openShop(picture, name); }
	~ShopGuard() { h.closeShop(); }
};

std::string pad(const std::string &s, size_t n) { return s.size() >= n ? s.substr(0, n) : s + std::string(n - s.size(), ' '); }

std::string cashLine(const World &w, const Member &m) {
	return m.name() + ", you have $" + std::to_string(w.disk.cash);
}

// F1..F5 select another conscious member (KEH selectMemberByFKey).
bool selectMember(World &w, int key, int &member) {
	const int s = key - 0x3B;
	if (s < 0 || s >= w.partyCount() || World::conState(w.party(s)) >= 1) return false;
	member = s;
	return true;
}

void shopBuy(World &w, Host &h, Bytes &shop, int &member) {
	int top = 0;
	for (;;) {
		Member &m = w.party(member);
		std::vector<int> rows;
		const int count = shop[0x2A] | (shop[0x2B] << 8);
		for (int i = 0; i < count; ++i)
			if (shop[0x2C + 0x10 * size_t(i) + 1] != 0) rows.push_back(i);
		if (rows.empty()) { h.shopMessage("We have nothing more to sell.", member); return; }
		ShopList list;
		list.title = "Buy which item:\r\r                    Price";
		for (int i : rows) {
			const uint8_t *row = &shop[0x2C + 0x10 * size_t(i)];
			char buf[40];
			std::snprintf(buf, sizeof buf, "%-16.16s %6u", w.item(row[0]).name.c_str(), unsigned(rd32(row + 6)));
			list.rows.push_back(buf);
		}
		const int pick = h.shopPick(cashLine(w, m), member, list, top);
		if (pick < 0) {
			if (pick == kShopCancel || !selectMember(w, 0x3B - 2 - pick, member)) return;
			top = 0;
			continue;
		}
		uint8_t *row = &shop[0x2C + 0x10 * size_t(rows[size_t(pick)])];
		const uint32_t price = rd32(row + 6);
		if (price > w.disk.cash) { h.shopMessage("You do not have enough cash for that.", member); continue; }
		if (m.itemCount() >= 32) { h.shopMessage("Your inventory is full.", member); continue; }
		h.shopMessage(m.name() + " buys 1 " + w.item(row[0]).name + ".", member);
		w.initItemSlot(m, m.itemCount(), row[0]);
		++m.itemCount();
		w.disk.cash -= price;
		--row[1];
	}
}

void shopSell(World &w, Host &h, Bytes &shop, int &member) {
	bool sold = false;
	int top = 0;
	for (;;) {
		Member &m = w.party(member);
		const int count = shop[0x2A] | (shop[0x2B] << 8);
		std::vector<std::pair<int, int>> rows;   // (member item slot, shop row)
		for (int row = 0; row < count; ++row) {
			const uint8_t *r = &shop[0x2C + 0x10 * size_t(row)];
			for (int slot = 0; slot < m.itemCount(); ++slot)
				if (m.itemId(slot) == r[0] && r[1] != 0xFF) rows.emplace_back(slot, row);
		}
		if (rows.empty()) {
			if (!sold) h.shopMessage("You have nothing we want.", member);
			return;
		}
		ShopList list;
		list.title = "Sell which item?\r\r                    Price";
		list.equippedColumn = true;
		for (const auto &pr : rows) {
			const uint8_t *r = &shop[0x2C + 0x10 * size_t(pr.second)];
			const bool equipped = m.b[0x4A] == pr.first || m.b[0x4B] == pr.first || m.b[0x4C] == pr.first || m.b[0x4D] == pr.first;
			char buf[40];
			std::snprintf(buf, sizeof buf, "%c%-15.15s %6u", equipped ? '*' : ' ', w.item(r[0]).name.c_str(), unsigned(rd32(r + 2)));
			list.rows.push_back(buf);
			list.inverse.push_back((m.b[0x65 + 6 * size_t(pr.first)] & 1) != 0);
		}
		const int pick = h.shopPick(cashLine(w, m), member, list, top);
		if (pick < 0) {
			if (pick == kShopCancel || !selectMember(w, 0x3B - 2 - pick, member)) return;
			top = 0;
			continue;
		}
		const auto [slot, row] = rows[size_t(pick)];
		uint8_t *r = &shop[0x2C + 0x10 * size_t(row)];
		h.shopMessage(m.name() + " sells 1 " + w.item(m.itemId(slot)).name + ".", member);
		w.removeItemSlot(m, slot, 0xFF);
		++r[1];
		w.disk.cash += rd32(r + 2);
		sold = true;
	}
}

} // namespace

void runShop(World &w, Host &h, int shopIndex) {
	auto &shops = w.map->shops();
	if (size_t(shopIndex) >= shops.size()) return;
	Bytes &shop = shops[size_t(shopIndex)];
	ShopGuard guard(h, shop[0x28], fixedStr(&shop[0x14], 20));
	int member = 0;
	for (int i = 0; i < w.partyCount(); ++i)
		if (World::conState(w.party(i)) < 1) { member = i; break; }
	for (bool leave = false; !leave;) {
		const int k = h.shopMenu(cashLine(w, w.party(member)), member);
		if (k >= 0x3B && k <= 0x3F) selectMember(w, k, member);
		else if (k == 'B') shopBuy(w, h, shop, member);
		else if (k == 'S') shopSell(w, h, shop, member);
		else if (k == 'L' || k == 0xFF) leave = true;
	}
}

void runService(World &w, Host &h, int serviceIndex) {
	const Bytes &file = w.data.services;
	size_t base = 0;
	for (int i = 0; i < serviceIndex; ++i) {
		if (base + 0x2C > file.size()) return;
		base += 0x2C + 0x20 * size_t(file[base + 0x2A] | (file[base + 0x2B] << 8));
	}
	if (base + 0x2C > file.size()) return;
	const int count = file[base + 0x2A] | (file[base + 0x2B] << 8);
	ShopGuard guard(h, file[base + 0x28], fixedStr(&file[base + 0x14], 20));
	int member = 0;
	for (int i = 0; i < w.partyCount(); ++i)
		if (World::conState(w.party(i)) < 5) { member = i; break; }
	int top = 0;
	for (bool leave = false; !leave;) {
		Member &m = w.party(member);
		const Profession &p = w.data.archetypes.professions().at(m.profession());
		ShopList list;
		list.title = "Which service?\r  Service         Price";
		list.firstRow = 2;
		for (int i = 0; i < count; ++i) {
			const uint8_t *row = &file[base + 0x2C + 0x20 * size_t(i)];
			char buf[40];
			std::snprintf(buf, sizeof buf, "%-16.16s %6u", fixedStr(row, 16).c_str(), unsigned(rd32(row + 0x16)));
			list.rows.push_back(buf);
		}
		const int pick = h.shopPick(cashLine(w, m), member, list, top);
		if (pick == kShopCancel) break;
		if (pick < 0) { selectMember(w, 0x3B - 2 - pick, member); continue; }
		const uint8_t *row = &file[base + 0x2C + 0x20 * size_t(pick)];
		const uint8_t effectKind = row[0x14], effectParam = row[0x15];
		const uint32_t cost = rd32(row + 0x16);
		const uint8_t reqKind = row[0x1A], reqIdx = row[0x1B];
		const uint32_t reqValue = rd32(row + 0x1C);

		uint64_t have = 0;
		switch (reqKind) {
		case 0: have = m.b[0x4E]; break;
		case 1: have = m.exp(); break;
		case 2: have = uint16_t(m.hp()); break;
		case 3: have = uint16_t(m.hpMax()); break;
		case 4: have = m.b[0x18 + reqIdx]; break;
		case 5: have = m.b[0x24 + reqIdx]; break;
		case 6: have = m.b[0x34 + reqIdx]; break;
		default: have = 0; break;
		}
		if (cost > w.disk.cash) { h.shopMessage("You do not have the funds for that.", member); continue; }
		if (have < reqValue) { h.shopMessage("That service is not available to you at this time.", member); continue; }

		bool ok = false;
		const uint8_t skillCap = p.raw[0x2C + (w.data.hdspct.at(0x3E6) | (w.data.hdspct.at(0x3E7) << 8))];
		switch (effectKind) {
		case 0: if (m.b[0x4E] < 100) { ++m.b[0x4E]; ok = true; } break;
		case 1: if (m.exp() < 9999999u) { m.setU32(0x5A, m.exp() + 1); ok = true; } break;
		case 2: if (m.hp() < m.hpMax()) { m.setHp(m.hp() + 1); ok = true; } break;
		case 3: if (uint16_t(m.hpMax()) < (p.raw[0x74] | (p.raw[0x75] << 8))) { m.setHpMax(m.hpMax() + 1); ok = true; } break;
		case 4: if (p.raw[0x2C + reqIdx] > m.b[0x18 + effectParam]) { ++m.b[0x18 + effectParam]; ok = true; } break;
		case 5: if (skillCap > m.b[0x24 + effectParam]) { ++m.b[0x24 + effectParam]; ok = true; } break;
		case 6: if (skillCap > m.b[0x34 + effectParam]) { ++m.b[0x34 + effectParam]; ok = true; } break;
		case 7:
			if (m.b[0x58] & (1u << effectParam)) {
				m.b[0x58] &= uint8_t(~(1u << effectParam));
				if (effectParam == 7) m.b[0x21] = m.b[0x54] = m.b[0x57] = m.b[0x53] = 0;
				ok = true;
			}
			break;
		}
		if (ok) w.disk.cash -= cost;
		else h.shopMessage("You have no need for this service.", member);
	}
}

} // namespace fod
