#include "dgate/logic/logic.h"

namespace DGate {

// objh_001 0x18D8E: 1:you
int Logic::object001(int phase) {
	switch (phase) {
	case Phase::Indirect:
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(4, 4));
			return 1;
		case Verb::TalkTo:
			print(msg(4, 3));
			return 1;
		case Verb::CastIdentify:
			print(msg(4, 7));
			return 1;
		case Verb::CastHeat:
			print(msg(4, 5));
			return 1;
		case Verb::CastCold:
			print(msg(4, 6));
			return 1;
		case Verb::CastCreateShroudOfDarkness:
			print(msg(4, 8));
			return 1;
		case Verb::CastSwap:
			print(msg(4, 0));
			if (_v.currentRoom == Obj::Path426 && !_v.doubleDead)
				print(msg(4, 1));
			return 1;
		case Verb::CastHunger:
			print(msg(4, 9));
			return 1;
		case Verb::CastResurrection:
			print(msg(4, 10));
			return 1;
		case Verb::CastSelfImmolation:
			showWindow(msg(4, 2));
			gameOver();
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_081 0x18EA8: 84:door
int Logic::object081(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(4, 11), name(kName, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(4, 14));
			return 1;
		case Verb::LookAt:
			switch (_v.currentRoom) {
			case Obj::StorageRoom:
				print(msg(4, 17));
				break;
			case Obj::WizardQuarters:
				print(msg(4, 15));
				break;
			case Obj::TreasureRoom:
				print(msg(4, 18));
				break;
			case Obj::Clearing202:
				print(msg(4, 16));
				break;
			}
			return 1;
		case Verb::Open:
		case Verb::Enter:
			switch (_v.currentRoom) {
			case Obj::StorageRoom:
				goDirection(3);
				break;
			case Obj::WizardQuarters:
				goDirection(10);
				break;
			case Obj::TreasureRoom:
				goDirection(5);
				break;
			case Obj::Clearing202:
				goDirection(7);
				break;
			}
			return 1;
		case Verb::Close:
			switch (_v.currentRoom) {
			case Obj::StorageRoom:
			case Obj::WizardQuarters:
			case Obj::Clearing202:
				print(msg(4, 12));
				break;
			case Obj::TreasureRoom:
				print(msg(4, 13));
				break;
			}
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

} // namespace DGate
