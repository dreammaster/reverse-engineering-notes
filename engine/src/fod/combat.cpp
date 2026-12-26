// Ports of the KEH.EXE combat primitives. Names in comments refer to the IDB function names.
#include "fod/combat.h"
#include "fod/msqsort.h"
#include "fod/party.h"
#include <algorithm>
#include <cstdlib>

namespace fod {

namespace {
int16_t rd16(const uint8_t *p) { return int16_t(p[0] | (p[1] << 8)); }
void wr16(uint8_t *p, int v) { p[0] = uint8_t(v); p[1] = uint8_t(v >> 8); }
}

int16_t Combat::targetHpValue() const { return _hpPtr ? rd16(_hpPtr) : 0; }
void Combat::addTargetHp(int delta) { if (_hpPtr) wr16(_hpPtr, rd16(_hpPtr) + delta); }

int Combat::distanceToParty(int x, int y) const {
	// KEH distanceToParty: smallest square radius 1..63 around the party containing (x, y)
	for (int r = 1; r < 64; ++r)
		if (std::abs(x - _w.disk.mapX) <= r && std::abs(y - _w.disk.mapY) <= r) return r;
	return 63;
}

// ---------------------------------------------------------------- targets
bool Combat::pickWeakestInGroup(const Combatant &c) {
	EnemyGroup &g = _w.map->groups().at(c.tIndex);
	uint8_t *slot = &g.raw[0xE + 0x16 * c.tSub];
	const int count = slot[0xF];
	bool any = false;
	for (int i = 0; i < count; ++i)
		if (rd16(slot + 2 + 2 * i) > 0) any = true;
	if (!any) return false;
	int best = 0;
	for (int i = 0; i < count; ++i) {
		const int v = rd16(slot + 2 + 2 * i);
		if (v > 0 && rd16(slot + 2 + 2 * best) > v) best = i;
	}
	// KEH starts with index 0 even when its hp is <= 0; mirror that by re-checking
	if (rd16(slot + 2 + 2 * best) <= 0) {
		for (int i = 0; i < count; ++i) if (rd16(slot + 2 + 2 * i) > 0) { best = i; break; }
	}
	_weakestIdx = best;
	_hpPtr = slot + 2 + 2 * best;
	_targetNameType = 0;
	const EnemyDef &e = _w.data.archetypes.enemies().at(slot[0]);
	_xpReward = e.xpPerLevel * slot[1];
	return true;
}

void Combat::selectTarget(const Combatant &c) {
	_targetNameType = 0;
	_xpReward = 0;
	if (c.tType == 1) {
		Monster &m = _w.map->monsters().at(c.tIndex);
		_hpPtr = &m.raw[0x44];
		const Profession &p = _w.data.archetypes.professions().at(m.raw[0x48]);
		_xpReward = p.xpFactor * m.raw[0x4E];
		_targetNameType = m.raw[0x50] & 3;
	} else if (c.tType == 2) {
		if (!pickWeakestInGroup(c)) { _dummyHp[0] = _dummyHp[1] = 0; _hpPtr = _dummyHp; }
	} else {
		_hpPtr = &_w.party(c.tIndex).b[0x44];
	}
}

bool Combat::combatantPos(const Combatant &c, int &x, int &y, int &hp) const {
	if (c.type == 1) {
		const Monster &m = _w.map->monsters().at(c.index);
		x = int8_t(m.raw[0x60]); y = int8_t(m.raw[0x61]);
		hp = rd16(&m.raw[0x44]);
		return true;
	}
	if (c.type == 2) {
		const EnemyGroup &g = _w.map->groups().at(c.index);
		const uint8_t *slot = &g.raw[0xE + 0x16 * c.sub];
		x = int8_t(slot[0x10]); y = int8_t(slot[0x11]);
		hp = 0;
		for (int i = 0; i < slot[0xF]; ++i) {
			const int v = rd16(slot + 2 + 2 * i);
			if (v > 0) { hp = v; break; }
		}
		return true;
	}
	return false;
}

std::string Combat::attackerName(const Combatant &c) const {
	if (!_attackerOverride.empty()) return _attackerOverride;
	if (c.type == 0) return _w.party(c.index).name();
	if (c.type == 1) return _w.map->monsters().at(c.index).name();
	const EnemyGroup &g = _w.map->groups().at(c.index);
	return _w.data.archetypes.enemies().at(g.raw[0xE + 0x16 * c.sub]).name;
}

std::string Combat::targetName(const Combatant &c) const {
	if (c.tType == 0) return _w.party(c.tIndex).name();
	if (c.tType == 1) return _w.map->monsters().at(c.tIndex).name();
	const EnemyGroup &g = _w.map->groups().at(c.tIndex);
	return _w.data.archetypes.enemies().at(g.raw[0xE + 0x16 * c.tSub]).name;
}

int Combat::armorClassOf(const Combatant &c) const {
	if (c.tType == 0) return _w.armorClass(_w.party(c.tIndex));
	return 0;
}

// ---------------------------------------------------------------- rollAttack (0x12F62)
int Combat::rollAttack(const Combatant &c, int &totalDamage, int &wound) {
	const auto &profs = _w.data.archetypes.professions();
	const auto &enemies = _w.data.archetypes.enemies();
	const int aScale = 1, bScale = 2;   // GLOBALS header scale bytes (scaleA=1, scaleB=2)

	int weaponItem = 0xFF, ammoType = 0;
	int dmgMin = 0, dmgMax = 0, hit = 0, strBonus = 0;
	int woundChance = 0, woundType = 1;
	const Member *attackerMember = nullptr;
	const uint8_t *attackerRaw = nullptr;   // member or monster bytes (shared layout)
	int tx = 0, ty = 0;
	int enemyId = 0;

	if (c.type == 0) {
		const Member &m = _w.party(c.index);
		attackerMember = &m;
		attackerRaw = m.b.data();
		const uint8_t readied = m.b[0x4A];
		weaponItem = readied != 0xFF ? m.b[0x62 + 6 * readied] : 0xFF;
		ammoType = weaponItem != 0xFF ? m.b[0x63 + 6 * readied] : 0;
		shots = m.b[0x146];   // KEH reads the rounds left to fire on every roll
		const Profession &p = profs.at(m.profession());
		dmgMin = p.dmgMin; dmgMax = p.dmgMax;
		strBonus = World::attrBonus(m.attr(0)) * 2;
		hit = m.b[0x34 + 4] * 2 + m.b[0x51] + (World::attrBonus(m.attr(2)) + World::attrBonus(m.attr(6))) * 2;
	} else if (c.type == 1) {
		const Monster &m = _w.map->monsters().at(c.index);
		attackerRaw = m.raw.data();
		const uint8_t readied = m.raw[0x4A];
		weaponItem = readied != 0xFF ? m.raw[0x53 + readied] : 0xFF;
		const Profession &p = profs.at(m.raw[0x48]);
		dmgMin = p.dmgMin; dmgMax = p.dmgMax;
		strBonus = World::attrBonus(m.raw[0x18]) * 2;
		hit = m.raw[0x38] * 2 + m.raw[0x51] + (World::attrBonus(m.raw[0x1A]) + World::attrBonus(m.raw[0x1E])) * 2;
		tx = int8_t(m.raw[0x60]); ty = int8_t(m.raw[0x61]);
	} else {
		const EnemyGroup &g = _w.map->groups().at(c.index);
		const uint8_t *slot = &g.raw[0xE + 0x16 * c.sub];
		weaponItem = slot[0x13];
		tx = int8_t(slot[0x10]); ty = int8_t(slot[0x11]);
		enemyId = slot[0];
		const EnemyDef &e = enemies.at(enemyId);
		dmgMin = e.dmgMin; dmgMax = e.dmgMax;
		hit = e.hitPct;
		woundChance = e.woundChance;
		woundType = e.woundType;
	}

	// ---- defender ----
	int evasion = 0, defArmorItem = 0xFF, defBaseAC = 0, deathThreshold = 0;
	if (c.tType == 0) {
		const Member &t = _w.party(c.tIndex);
		evasion = defence[c.tIndex] + 2 * (t.b[0x34 + 12] + t.b[0x34 + 15] + World::attrBonus(t.attr(6)));
		deathThreshold = -60;
	} else if (c.tType == 1) {
		const Monster &t = _w.map->monsters().at(c.tIndex);
		defArmorItem = t.raw[0x4B] != 0xFF ? t.raw[0x53 + t.raw[0x4B]] : 0xFF;
		defBaseAC = profs.at(t.raw[0x48]).baseAC;
		evasion = (t.raw[0x1A] + World::attrBonus(t.raw[0x1E])) * 2;
		tx = int8_t(t.raw[0x60]); ty = int8_t(t.raw[0x61]);
	} else {
		const EnemyGroup &g = _w.map->groups().at(c.tIndex);
		const uint8_t *slot = &g.raw[0xE + 0x16 * c.tSub];
		const EnemyDef &e = enemies.at(slot[0]);
		defBaseAC = e.armor;
		evasion = e.evasion;
		tx = int8_t(slot[0x10]); ty = int8_t(slot[0x11]);
	}

	// ---- weapon ----
	if (weaponItem != 0xFF) {
		const ItemDef &it = _w.item(weaponItem);
		const WeaponDef &wd = _w.weaponOf(weaponItem);
		woundChance = it.woundChance;
		woundType = it.uniqueBit;
		strBonus = 0;
		if (wd.flags() & 2) {
			const FireMode &fm = wd.modes.at(std::min<size_t>(size_t(ammoType), wd.modes.size() - 1));
			dmgMin = fm.dmgMin; dmgMax = fm.dmgMax;
			const int dist = distanceToParty(tx, ty);
			hit = fm.hitPct[std::min(dist, 10) - 1];
		} else {
			dmgMin = wd.raw[0x14] | (wd.raw[0x15] << 8);
			dmgMax = wd.raw[0x16] | (wd.raw[0x17] << 8);
			hit = wd.raw[0x19];
			if (attackerRaw) strBonus = wd.raw[0x1C] * World::attrBonus(attackerRaw[0x18]);
		}
		if (attackerRaw) {
			hit += wd.raw[0x1E] * World::attrBonus(attackerRaw[0x1A]);
			hit += wd.raw[0x22] * World::attrBonus(attackerRaw[0x1E]);
			for (int i = 0; i < 16; ++i) hit += wd.raw[0x28 + i] * attackerRaw[0x34 + i];
		}
		// KEH: bare-handed attackers skip these too
		if (c.type == 2) hit += enemies.at(enemyId).evasion;
		if (fireMode == 1) hit += 10;
		else if (fireMode == 2) hit += 20;
	}
	hit -= evasion;
	if (hit < 0) hit = 0;
	if (calcOnly) return hit;
	if (sureHit > 0) hit = 100;

	// ---- armour ----
	int ac;
	if (c.tType == 0) ac = _w.armorClass(_w.party(c.tIndex));
	else if (defArmorItem != 0xFF) ac = _w.item(defArmorItem).weaponDef;
	else ac = defBaseAC;
	// KEH does this arithmetic unsigned: a negative strength bonus larger than the damage wraps to a huge number
	if (uint16_t(ac * aScale) >= uint16_t(dmgMax + strBonus)) return 3;   // cannot penetrate

	totalDamage = 0;
	int hits = 0;
	for (int shot = 0; shot < shots; ++shot) {
		if (c.type == 0 && weaponItem != 0xFF && sureHit == 0) {
			useUpAmmo(c.index, _w.party(c.index).b[0x4A]);
			uint8_t &left = _w.party(c.index).b[0x146];
			--left;   // as KEH: can pass zero, when the shot counter bug keeps a burst going
		}
		if (hit < _w.rng.range(1, 100)) continue;       // missed this shot
		if (c.type == 0) {
			Member &m = _w.party(c.index);
			if (weaponItem == 0xFF) {
				m.b[0x22] = trySkillImprove(c.index, 0x14);
				m.b[0x23] = 0x14;
			} else {
				const WeaponDef &wd = _w.weaponOf(weaponItem);
				for (int i = 0; i < 16; ++i)
					if (m.b[0x34 + i] && wd.raw[0x28 + i]) {
						m.b[0x22] = trySkillImprove(c.index, i + 0x10);
						m.b[0x23] = uint8_t(i + 0x10);
					}
				// KEH bug: the loop above reuses the shot counter, so after a hit only shots past the 17th remain
				shot = 16;
			}
		}
		++hits;
		const int absorb = _w.rng.range(aScale * ac, bScale * ac);
		int dmg = int16_t(uint16_t(uint16_t(_w.rng.range(dmgMin, dmgMax) + strBonus) / std::max(divisor, 1) - absorb));
		if (dmg < 0) dmg = 0;
		if (dmg > 0) {
			if (woundChance >= _w.rng.range(1, 100)) wound = woundType + 1;
			totalDamage += dmg;
			if (targetHpValue() - totalDamage <= deathThreshold) return 4;
		}
	}
	if (hits == 0) return 0;
	return totalDamage == 0 ? 1 : 2;
}

// KEH trySkillImprove (0x1969F): bump the use counter of skill idx; on overflow raise the skill if the attribute allows.
int Combat::trySkillImprove(int slot, int skill) { return _w.trySkillImprove(slot, skill); }

void Combat::useUpAmmo(int slot, int itemSlot) {
	Member &m = _w.party(slot);
	const int item = m.b[0x62 + 6 * itemSlot];
	const WeaponDef &wd = _w.weaponOf(item);
	if (wd.flags() & 2) {
		if (wd.flags() & 1) {
			--m.b[0x64 + 6 * itemSlot];
		} else {
			int next = 0xFF;
			if (m.b[0x4A] != 0xFF) next = m.b[0x62 + 6 * m.b[0x4A]];
			_w.removeItemSlot(m, itemSlot, 0xFF);
			if (next != 0xFF)
				for (int i = 0; i < m.itemCount(); ++i)
					if (m.b[0x62 + 6 * i] == next) { m.b[0x4A] = uint8_t(i); break; }
		}
	}
}

// ---------------------------------------------------------------- resolveAttack (0x13C29)
int Combat::resolveAttack(const Combatant &c) {
	int damage = 0, wound = 0;
	const int result = rollAttack(c, damage, wound);
	if (calcOnly) return result;

	const std::string verb = _verb.empty() ? std::string("attacks") : _verb;
	const std::string line = attackerName(c) + " " + verb + " " + targetName(c);

	static const char *kWhom[4] = {"it", "him", "her", "it"};
	switch (result) {
	case 0:
		_h.print(line + " and misses.\r\r");
		if (c.tType == 0 && _w.party(c.tIndex).hp() > 0 && trySkillImprove(c.tIndex, 0x1C))
			_h.skillRaised(_w.party(c.tIndex).name(), 0x1C, _w.party(c.tIndex).b[0x24 + 0x1C]);
		break;
	case 1:
		_h.print(line + " but fails to inflict any damage.\r\r");
		break;
	case 2: case 4:
		_h.print(line);
		if (c.tType == 0) {
			Member &t = _w.party(c.tIndex);
			_w.damageMember(t, damage);
			if (result == 4) {
				_h.print(std::string(" and kills ") + kWhom[t.u8(0x50) & 3] + "!\r\r");
			} else {
				_h.print(" for " + std::to_string(damage) + " pts damage.\r\r");
				if (wound) {
					--wound;
					if (wound == 7) {
						exposeToMutagens(_w, t, 100);
						_h.print(t.name() + " has been exposed to mutagens!\r");
					}
					else if (!(t.status() & (1u << wound))) {
						t.status() |= uint8_t(1u << wound);
						const char *what = reinterpret_cast<const char *>(_w.data.hdspct.data() + 0x3EE + 0x16 * size_t(wound));
						_h.print(t.name() + " has become " + std::string(what, strnlen(what, 0x16)) + "!\r");
					}
				}
			}
		} else {
			addTargetHp(-damage);
			if (result == 4) {
				_h.print(std::string(" and wastes ") + kWhom[_targetNameType & 3] + "!\r\r");
				if (c.type == 0) xpAccum[c.index] += _xpReward;
				removeDefeated(c);
			} else {
				_h.print(" for " + std::to_string(damage) + " pts damage.\r\r");
			}
		}
		break;
	case 3:
		_h.print(attackerName(c) + " 's weapon is useless against " + targetName(c) + ".\r\r");
		break;
	}
	return result;
}

// KEH removeDefeatedFromMap (0x13B70): a defeated monster is marked dead; a group slot only clears its map bit once empty.
void Combat::removeDefeated(const Combatant &c) {
	if (c.tType == 1) {
		Monster &m = _w.map->monsters().at(c.tIndex);
		_w.disk.tail[m.raw[0x49]] |= 2;
		if (_w.map->inBounds(int8_t(m.raw[0x5B]), int8_t(m.raw[0x5C]))) {
			MapCell &cell = _w.map->cell(int8_t(m.raw[0x5B]), int8_t(m.raw[0x5C]));
			cell.tile &= 0x07FF;
		}
	}
}

bool Combat::checkWeaponMalfunction(int slot, const std::string &attackLine) {
	Member &m = _w.party(slot);
	if (m.b[0x4A] == 0xFF) return false;
	const int item = m.b[0x62 + 6 * m.b[0x4A]];
	const WeaponDef &wd = _w.weaponOf(item);
	if (wd.reliability() >= _w.rng.range(1, 100)) return false;
	if (wd.flags() & 2) {
		if (wd.flags() & 1) {
			m.b[0x65 + 6 * m.b[0x4A]] |= 1;
			_h.print(m.name() + "'s weapon has jammed!\r\r");
			return true;
		}
		if (sureHit > 0) {
			_h.print(attackLine + " but it fails to detonate.\r\r");
			useUpAmmo(slot, m.b[0x4A]);
		}
		return true;   // anything else thrown just does nothing
	}
	_h.print(m.name() + "'s weapon has broken!\r\r");
	_w.removeItemSlot(m, m.b[0x4A], 0xFF);
	return true;
}

// KEH applyMonsterHitReaction: shooting a monster that was not hostile forfeits its experience (or costs it, for one
// that never fights) and turns it hostile.
void Combat::hitReaction(Monster &m) {
	uint8_t &st = m.raw[0x5D];
	if (st == 0 || st == 0xFF) {
		_xpReward = uint32_t(0) - _xpReward;
		st = 0xFF;
	} else if (st < 0x3D) {
		_xpReward = 0;
		st = uint8_t(st + 0x3C);
	} else if (st < 0x79) {
		_xpReward = 0;
	}
}

// KEH memberAttack (0x1459F).
void Combat::memberAttack(int slot, const Combatant &rec) {
	Member &m = _w.party(slot);
	if (!_w.isActive(m)) return;
	selectTarget(rec);
	if (targetHpValue() <= 0) {
		_h.print(targetName(rec) + " manages to hold back.\r\r");
		return;   // the fire mode of the last attack stays in force (it decides who must reload)
	}
	if (rec.tType == 1) hitReaction(_w.map->monsters().at(rec.tIndex));
	setupAttack(rec);
	const std::string line = attackerName(rec) + " " + _verb + " " + targetName(rec);
	if (checkWeaponMalfunction(slot, line)) return;
	auto spend = [&]() {
		if (m.b[0x4A] != 0xFF) useUpAmmo(slot, m.b[0x4A]);
	};
	if (sureHit > 0) {   // a blast: one charge, the target and everything around it
		calcOnly = true;
		const int chance = resolveAttack(rec);
		calcOnly = false;
		if (chance >= _w.rng.range(1, 100)) divisor = 2;   // as KEH: a good roll halves the damage
		resolveAttack(rec);
		_attackerOverride = "The blast";
		_verb = "also pounds";
		attackNearby(rec);
		_attackerOverride.clear();
		spend();
		return;
	}
	Combatant r = rec;
	for (;;) {
		const int res = resolveAttack(r);
		if (res != 4 || m.b[0x146] == 0 || !retarget(r)) break;
		_verb = "also fires at";
	}
	// (bare-handed, KEH goes on to decrement a byte far outside the record; that is not reproduced)
	for (int i = 0; i < m.b[0x146]; ++i) spend();   // the rest of a burst is wasted; KEH leaves the count as it is
}

// KEH attackNearbyTargets: the rest of the target's group slot, then every enemy within the blast radius of the target.
void Combat::attackNearby(const Combatant &primary) {
	auto groupSlot = [&](const Combatant &c) { return &_w.map->groups().at(c.tIndex).raw[0xE + 0x16 * c.tSub]; };
	auto pound = [&](const Combatant &r, int skip) {
		uint8_t *slot = groupSlot(r);
		for (int i = 0; i < slot[0xF]; ++i)
			if (i != skip && rd16(slot + 2 + 2 * i) > 0) {
				_hpPtr = slot + 2 + 2 * i;
				resolveAttack(r);
			}
	};
	auto same = [](const Combatant &o, const Combatant &r) { return o.type == r.tType && o.index == r.tIndex && o.sub == r.tSub; };

	Combatant at = primary;
	at.type = primary.tType; at.index = primary.tIndex; at.sub = primary.tSub;
	int cx = 0, cy = 0, hp = 0;
	if (!combatantPos(at, cx, cy, hp)) return;
	std::vector<bool> done(list.size());
	for (size_t j = 0; j < list.size(); ++j) done[j] = same(list[j], primary);
	if (primary.tType == 2) pound(primary, _weakestIdx);
	for (int radius = 1; radius <= sureHit; ++radius)
		for (size_t j = 0; j < list.size(); ++j) {
			const Combatant o = list[j];
			int x, y;
			if (done[j] || o.type == 0 || !combatantPos(o, x, y, hp) || hp <= 0) continue;
			if (std::abs(x - cx) > radius || std::abs(y - cy) > radius) continue;
			done[j] = true;
			Combatant r = primary;
			r.tType = o.type; r.tIndex = o.index; r.tSub = o.sub;
			selectTarget(r);
			if (r.tType == 2) pound(r, -1);
			else resolveAttack(r);
		}
}

bool Combat::retarget(Combatant &r) {
	const bool autoFire = fireMode == 2;
	if (r.tType == 2) {
		if (pickWeakestInGroup(r)) return true;
	}
	if (!autoFire) return false;
	return findNearbyTarget(r);
}

bool Combat::findNearbyTarget(Combatant &r) {
	int tx = 0, ty = 0, hp = 0;
	Combatant cur = r;
	cur.type = r.tType; cur.index = r.tIndex; cur.sub = r.tSub;
	if (!combatantPos(cur, tx, ty, hp)) return false;
	for (int radius = 1; radius < 4; ++radius) {
		for (size_t j = 0; j < list.size(); ++j) {
			const Combatant &o = list[j];
			if (o.type == 0) continue;
			if (o.type == r.tType && o.index == r.tIndex && o.sub == r.tSub) continue;
			int ox, oy, ohp;
			if (!combatantPos(o, ox, oy, ohp) || ohp <= 0) continue;
			if (std::abs(ox - tx) <= radius && std::abs(oy - ty) <= radius) {
				r.tType = o.type; r.tIndex = o.index; r.tSub = o.sub;
				selectTarget(r);
				return true;
			}
		}
	}
	return false;
}

// ---------------------------------------------------------------- enemy side
int Combat::rangeBand(int weaponItem) const {
	if (weaponItem == 0xFF) return 1;
	const WeaponDef &wd = _w.weaponOf(weaponItem);
	if (!(wd.flags() & 2) || wd.modes.empty()) return 1;
	int best = 0;
	for (int i = 0; i < _w.data.globals.rangeBands() && i < 10; ++i)
		if (wd.modes[0].hitPct[i]) best = i;
	return best + 1;
}

// KEH getMaxWeaponRange: unlike rangeBand, a loaded firearm counts, in its current fire mode, and nobody is left out
int Combat::partyMaxRange() const {
	int best = 1;
	for (int i = 0; i < _w.partyCount(); ++i) {
		const Member &m = _w.party(i);
		if (m.b[0x4A] == 0xFF) continue;
		const size_t at = 0x62 + 6 * size_t(m.b[0x4A]);
		const WeaponDef &wd = _w.weaponOf(m.b[at]);
		if (!(wd.flags() & 2) && (!(wd.flags() & 1) || m.b[at + 2] == 0) ) continue;
		if (wd.modes.empty()) continue;
		const auto &pct = wd.modes[(wd.flags() & 1) ? std::min<size_t>(m.b[at + 1], wd.modes.size() - 1) : 0].hitPct;
		for (int r = 0; r < _w.data.globals.rangeBands() && r < 10; ++r)
			if (pct[r]) best = std::max(best, r + 1);
	}
	return best;
}

bool Combat::withinRadiusOfParty(int radius, int x, int y) const {
	return std::abs(x - _w.disk.mapX) <= radius && std::abs(y - _w.disk.mapY) <= radius;
}

// KEH chooseEnemyAction (0x14C0E). hp/hpMax give the health bucket; groups pass 1/100 (always the boldest bucket).
void Combat::chooseEnemyAction(size_t idx, int weaponItem, int hp, int hpMax, int behavior, int x, int y) {
	static const int kThreshold[4] = {25, 65, 90, 100};
	static const int kAttackPct[4] = {100, 66, 33, 0};
	Combatant &c = list[idx];
	c.command = 0x0E;
	c.distance = uint8_t(distanceToParty(x, y));
	if (behavior < 0x3D || behavior == 0xFF) return;
	const int pct = hpMax != 0 ? 100 * hp / hpMax : 100;
	int bucket = 0;
	while (bucket < 3 && kThreshold[bucket] < pct) ++bucket;
	int band = weaponItem != 0xFF ? rangeBand(weaponItem) : 1;
	std::vector<int> cands;
	for (int i = 0; i < _w.partyCount(); ++i)
		if (_w.party(i).hp() > -60 && withinRadiusOfParty(band, x, y)) cands.push_back(i);
	c.tType = 0;
	c.flags = 0;
	if (cands.empty()) {                 // nobody in reach: close in
		c.command = 1; c.tType = 1; c.tIndex = 1; c.tSub = 1;
		return;
	}
	if (band > 1 && weaponItem != 0xFF) {
		// the distance it would rather shoot from: where its hit chance peaks, or here if that is just as good
		const auto &pct10 = _w.weaponOf(weaponItem).modes[0].hitPct;
		int best = 0;
		for (int i = 1; i < _w.data.globals.rangeBands() && i < 10; ++i)
			if (pct10[i] >= pct10[best]) best = i;
		const int here = std::clamp(int(c.distance) - 1, 0, 9);
		if (pct10[best] == pct10[here]) best = here;
		band = best + 1;
	}
	if (c.distance == band || _w.rng.range(1, 100) <= kAttackPct[bucket]) {
		for (;;) {
			const int pick = cands[size_t(_w.rng.range(0, int(cands.size()) - 1))];
			const int chance = attackCounts[pick] > 0 ? 50 : 100;     // spread attacks over the party
			if (_w.rng.range(1, 100) <= chance) {
				++attackCounts[pick];
				c.command = 4; c.tType = 0; c.tIndex = uint8_t(pick); c.tSub = 1;
				return;
			}
		}
	}
	c.command = 1; c.tType = 0;           // reposition: tIndex = 1 means "approach"
	c.tIndex = c.distance > band ? 1 : 0;
	c.tSub = 1;
}

int Combat::buildCombatants(bool useMaxRange) {
	list.clear();
	maxSpeed = 0;
	std::fill(std::begin(attackCounts), std::end(attackCounts), 0);
	const int partyRange = partyMaxRange();
	const unsigned speedAttr = _w.data.hdspct.at(0x3E8) | (_w.data.hdspct.at(0x3E9) << 8);
	auto &monsters = _w.map->monsters();
	for (size_t i = 0; i < monsters.size(); ++i) {
		Monster &m = monsters[i];
		if (m.raw[0x5D] <= 0x3C || list.size() >= 100) continue;
		if (m.raw[0x60] == 0xFF) { m.raw[0x60] = m.raw[0x5B]; m.raw[0x61] = m.raw[0x5C]; }
		const uint8_t readied = m.raw[0x4A];
		const int item = readied == 0xFF ? 0xFF : m.raw[std::min<size_t>(0x53 + size_t(readied), m.raw.size() - 1)];
		const int band = item == 0xFF ? 1 : rangeBand(item);
		int reach = useMaxRange ? partyRange : band;
		if (useMaxRange && band > partyRange) reach = band;
		const int tx = int8_t(m.raw[0x60]), ty = int8_t(m.raw[0x61]);
		if (!withinRadiusOfParty(m.raw[0x5F], tx, ty) || !withinRadiusOfParty(reach, tx, ty)) { m.raw[0x60] = 0xFF; continue; }
		maxSpeed = std::max<unsigned>(maxSpeed, m.raw.at(0x18 + speedAttr));
		Combatant c;
		c.type = 1; c.index = uint8_t(i); c.sub = 0;
		c.speed = uint8_t(m.raw[0x1A] * 2); c.attacks = 1; c.b11 = m.raw[0x63];
		list.push_back(c);
		// KEH quirk: the range above comes from item [readied], but the AI is handed item [2 * readied] here
		// (and item [readied] again when it rethinks during the fight)
		int aiItem = readied == 0xFF ? 0xFF : m.raw[std::min<size_t>(0x53 + 2 * size_t(readied), m.raw.size() - 1)];
		// Past the item table KEH reads whatever follows it in memory; that is not reproduced
		if (aiItem != 0xFF && size_t(aiItem) >= _w.data.globals.items().size()) aiItem = item;
		chooseEnemyAction(list.size() - 1, aiItem, rd16(&m.raw[0x44]), rd16(&m.raw[0x46]), m.raw[0x5D], tx, ty);
	}
	auto &groups = _w.map->groups();
	for (size_t gi = 0; gi < groups.size(); ++gi) {
		EnemyGroup &g = groups[gi];
		if (!(g.raw[9] & 0x0F) || list.size() >= 100) continue;
		int groupBand = 1;
		for (int j = 0; j < g.raw[8]; ++j) {
			if (!(g.raw[9] & (1 << j))) continue;
			const int item = g.raw[0x0E + 0x16 * j + 0x13];
			if (item != 0xFF) groupBand = std::max(groupBand, rangeBand(item));
		}
		for (int j = 0; j < g.raw[8]; ++j) {
			if (!(g.raw[9] & (1 << j))) continue;
			uint8_t *slot = &g.raw[0x0E + 0x16 * j];
			bool engaged;
			if (g.raw[9] & (1 << (j + 4))) engaged = true;
			else {
				slot[0x10] = g.raw[2]; slot[0x11] = g.raw[3];
				int reach = useMaxRange ? partyRange : groupBand;
				if (useMaxRange && groupBand > partyRange) reach = groupBand;
				engaged = withinRadiusOfParty(g.raw[5], int8_t(slot[0x10]), int8_t(slot[0x11])) &&
				          withinRadiusOfParty(reach, int8_t(slot[0x10]), int8_t(slot[0x11]));
			}
			if (!engaged) continue;
			maxSpeed = std::max<unsigned>(maxSpeed, g.raw[0xB]);
			g.raw[9] |= uint8_t(1 << (j + 4));
			const EnemyDef &e = _w.data.archetypes.enemies().at(slot[0]);
			Combatant c;
			c.type = 2; c.index = uint8_t(gi); c.sub = uint8_t(j);
			c.speed = e.raw[0x3D]; c.attacks = e.raw[0x34]; c.b11 = e.raw[0x3E];
			list.push_back(c);
			chooseEnemyAction(list.size() - 1, slot[0x13], 1, 100, 0x79, int8_t(slot[0x10]), int8_t(slot[0x11]));
		}
	}
	msQsort(list.data(), list.size(), [](const Combatant &x, const Combatant &y) { return x.distance - y.distance; });
	return int(list.size());
}

// KEH sortCombatants: by command, then speed (descending), then type/index.
// KEH sortCombatants: by command, then by speed within a command, then by type and index within a speed. Each step is
// its own qsort of that run, so combatants equal in all of these (the slots of one group) keep the order qsort leaves.
void Combat::sortCombatants() {
	msQsort(list.data(), list.size(), [](const Combatant &a, const Combatant &b) { return a.command - b.command; });
	size_t start = 0;
	while (start < list.size()) {
		size_t end = start + 1;
		while (end < list.size() && list[end].command == list[start].command) ++end;
		msQsort(&list[start], end - start, [](const Combatant &a, const Combatant &b) { return b.speed - a.speed; });
		for (size_t run = start; run < end;) {
			size_t next = run + 1;
			while (next < end && list[next].speed == list[run].speed) ++next;
			if (next - run > 1)
				msQsort(&list[run], next - run, [](const Combatant &a, const Combatant &b) {
					return (a.type << 8) + a.index - ((b.type << 8) + b.index);
				});
			run = next;
		}
		start = end;
	}
}

} // namespace fod
