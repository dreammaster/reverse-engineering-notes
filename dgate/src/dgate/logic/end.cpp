#include "dgate/logic/logic.h"

namespace DGate {

// objh_470 0x53A3C: 485:arch, 486:arch, 487:arch
int Logic::object470(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(text(0x81998 /* Yeh, right! */));
			return 1;
		case Verb::LookAt:
			print(msg(31, 0));
			return 1;
		case Verb::Open:
			print(msg(31, 1), name(kThe, _dobj));
			return 1;
		case Verb::Close:
			print(msg(31, 2));
			return 1;
		case Verb::TalkTo:
			print(msg(31, 3));
			return 1;
		case Verb::Enter:
			switch (_dobj) {
			case Obj::Arch485:
				goDirection(3);
				break;
			case Obj::Arch486:
				goDirection(1);
				break;
			case Obj::Arch487:
				goDirection(7);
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
