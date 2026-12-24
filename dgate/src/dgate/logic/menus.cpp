/* What the lines of the menus in conversations do, besides leading on. Menus that only lead on have no function. */
#include "dgate/logic/logic.h"

namespace DGate {

// ---- Limbeck's Study

void Logic::menu00(int line) {
	switch (line) {
	case 1:
		lineOff(0x8001, 1);
		break;
	case 2:
		lineOff(0x8000, line);
		break;
	}
}

void Logic::menu01(int line) {
	switch (line) {
	case 1: case 2:
		lineOff(0x8001, line);
		break;
	}
}

// ---- Limbeck's Study, Limbeck

void Logic::menu02(int line) {
	switch (line) {
	case 0: case 2: case 3:
		lineOff(0x8002, line);
		break;
	case 1:
		lineOff(0x8002, line);
		lineOn(0x8002, 2);
		lineOn(0x8002, 3);
		break;
	case 4:
		if (allOff(0x8002, 0, 3))
			lineOff(0x8003, 4);
		break;
	}
}

void Logic::menu03(int line) {
	switch (line) {
	case 0: case 3: case 5: case 6:
		lineOff(0x8003, line);
		break;
	case 1:
		lineOff(0x8010, 1);
		lineOn(0x8010, 0);
		break;
	}
}

void Logic::menu04(int line) {
	switch (line) {
	case 0: case 1: case 2: case 3:
		lineOff(0x8004, line);
		break;
	case 5:
		if (allOff(0x8004, 0, 4))
			lineOff(0x8003, 2);
		break;
	}
}

void Logic::menu05(int line) {
	switch (line) {
	case 0: case 2: case 3: case 4:
		lineOff(0x8005, line);
		break;
	case 1:
		lineOff(0x8005, line);
		lineOn(0x8005, 2);
		lineOn(0x8005, 3);
		break;
	case 5:
		if (allOff(0x8005, 0, 4))
			lineOff(0x8004, 4);
		break;
	}
}

void Logic::menu06(int line) {
	switch (line) {
	case 0:
		lineOff(0x8006, line);
		lineOn(0x8006, 1);
		lineOn(0x8006, 2);
		lineOn(0x8006, 3);
		break;
	case 1: case 2: case 3: case 4: case 5:
		lineOff(0x8006, line);
		break;
	case 6:
		if (allOff(0x8006, 0, 5))
			lineOff(0x8003, 1);
		break;
	}
}

// ---- Jarre's Room

void Logic::menu08(int line) {
	switch (line) {
	case 0: case 1: case 2: case 3:
		lineOff(0x8008, line);
		break;
	}
}

void Logic::menu09(int line) {
	switch (line) {
	case 0: case 1: case 2:
		lineOff(0x8009, line);
		break;
	}
}

// ---- Jarre's Room, Jarre

void Logic::menu0A(int line) {
	switch (line) {
	case 0: case 1:
		lineOff(0x800A, line);
		break;
	case 2:
		_v.jarreTalkPostponed = 0;
		break;
	case 3:
		_v.jarreTalkPostponed = 1;
		break;
	}
}

void Logic::menu0B(int line) {
	switch (line) {
	case 0:
		lineOff(0x800B, line);
		lineOn(0x800B, 2);
		break;
	case 1: case 2:
		lineOff(0x800B, line);
		break;
	}
}

void Logic::menu0C(int line) {
	switch (line) {
	case 0: case 1: case 2: case 3:
		lineOff(0x800C, line);
		break;
	}
}

void Logic::menu0D(int line) {
	switch (line) {
	case 0: case 1: case 2: case 3: case 4:
		lineOff(0x800D, line);
		break;
	case 6:
		if (allOff(0x800D, 0, 5))
			lineOff(0x800C, 4);
		break;
	}
}

void Logic::menu0E(int line) {
	switch (line) {
	case 0: case 1: case 2:
		lineOff(0x800E, line);
		break;
	case 3: case 4:
		if (allOff(0x800E, 0, 2))
			lineOff(0x800D, 5);
		break;
	}
}

// ---- Jarre

void Logic::menu0F(int line) {
	switch (line) {
	case 0:
		lineOff(0x800F, line);
		lineOn(0x800F, 1);
		lineOn(0x8014, 3);
		break;
	case 1: case 3: case 4:
		lineOff(0x800F, line);
		break;
	case 2:
		lineOff(0x800F, line);
		lineOn(0x800F, 3);
		break;
	}
}

// ---- old dwarf

void Logic::menu10(int line) {
	switch (line) {
	case 0: case 2: case 4:
		lineOff(0x8010, line);
		break;
	case 1:
		lineOff(0x8010, line);
		lineOn(0x8011, 0);
		lineOff(0x8011, 1);
		break;
	case 3:
		lineOff(0x8010, line);
		lineOn(0x8010, 4);
		break;
	}
}

void Logic::menu11(int line) {
	switch (line) {
	case 0:
		lineOff(0x8011, line);
		lineOn(0x8011, 1);
		break;
	case 1:
		lineOff(0x8011, line);
		lineOn(0x8011, 2);
		break;
	case 2: case 4: case 5:
		lineOff(0x8011, line);
		break;
	case 3:
		lineOff(0x8011, line);
		lineOn(0x8011, 4);
		break;
	}
}

void Logic::menu12(int line) {
	switch (line) {
	case 0: case 1: case 5: case 6:
		lineOff(0x8012, line);
		break;
	case 2:
		lineOff(0x8012, line);
		lineOn(0x8012, 3);
		break;
	case 4:
		lineOff(0x8012, line);
		lineOn(0x8012, 5);
		break;
	case 7: case 8:
		if (allOff(0x8012, 0, 6))
			lineOff(0x8010, 5);
		break;
	}
}

void Logic::menu13(int line) {
	switch (line) {
	case 0:
		lineOff(0x8013, line);
		break;
	case 1:
		lineOff(0x8013, line);
		_v.dwarfAskedAboutEar = 1;
		if (_v.dwarfOfferedRepair)
			lineOn(0x8013, 2);
		break;
	case 2:
		_v.dwarfGivesElbowPipe = 1;
		lineOff(0x8013, line);
		break;
	case 3:
		lineOff(0x8013, line);
		_v.dwarfOfferedRepair = 1;
		if (_v.dwarfAskedAboutEar)
			lineOn(0x8013, 2);
		break;
	case 4: case 5:
		if (allOff(0x8013, 0, 3))
			lineOff(0x8012, 3);
		break;
	}
}

void Logic::menu14(int line) {
	switch (line) {
	case 0: case 2: case 3: case 4:
		lineOff(0x8014, line);
		break;
	}
}

void Logic::menu15(int line) {
	switch (line) {
	case 0:
		lineOff(0x8015, line);
		lineOn(0x8015, 1);
		break;
	case 1:
		lineOff(0x8015, line);
		lineOn(0x8015, 2);
		break;
	case 2: case 3: case 4: case 5:
		lineOff(0x8015, line);
		break;
	case 6:
		if (!dialogFlag(0x8015, 0) && !dialogFlag(0x8015, 1) && !dialogFlag(0x8015, 2) && !dialogFlag(0x8015, 3) && !dialogFlag(0x8015, 5))
			lineOff(0x8014, 1);
		break;
	}
}

// ---- Duke

void Logic::menu16(int line) {
	switch (line) {
	case 0: case 2:
		lineOff(0x8016, line);
		_v.dukeTalkBegun = 1;
		break;
	case 1: case 3:
		lineOff(0x8016, line);
		break;
	}
}

void Logic::menu17(int line) {
	lineOff(0x8017, line);
}

void Logic::menu18(int line) {
	switch (line) {
	case 0: case 2:
		_v.dukeTalkBegun = 1;
		break;
	}
}

void Logic::menu19(int line) {
	switch (line) {
	case 0: case 3: case 4: case 5:
		lineOff(0x8019, line);
		break;
	case 1:
		lineOff(0x8019, line);
		lineOn(0x8019, 2);
		break;
	case 2:
		lineOff(0x8019, line);
		_v.dukeGivesRing = 1;
		_x.dialogRedrawRoom = 0;
		break;
	}
}

// ---- wizard

void Logic::menu1A(int line) {
	switch (line) {
	case 0:
		lineOff(0x801A, line);
		lineOn(0x801A, 1);
		break;
	case 1: case 2: case 3: case 4:
		lineOff(0x801A, line);
		break;
	}
}

void Logic::menu1B(int line) {
	switch (line) {
	case 0: case 2: case 3: case 4:
		lineOff(0x801B, line);
		break;
	}
}

void Logic::menu1C(int line) {
	switch (line) {
	case 0: case 1: case 4: case 5: case 6:
		lineOff(0x801C, line);
		break;
	case 2:
		lineOff(0x801C, line);
		lineOn(0x801C, 3);
		break;
	case 3:
		_v.wizardTaughtShroud = 1;
		break;
	}
}

// ---- street rat

void Logic::menu21(int line) {
	switch (line) {
	case 0: case 1: case 2: case 4: case 6:
		lineOff(0x8021, line);
		break;
	case 3:
		lineOff(0x8021, line);
		lineOn(0x8021, 4);
		break;
	case 5:
		_v.streetRatDealMade = 1;
		break;
	}
}

void Logic::menu23(int line) {
	switch (line) {
	case 0: case 2: case 3: case 4:
		lineOff(0x8023, line);
		break;
	case 1:
		lineOff(0x8023, line);
		lineOn(0x8023, 2);
		lineOn(0x8023, 3);
		break;
	}
}

// ---- street rat, Rat Lair

void Logic::menu24(int line) {
	switch (line) {
	case 0: case 1: case 2: case 3:
		lineOff(0x8024, line);
		break;
	}
}

// ---- portrait

void Logic::menu25(int line) {
	switch (line) {
	case 4:
		lineOff(0x8025, line);
		break;
	}
}

void Logic::menu26(int line) {
	switch (line) {
	case 4:
		lineOn(0x802B, 4);
		lineOff(0x802B, 5);
		break;
	case 5:
		lineOff(0x8026, line);
		lineOn(0x8026, 4);
		break;
	case 6:
		_x.amuletWasTaken = 1;
		break;
	}
}

void Logic::menu29(int line) {
	switch (line) {
	case 0: case 1: case 3: case 4:
		lineOff(0x802B, 4);
		lineOn(0x802B, 5);
		break;
	}
}

void Logic::menu2A(int line) {
	switch (line) {
	case 0: case 2: case 3: case 4:
		lineOff(0x802B, 4);
		lineOn(0x802B, 5);
		break;
	}
}

void Logic::menu2B(int line) {
	switch (line) {
	case 4:
		_v.portraitAmuletTaken = 1;
		break;
	}
}

// ---- bartender

void Logic::menu2C(int line) {
	switch (line) {
	case 4: case 5:
		lineOff(0x802C, line);
		break;
	case 6:
		_w.setAttr(Obj::Tavern171, kAttrOwn);
		lineOff(0x802C, line);
		break;
	}
}

void Logic::menu2E(int line) {
	switch (line) {
	case 0: case 1: case 3:
		lineOff(0x802C, 0);
		lineOff(0x802C, 2);
		lineOn(0x802C, 1);
		lineOn(0x802C, 3);
		break;
	}
}

void Logic::menu2F(int line) {
	switch (line) {
	case 0: case 1: case 2: case 3:
		lineOff(0x802C, 0);
		lineOff(0x802C, 2);
		lineOn(0x802C, 1);
		lineOn(0x802C, 3);
		break;
	}
}

void Logic::menu30(int line) {
	switch (line) {
	case 0: case 1: case 2:
		lineOff(0x8030, line);
		break;
	case 4:
		_v.bartenderDrinkBought = 1;
		_w.move(Obj::Money, Obj::None, 0);
		break;
	}
}

void Logic::menu31(int line) {
	switch (line) {
	case 0: case 1: case 3:
		lineOff(0x802C, 0);
		lineOff(0x802C, 2);
		lineOn(0x802C, 1);
		lineOn(0x802C, 3);
		break;
	}
}

void Logic::menu32(int line) {
	switch (line) {
	case 0: case 1: case 2: case 3:
		lineOff(0x802C, 0);
		lineOff(0x802C, 2);
		lineOn(0x802C, 1);
		lineOn(0x802C, 3);
		break;
	}
}

void Logic::menu33(int line) {
	switch (line) {
	case 0:
		lineOff(0x8033, line);
		lineOff(0x8033, 1);
		lineOff(0x8033, 2);
		lineOn(0x8033, 3);
		break;
	case 1:
		lineOff(0x8033, 0);
		lineOff(0x8033, line);
		lineOff(0x8033, 2);
		lineOn(0x8033, 3);
		break;
	case 2:
		lineOff(0x8033, 0);
		lineOff(0x8033, 1);
		lineOff(0x8033, line);
		lineOn(0x8033, 3);
		break;
	}
}

// ---- jewel sack, bartender

void Logic::menu35(int line) {
	switch (line) {
	case 0:
		lineOff(0x8035, line);
		lineOn(0x8035, 1);
		break;
	case 1: case 2: case 3: case 4: case 6: case 7:
		lineOff(0x8035, line);
		break;
	case 5:
		lineOff(0x8035, line);
		lineOff(0x8035, 6);
		lineOn(0x8035, 7);
		break;
	}
}

void Logic::menu36(int line) {
	lineOff(0x8036, line);
}

// ---- jewel sack, bartender, Hugh

void Logic::menu37(int line) {
	switch (line) {
	case 0:
		lineOff(0x8037, line);
		lineOn(0x8037, 1);
		break;
	case 2: case 3: case 4:
		lineOff(0x8037, line);
		break;
	case 5:
		_v.hughOfferedAmulet = 1;
		break;
	}
}

void Logic::menu38(int line) {
	switch (line) {
	case 0: case 1: case 2:
		lineOff(0x8038, line);
		break;
	case 3:
		if (allOff(0x8038, 0, 2)) {
			lineOff(0x8037, 0);
			lineOff(0x8037, 1);
		}
		break;
	}
}

// ---- Kitchen

void Logic::menu39(int line) {
	lineOff(0x8039, line);
}

void Logic::menu3A(int line) {
	lineOff(0x803A, line);
}

void Logic::menu3B(int line) {
	switch (line) {
	case 1:
		_v.kitchenWorkRefused = 1;
		break;
	}
}

void Logic::menu3C(int line) {
	switch (line) {
	case 0: case 1: case 2: case 3:
		lineOff(0x803C, line);
		break;
	}
}

// ---- Kitchen

void Logic::menu3D(int line) {
	switch (line) {
	case 0: case 1:
		lineOff(0x803D, line);
		break;
	case 2: case 3:
		_v.kitchenWorkRefused = 1;
		break;
	}
}

// ---- elf prince

void Logic::menu3E(int line) {
	switch (line) {
	case 0: case 1: case 2: case 3:
		lineOff(0x803E, line);
		break;
	}
}

void Logic::menu3F(int line) {
	lineOff(0x803F, line);
}

void Logic::menu40(int line) {
	switch (line) {
	case 0:
		lineOff(0x8040, line);
		lineOn(0x8040, 1);
		break;
	case 2: case 3: case 4: case 5: case 6:
		lineOff(0x8040, line);
		break;
	case 7:
		_v.princeOfferDeclined = 1;
		break;
	}
}

void Logic::menu42(int line) {
	switch (line) {
	case 0: case 1:
		lineOff(0x8042, line);
		break;
	case 2:
		_v.princeDistrustsYou = 1;
		break;
	}
}

void Logic::menu43(int line) {
	switch (line) {
	case 0:
		lineOff(0x8043, line);
		break;
	case 1:
		lineOff(0x8040, 7);
		lineOn(0x8040, 8);
		break;
	}
}

void Logic::menu44(int line) {
	switch (line) {
	case 0:
		lineOff(0x8044, line);
		break;
	case 1:
		lineOff(0x8044, line);
		lineOn(0x8044, 2);
		lineOff(0x8049, 4);
		lineOn(0x8049, 5);
		_v.princeStaffAsked = 1;
		break;
	case 2:
		lineOff(0x8044, line);
		lineOn(0x8049, 2);
		lineOff(0x8049, 5);
		_v.princeStaffReasonAsked = 1;
		break;
	case 3:
		if (allOff(0x8044, 0, 2)) {
			lineOff(0x8040, 0);
			lineOff(0x8040, 1);
		}
		break;
	}
}

void Logic::menu46(int line) {
	switch (line) {
	case 0:
		lineOff(0x8046, line);
		lineOff(0x804C, 0);
		lineOn(0x8046, 3);
		lineOn(0x804C, 3);
		break;
	case 1: case 5:
		lineOff(0x8046, line);
		break;
	case 2:
		lineOff(0x8046, line);
		lineOff(0x804C, 2);
		lineOn(0x8046, 4);
		lineOn(0x804C, 4);
		lineOn(0x8049, 7);
		break;
	case 3:
		lineOff(0x8046, line);
		lineOn(0x8049, 3);
		lineOff(0x804C, 3);
		break;
	case 4:
		lineOff(0x8046, line);
		lineOff(0x804C, 4);
		lineOn(0x8046, 5);
		lineOn(0x804C, 5);
		princeStillWants();
		break;
	case 6:
		if (allOff(0x8046, 0, 5)) {
			lineOff(0x8049, 2);
			lineOff(0x8049, 5);
		}
		break;
	}
}

void Logic::menu47(int line) {
	switch (line) {
	case 0:
		_v.princeDistrustsYou = 0;
		break;
	case 1: case 2:
		_v.princeDistrustsYou = 1;
		lineOff(0x8047, line);
		break;
	case 3:
		_v.princeDistrustsYou = 1;
		break;
	}
}

void Logic::menu49(int line) {
	switch (line) {
	case 0:
		lineOff(0x8049, line);
		lineOn(0x8049, 1);
		break;
	case 1: case 3: case 4: case 6: case 8: case 16: case 17: case 19: case 20: case 21: case 22:
		lineOff(0x8049, line);
		break;
	case 5:
		lineOff(0x8049, line);
		lineOn(0x8049, 2);
		_v.princeStaffReasonAsked = 1;
		break;
	case 7:
		lineOff(0x8049, line);
		lineOn(0x8049, 8);
		break;
	case 18:
		lineOff(0x8049, line);
		lineOn(0x8049, 19);
		break;
	}
}

void Logic::menu4A(int line) {
	switch (line) {
	case 0:
		lineOff(0x804A, line);
		lineOn(0x804A, 1);
		_v.princeStaffAsked = 1;
		break;
	case 1:
		lineOff(0x804A, line);
		lineOff(0x8049, 4);
		lineOn(0x8049, 2);
		_v.princeStaffReasonAsked = 1;
		break;
	}
}

void Logic::menu4C(int line) {
	switch (line) {
	case 0:
		lineOff(0x804C, line);
		lineOn(0x804C, 3);
		break;
	case 1:
		lineOff(0x804C, line);
		break;
	case 2:
		lineOff(0x804C, line);
		lineOn(0x804C, 4);
		lineOn(0x8049, 7);
		break;
	case 3:
		lineOff(0x804C, line);
		lineOn(0x8049, 3);
		break;
	case 4:
		lineOff(0x804C, line);
		lineOn(0x804C, 5);
		princeStillWants();
		break;
	case 5:
		lineOff(0x8049, 2);
		lineOff(0x804C, line);
		break;
	case 6:
		if (allOff(0x804C, 0, 5)) {
			lineOff(0x8049, 2);
			lineOff(0x8049, 5);
		}
		break;
	}
}

void Logic::menu4D(int line) {
	switch (line) {
	case 0: case 1: case 2: case 3: case 5:
		lineOff(0x804D, line);
		break;
	case 4:
		lineOff(0x804D, line);
		_v.princeFetchesCrystal = 1;
		break;
	}
}

// ---- Dragon Lair, Zifnab

void Logic::menu4E(int line) {
	switch (line) {
	case 0:
		lineOff(0x804E, line);
		lineOn(0x804E, 1);
		break;
	case 2:
		lineOff(0x804E, line);
		lineOn(0x804E, 3);
		break;
	case 3:
		lineOff(0x804E, line);
		lineOn(0x804E, 4);
		break;
	case 4: case 8: case 9:
		lineOff(0x804E, line);
		break;
	}
}

void Logic::menu4F(int line) {
	switch (line) {
	case 0: case 4:
		lineOff(0x804F, line);
		break;
	case 1:
		lineOff(0x804F, line);
		lineOn(0x804F, 2);
		break;
	case 2:
		lineOff(0x804F, line);
		lineOn(0x804F, 3);
		break;
	case 3:
		lineOff(0x804F, line);
		lineOn(0x804F, 4);
		break;
	case 5:
		if (allOff(0x804F, 0, 4)) {
			lineOff(0x804E, 0);
			lineOff(0x804E, 1);
		}
		break;
	}
}

void Logic::menu50(int line) {
	switch (line) {
	case 0:
		lineOff(0x8050, line);
		lineOn(0x8050, 1);
		break;
	case 1: case 3:
		lineOff(0x8050, line);
		break;
	case 2:
		lineOff(0x8050, line);
		lineOn(0x8050, 3);
		break;
	case 4:
		if (allOff(0x8050, 0, 3))
			lineOff(0x804E, 5);
		break;
	}
}

void Logic::menu51(int line) {
	switch (line) {
	case 0: case 2: case 3: case 4:
		lineOff(0x8051, line);
		break;
	case 1:
		lineOff(0x8051, line);
		lineOn(0x8051, 2);
		break;
	case 5:
		if (allOff(0x8051, 0, 4))
			lineOff(0x804E, 6);
		break;
	}
}

void Logic::menu52(int line) {
	switch (line) {
	case 1:
		_v.zifnabInsulted = 1;
		break;
	}
}

void Logic::menu53(int line) {
	switch (line) {
	case 0: case 1: case 3:
		lineOff(0x8053, line);
		break;
	case 2:
		lineOff(0x8053, line);
		lineOn(0x8053, 3);
		break;
	}
}

void Logic::menu54(int line) {
	switch (line) {
	case 0:
		lineOff(0x8054, line);
		lineOn(0x8054, 3);
		lineOn(0x8054, 7);
		lineOn(0x8054, 8);
		break;
	case 1: case 5: case 6: case 7: case 8:
		lineOff(0x8054, line);
		break;
	case 3:
		lineOff(0x8054, line);
		lineOn(0x8054, 4);
		break;
	case 4:
		lineOff(0x8054, line);
		lineOn(0x8054, 5);
		lineOn(0x8054, 6);
		break;
	case 9:
		if (!dialogFlag(0x8054, 0) && allOff(0x8053, 0, 3) && allOff(0x8054, 2, 8))
			lineOff(0x804E, 7);
		break;
	}
}

void Logic::menu55(int line) {
	switch (line) {
	case 0:
		lineOff(0x8055, line);
		lineOn(0x8055, 1);
		break;
	case 1: case 2: case 3:
		lineOff(0x8055, line);
		break;
	case 4:
		if (allOff(0x8055, 0, 3))
			lineOff(0x8054, 2);
		break;
	}
}

// ---- Zifnab

void Logic::menu57(int line) {
	switch (line) {
	case 0:
		lineOff(0x8057, line);
		lineOn(0x8057, 1);
		lineOn(0x8057, 2);
		break;
	case 1: case 2: case 3: case 4: case 5: case 7:
		lineOff(0x8057, line);
		break;
	case 6:
		lineOff(0x8057, line);
		lineOn(0x8057, 7);
		break;
	}
}

void Logic::menu58(int line) {
	switch (line) {
	case 0: case 3: case 5:
		lineOff(0x8058, line);
		break;
	case 1:
		lineOff(0x8058, line);
		lineOn(0x8058, 2);
		break;
	case 2:
		lineOn(0x8058, 3);
		lineOn(0x8058, 4);
		lineOff(0x8058, line);
		break;
	case 4:
		lineOn(0x8058, 5);
		lineOff(0x8058, line);
		break;
	case 6:
		lineOn(0x8058, 7);
		lineOff(0x8058, line);
		break;
	}
}

// ---- elf child

void Logic::menu59(int line) {
	switch (line) {
	case 0: case 2: case 3: case 4: case 6: case 7: case 11:
		lineOff(0x8059, line);
		break;
	case 1:
		lineOff(0x8059, line);
		lineOn(0x8059, 2);
		break;
	case 5:
		lineOff(0x8059, line);
		lineOn(0x8059, 6);
		break;
	case 8:
		lineOff(0x8059, line);
		lineOn(0x8059, 9);
		break;
	case 10:
		lineOff(0x8059, line);
		lineOn(0x8059, 11);
		break;
	}
}

// ---- human princess

void Logic::menu5A(int line) {
	switch (line) {
	case 0: case 1: case 3: case 5: case 6:
		lineOff(0x805A, line);
		break;
	case 4:
		lineOff(0x805A, line);
		if (!_w.isIn(Obj::BookOfPryan, Obj::HumanPrincess))
			lineOn(0x805D, 3);
		break;
	}
}

void Logic::menu5B(int line) {
	switch (line) {
	case 0:
		_v.princessPlaying = 0;
		_w.removeVerb(Obj::HumanPrincess, Verb::Listen);
		removeEvent(15);
		break;
	}
}

void Logic::menu5C(int line) {
	switch (line) {
	case 0:
		_v.princessPlaying = 1;
		_w.addVerb(Obj::HumanPrincess, Verb::Listen);
		if (!_v.princessCured)
			setEvent(15, 2);
		break;
	}
}

void Logic::menu5D(int line) {
	switch (line) {
	case 0:
		lineOff(0x805D, line);
		joinParty(Obj::HumanPrincess);
		_w.move(Obj::HumanPrincess, Obj::None, 0);
		_v.princessJoined = 1;
		lineOff(0x804D, 0);
		break;
	case 1: case 4:
		lineOff(0x805D, line);
		break;
	case 2:
		_v.princessPlaying = 1;
		_w.addVerb(Obj::HumanPrincess, Verb::Listen);
		if (!_v.princessCured)
			setEvent(15, 2);
		break;
	case 3:
		lineOff(0x805D, line);
		_w.move(Obj::BookOfPryan, Obj::HumanPrincess, 0);
		lineOn(0x805D, 2);
		lineOff(0x805D, 1);
		lineOff(0x805D, line);
		break;
	}
}

// ---- vines

void Logic::menu5E(int line) {
	switch (line) {
	case 0: case 1: case 3: case 4:
		lineOff(0x805E, line);
		break;
	}
}

void Logic::menu5F(int line) {
	switch (line) {
	case 1: case 2:
		lineOff(0x805F, line);
		break;
	}
}

void Logic::menu60(int line) {
	switch (line) {
	case 0: case 5:
		lineOff(0x8060, line);
		break;
	case 1:
		lineOff(0x8060, line);
		lineOn(0x8060, 2);
		break;
	case 3:
		lineOff(0x8060, line);
		lineOn(0x8060, 4);
		break;
	case 6:
		lineOff(0x8060, line);
		lineOn(0x8060, 7);
		break;
	}
}

void Logic::menu61(int line) {
	switch (line) {
	case 0: case 1: case 2: case 4: case 5:
		lineOff(0x8061, line);
		break;
	case 3:
		lineOff(0x8061, line);
		if (_v.dwarfGirlReturned)
			lineOn(0x8062, 4);
		take(Obj::Herbs);
		_v.herbsGiven = 1;
		_w.setAttr(Obj::Herbs, kAttrOwn);
		break;
	case 6:
		if (allOff(0x8061, 0, 5)) {
			lineOff(0x8060, 7);
			lineOff(0x8060, 6);
		}
		break;
	}
}

void Logic::menu62(int line) {
	switch (line) {
	case 0:
		lineOff(0x8062, line);
		lineOn(0x8062, 3);
		break;
	case 1: case 2: case 3: case 4:
		lineOff(0x8062, line);
		break;
	case 5:
		if (allOff(0x8062, 0, 4))
			lineOff(0x8060, 3);
		break;
	}
}

void Logic::menu63(int line) {
	switch (line) {
	case 0:
		lineOff(0x8063, line);
		lineOn(0x8063, 1);
		lineOn(0x8063, 2);
		lineOn(0x8063, 3);
		lineOn(0x8063, 4);
		break;
	case 1: case 2: case 3: case 4: case 5: case 6:
		lineOff(0x8063, line);
		break;
	case 7:
		if (allOff(0x8063, 0, 6)) {
			lineOff(0x8060, 1);
			lineOff(0x8060, 2);
		}
		break;
	}
}

void Logic::menu64(int line) {
	switch (line) {
	case 0:
		if (_v.herbsGiven)
			lineOn(0x8062, 4);
		break;
	case 1: case 2:
		lineOff(0x8064, line);
		break;
	}
}

// ---- dead worker

void Logic::menu66(int line) {
	switch (line) {
	case 0: case 1: case 2:
		lineOff(0x8066, line);
		break;
	case 3:
		_v.workerAskedToFollow = 1;
		break;
	case 4:
		lineOff(0x8066, line);
		take(Obj::Bucket);
		break;
	case 5:
		_v.workerToldToGrabSnake = 1;
		break;
	}
}

// ---- dead nanny

void Logic::menu67(int line) {
	switch (line) {
	case 0: case 2: case 3:
		lineOff(0x8067, line);
		break;
	case 1:
		_v.nannyBookDemanded = 1;
		break;
	}
}

void Logic::menu68(int line) {
	switch (line) {
	case 0: case 1: case 2: case 6:
		lineOff(0x8068, line);
		break;
	case 3:
		_v.nannyAskedToFollow = 1;
		break;
	case 4:
		_v.nannyToldToStay = 1;
		break;
	case 5:
		_v.nannyOfferedBook = 1;
		break;
	}
}

// ---- dead butler

void Logic::menu69(int line) {
	switch (line) {
	case 0:
		lineOff(0x8069, line);
		lineOn(0x8069, 1);
		break;
	case 1: case 3: case 5: case 6: case 7:
		lineOff(0x8069, line);
		break;
	}
}

void Logic::menu6A(int line) {
	switch (line) {
	case 0:
		lineOff(0x806A, line);
		lineOn(0x806A, 1);
		break;
	case 1: case 2: case 5: case 7:
		lineOff(0x806A, line);
		break;
	case 3:
		lineOff(0x806A, line);
		lineOn(0x806A, 4);
		break;
	case 4:
		lineOff(0x806A, line);
		lineOn(0x806A, 5);
		break;
	case 6:
		lineOff(0x806A, line);
		lineOn(0x806A, 7);
		break;
	case 8:
		if (allOff(0x806A, 0, 7))
			lineOff(0x8069, 2);
		break;
	}
}

void Logic::menu6B(int line) {
	switch (line) {
	case 0: case 1: case 2: case 4: case 5:
		lineOff(0x806B, line);
		break;
	case 3:
		lineOff(0x806B, line);
		lineOn(0x806B, 4);
		break;
	case 6:
		if (allOff(0x806B, 0, 5))
			lineOff(0x8069, 4);
		break;
	}
}

void Logic::menu6C(int line) {
	switch (line) {
	case 0: case 1: case 2: case 3: case 4: case 5:
		lineOff(0x806C, line);
		break;
	case 6:
		if (allOff(0x806C, 0, 5))
			lineOff(0x8069, 8);
		break;
	}
}

// ---- Edmund

void Logic::menu6D(int line) {
	switch (line) {
	case 0: case 4: case 6: case 8: case 9: case 10: case 12: case 13: case 15: case 16: case 17: case 18:
		lineOff(0x806D, line);
		break;
	case 2:
		lineOff(0x806D, line);
		joinParty(Obj::Edmund);
		_w.move(Obj::Edmund, Obj::None, 0);
		_v.edmundJoined = 1;
		lineOff(0x806D, 0);
		lineOff(0x806D, 1);
		lineOff(0x806D, line);
		lineOff(0x806D, 5);
		lineOff(0x806D, 6);
		lineOff(0x806D, 7);
		lineOff(0x806D, 8);
		lineOff(0x806D, 12);
		lineOff(0x806D, 14);
		if (dialogFlag(0x806D, 9)) {
			lineOff(0x806D, 9);
			lineOn(0x806D, 10);
		}
		if (dialogFlag(0x806D, 3)) {
			lineOff(0x806D, 3);
			lineOn(0x806D, 4);
		}
		lineOn(0x806D, 15);
		lineOn(0x806D, 19);
		break;
	case 5:
		lineOff(0x806D, line);
		lineOn(0x806D, 6);
		break;
	case 7:
		lineOff(0x806D, line);
		lineOn(0x806D, 8);
		break;
	}
}

void Logic::menu6E(int line) {
	switch (line) {
	case 1: case 2: case 3:
		lineOff(0x806E, line);
		break;
	case 4:
		if (allOff(0x806E, 0, 2))
			lineOff(0x806D, 3);
		break;
	}
}

void Logic::menu6F(int line) {
	switch (line) {
	case 0: case 1: case 3: case 4: case 5: case 6:
		lineOff(0x806F, line);
		break;
	case 2:
		lineOff(0x806F, line);
		if (!_v.landingSeenWithEdmund)
			lineOn(0x806F, 3);
		break;
	case 7:
		if (allOff(0x806F, 0, 6))
			lineOff(0x806E, 0);
		break;
	}
}

void Logic::menu70(int line) {
	switch (line) {
	case 0: case 1: case 2: case 3: case 4: case 5: case 6:
		lineOff(0x8070, line);
		break;
	case 7:
		if (allOff(0x8070, 0, 6))
			lineOff(0x806D, 11);
		break;
	}
}

// ---- Balthazar

void Logic::menu71(int line) {
	switch (line) {
	case 0:
		lineOff(0x8071, line);
		lineOn(0x8071, 1);
		break;
	case 3: case 4: case 6:
		lineOff(0x8071, line);
		break;
	case 5:
		lineOff(0x8071, line);
		lineOn(0x8071, 6);
		break;
	}
}

void Logic::menu72(int line) {
	switch (line) {
	case 0:
		lineOff(0x8072, line);
		lineOn(0x8072, 1);
		break;
	case 1:
		lineOff(0x8071, 7);
		_v.caveIllusionTold = 1;
		break;
	}
}

void Logic::menu73(int line) {
	switch (line) {
	case 1: case 2: case 3: case 4: case 5:
		lineOff(0x8073, line);
		break;
	case 6:
		if (allOff(0x8073, 0, 5))
			lineOff(0x8071, 2);
		break;
	}
}

void Logic::menu74(int line) {
	switch (line) {
	case 0:
		lineOff(0x8074, line);
		lineOn(0x8074, 1);
		break;
	case 1: case 2: case 3: case 4: case 5:
		lineOff(0x8074, line);
		break;
	case 6:
		if (allOff(0x8074, 0, 4))
			lineOff(0x8073, 0);
		break;
	}
}

void Logic::menu75(int line) {
	switch (line) {
	case 0: case 3:
		lineOff(0x8075, line);
		break;
	}
}

void Logic::menu76(int line) {
	switch (line) {
	case 0:
		_v.balthazarToldLabyrinth = 1;
		break;
	}
}

void Logic::menu79(int line) {
	switch (line) {
	case 0: case 4:
		lineOff(0x8079, line);
		if (!_v.balthazarRoleRaised) {
			lineOn(0x8079, 1);
			_v.balthazarRoleRaised = 1;
		}
		break;
	case 1:
		lineOff(0x8079, line);
		lineOn(0x8079, 2);
		break;
	case 2: case 3:
		lineOff(0x8079, line);
		break;
	case 5:
		if (allOff(0x8079, 0, 4)) {
			lineOff(0x8071, 0);
			lineOff(0x8071, 1);
		}
		break;
	}
}

// ---- Secret Cave, Balthazar

void Logic::menu7B(int line) {
	switch (line) {
	case 0: case 6: case 7:
		lineOff(0x807B, line);
		break;
	case 5:
		lineOff(0x807B, line);
		if (_w.hasAttr(Obj::SpellBook355, kAttrOwn))
			lineOn(0x807B, 6);
		break;
	case 8:
		if (allOff(0x807B, 0, 7))
			lineOff(0x8071, 8);
		break;
	}
}

void Logic::menu7C(int line) {
	switch (line) {
	case 0: case 1: case 2: case 3: case 4:
		lineOff(0x807C, line);
		break;
	case 5:
		if (allOff(0x807C, 0, 4))
			lineOff(0x807B, 4);
		break;
	}
}

void Logic::menu7D(int line) {
	switch (line) {
	case 0: case 1: case 3: case 4:
		lineOff(0x807D, line);
		break;
	case 2:
		lineOff(0x807D, line);
		lineOn(0x807D, 3);
		break;
	case 5:
		if (allOff(0x807D, 0, 4))
			lineOff(0x807B, 3);
		break;
	}
}

void Logic::menu7E(int line) {
	switch (line) {
	case 0: case 1: case 2:
		lineOff(0x807E, line);
		break;
	case 3:
		if (allOff(0x807E, 0, 2))
			lineOff(0x807B, 1);
		break;
	}
}

void Logic::menu7F(int line) {
	switch (line) {
	case 0: case 1: case 2: case 3: case 4: case 5:
		lineOff(0x807F, line);
		break;
	case 6:
		if (allOff(0x807F, 0, 5))
			lineOff(0x807B, 2);
		break;
	}
}

// ---- dead dwarf

void Logic::menu80(int line) {
	switch (line) {
	case 0:
		lineOff(0x8080, line);
		lineOn(0x8080, 1);
		break;
	case 1: case 2: case 3:
		lineOff(0x8080, line);
		break;
	case 4:
		lineOff(0x8080, line);
		lineOff(0x8081, 1);
		lineOn(0x8080, 5);
		lineOn(0x8081, 2);
		break;
	case 5:
		lineOff(0x8080, line);
		lineOff(0x8081, 2);
		break;
	case 6:
		_v.deadDwarfFollowing = 1;
		break;
	}
}

void Logic::menu81(int line) {
	switch (line) {
	case 0: case 2: case 4:
		lineOff(0x8081, line);
		break;
	case 1:
		lineOff(0x8081, line);
		lineOn(0x8081, 2);
		break;
	}
}

// ---- Palace Landing

void Logic::menu82(int line) {
	switch (line) {
	case 0: case 2: case 3: case 4: case 5: case 6: case 8:
		lineOff(0x8082, line);
		break;
	case 1:
		lineOff(0x8082, line);
		lineOn(0x8082, 2);
		break;
	case 7:
		lineOff(0x8082, line);
		lineOn(0x8082, 8);
		break;
	}
}

void Logic::menu84(int line) {
	lineOff(0x8084, line);
}

void Logic::menu86(int) {
	_stage.changePortrait(0x5582, 1);
}

// ---- Secret Cave, gamblers

void Logic::menu87(int line) {
	switch (line) {
	case 0: case 2: case 4: case 5:
		lineOff(0x8087, line);
		break;
	case 1:
		lineOff(0x8087, line);
		lineOn(0x8087, 2);
		break;
	case 3:
		lineOff(0x8087, line);
		lineOn(0x8087, 5);
		break;
	}
}

// ---- Council Chamber

void Logic::menu88(int line) {
	switch (line) {
	case 0:
		lineOff(0x8088, line);
		lineOn(0x8088, 1);
		break;
	case 1: case 2: case 4: case 5: case 6:
		lineOff(0x8088, line);
		break;
	case 3:
		lineOff(0x8088, line);
		lineOn(0x8088, 4);
		break;
	}
}

// ---- Council Chamber, Samah

void Logic::menu8B(int line) {
	switch (line) {
	case 0:
		lineOff(0x808B, line);
		lineOn(0x808B, 1);
		break;
	case 1: case 3: case 4: case 7: case 9: case 10: case 11:
		lineOff(0x808B, line);
		break;
	case 2:
		lineOff(0x808B, line);
		lineOn(0x808B, 3);
		break;
	case 6: case 8:
		lineOff(0x808B, line);
		lineOn(0x808B, 10);
		break;
	}
}

void Logic::menu8C(int line) {
	switch (line) {
	case 0: case 1: case 3: case 4:
		lineOff(0x808C, line);
		break;
	case 2:
		lineOff(0x808C, line);
		lineOn(0x808C, 3);
		lineOn(0x808C, 4);
		break;
	case 5:
		if (allOff(0x808C, 0, 4))
			lineOff(0x808B, 5);
		break;
	}
}

void Logic::menu8D(int line) {
	switch (line) {
	case 0: case 2:
		lineOff(0x808D, line);
		break;
	case 1:
		lineOff(0x808D, line);
		lineOn(0x808D, 2);
		break;
	case 3:
		if (allOff(0x808D, 0, 2))
			lineOff(0x808B, 12);
		break;
	}
}

// ---- headman

void Logic::menu8F(int line) {
	switch (line) {
	case 1: case 2: case 3:
		lineOff(0x808F, line);
		break;
	}
}

void Logic::menu90(int line) {
	switch (line) {
	case 0: case 2:
		lineOff(0x8090, line);
		break;
	case 1:
		_v.headmanTrustsYou = 1;
		break;
	}
}

void Logic::menu91(int line) {
	switch (line) {
	case 0: case 2: case 3: case 4: case 5:
		lineOff(0x8091, line);
		break;
	case 1:
		lineOff(0x8091, line);
		if (!_v.trackerHealed)
			lineOn(0x8091, 2);
		else
			lineOn(0x8091, 3);
		break;
	}
}

// ---- tracker

void Logic::menu92(int line) {
	switch (line) {
	case 0: case 1: case 2: case 3:
		lineOff(0x8092, line);
		break;
	}
}

void Logic::menu93(int line) {
	switch (line) {
	case 0:
		_v.trackerJoined = 1;
		joinParty(Obj::Tracker);
		_w.move(Obj::Tracker, Obj::None, 0);
		break;
	case 1:
		lineOff(0x8093, line);
		break;
	}
}

// ---- Xar

void Logic::menu94(int line) {
	switch (line) {
	case 0: case 2: case 3: case 4: case 6:
		lineOff(0x8094, line);
		break;
	case 7:
		lineOff(0x8094, line);
		lineOff(0x8097, 4);
		lineOn(0x8097, 5);
		_w.setAttr(Obj::Marker475, kAttrOwn);
		break;
	case 8:
		if (allOff(0x8094, 0, 7))
			lineOff(0x8095, 9);
		break;
	}
}

void Logic::menu95(int line) {
	switch (line) {
	case 0: case 1: case 3: case 4: case 5: case 6: case 7: case 8:
		lineOff(0x8095, line);
		break;
	case 9:
		lineOn(0x8094, 8);
		break;
	}
}

void Logic::menu96(int line) {
	switch (line) {
	case 0: case 1: case 2: case 3: case 4: case 5: case 6:
		lineOff(0x8096, line);
		break;
	case 7:
		if (allOff(0x8096, 0, 5)) {
			if (!dialogFlag(0x8096, 6)) {
				lineOff(0x8095, 2);
				if (allOff(0x8096, 0, 5)) {
					lineOn(0x8095, 10);
					lineOn(0x8094, 9);
				}
			} else {
				lineOn(0x8095, 10);
				lineOn(0x8094, 9);
			}
		}
		break;
	}
}

void Logic::menu97(int line) {
	switch (line) {
	case 0: case 1: case 2: case 3: case 4: case 5:
		lineOff(0x8097, line);
		break;
	case 6:
		if (allOff(0x8097, 0, 5))
			lineOff(0x8094, 5);
		break;
	}
}

void Logic::menu98(int line) {
	switch (line) {
	case 0: case 1: case 2: case 3: case 4: case 5:
		lineOff(0x8098, line);
		break;
	case 7:
		if (allOff(0x8098, 0, 6))
			lineOff(0x8094, 1);
		break;
	}
}

void Logic::menu99(int line) {
	switch (line) {
	case 0: case 1: case 2:
		lineOff(0x8099, line);
		break;
	case 3:
		if (allOff(0x8099, 0, 2))
			lineOff(0x8098, 6);
		break;
	}
}

// ---- guards

void Logic::menu9A(int line) {
	lineOff(0x809A, line);
}

void Logic::menu9B(int line) {
	lineOff(0x809B, line);
}

// ---- zinger

void Logic::menu9C(int line) {
	lineOff(0x809C, line);
}

void Logic::menu9D(int line) {
	lineOff(0x809D, line);
}

void Logic::menu9E(int line) {
	switch (line) {
	case 0: case 1: case 4:
		lineOff(0x809E, line);
		break;
	case 2:
		lineOff(0x809E, line);
		lineOn(0x809E, 3);
		break;
	case 3:
		lineOff(0x809E, line);
		lineOn(0x809E, 4);
		break;
	}
}

// ---- guards

void Logic::menu9F(int line) {
	switch (line) {
	case 0:
		lineOff(0x809F, line);
		lineOn(0x809F, 1);
		break;
	case 1:
		lineOff(0x809F, line);
		lineOn(0x809F, 2);
		break;
	case 2:
		lineOff(0x809F, line);
		lineOn(0x809F, 3);
		break;
	case 3:
		lineOff(0x809F, line);
		lineOn(0x809F, 4);
		break;
	case 4:
		lineOff(0x809F, line);
		lineOn(0x809F, 5);
		break;
	case 5:
		lineOff(0x809F, line);
		lineOn(0x809F, 6);
		break;
	case 6: case 7: case 10:
		lineOff(0x809F, line);
		break;
	case 8:
		lineOff(0x809F, line);
		lineOn(0x809F, 9);
		break;
	case 9:
		lineOff(0x809F, line);
		lineOn(0x809F, 10);
		break;
	}
}

} // namespace DGate
