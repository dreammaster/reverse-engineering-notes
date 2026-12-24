#include "dgate/logic/logic.h"

namespace DGate {

// The original knows two more texts per object that would replace its place in these lists, but no object has them.

/** "You see a, b and c here." for the contents of a room or thing; with nested, also for what is in them. Returns how many were listed. */
int Logic::describeContents(int obj, bool nested, bool) {
	static int depth = 0, listed = 0;
	static bool firstOnly = false;
	const int type = _w.type(obj);
	const int slots = type ? Tables::kSlotCounts[type - 1] : 0;
	if (depth == 0) {
		listed = 0;
		firstOnly = type == kRoom || obj == kPlayer;       // the original's: of a room only the first object is told
	}
	for (int slot = 0; slot < slots; slot++) {
		if (!_w.contentsVisible(obj, slot))
			continue;
		int item = _w.first(obj, slot);
		while (item && ((firstOnly && item == _w.location(kPlayer)) || item == kPlayer))
			item = _w.next(item);
		for (bool first = true; item; first = false) {
			int next = _w.next(item);
			while (next && (firstOnly || next == _w.location(kPlayer) || next == kPlayer))
				next = _w.next(next);
			if (first) {
				if (listed)
					printChar('\n');
				if (obj != kPlayer || listed)
					printChar('\t');
				if (type == kRoom && obj == _v.currentRoom)
					print(text(0x8063C /* You see */));
				else if (type == kCharacter) {
					print(name(kThe | kCapital | kVerb, obj, text(slot == 2 ? 0x80668 /* have */ : 0x80652 /* are */)));
					if (slot < 2)
						print(text(slot ? 0x8065F /* wearing */ : 0x80656 /* holding */));
				} else if (type != kRoom && slot == 0)
					print(name(kThe | kCapital | kVerb, obj, text(0x80668 /* have */)));
				else
					print(text(0x80644), _w.hasAttr(obj, kAttrSurface) ? 'O' : 'I', name(kThe, obj));
			} else if (next)
				printChar(',');
			else
				print(text(0x80632 /* and */));
			listed++;
			print(name(kA, item));
			item = next;
			if (!item) {
				if (type == kRoom && obj == _v.currentRoom)
					print(text(0x8066D /* here */));
				printChar('.');
			}
		}
	}
	if (nested) {
		for (int slot = 0; slot < slots; slot++) {
			if (!_w.contentsVisible(obj, slot))
				continue;
			for (int i = _w.first(obj, slot); i; i = _w.next(i)) {
				if (i != kPlayer) {
					depth++;
					describeContents(i, nested, false);
					depth--;
				}
			}
		}
	}
	return listed;
}

/** "a, b and c" */
int Logic::listContents(int obj, int slot) {
	int count = 0;
	int item = _w.first(obj, slot);
	while (item && item == kPlayer && _w.type(obj) == kRoom)
		item = _w.next(item);
	while (item) {
		int next = _w.next(item);
		if (next && item == kPlayer && _w.type(obj) == kRoom)
			next = _w.next(next);
		if (count > 0) {
			if (next)
				printChar(',');
			else
				print(text(0x80632 /* and */));
		}
		print(name(kA, item));
		count++;
		item = next;
	}
	return count;
}

int Logic::countContents(int obj, int slot) const {
	int count = 0;
	if (_w.type(obj) != kRoom) {
		for (int i = _w.first(obj, slot); i; i = _w.next(i))
			count++;
	}
	return count;
}

std::string Logic::numberInWords(int n) const {
	static const uint32 kWords[] = {0x810DA, 0x81027, 0x8102B, 0x8102F, 0x81035, 0x8103A, 0x8103F, 0x81043, 0x81049, 0x8104F, 0x81054, 0x81058, 0x8105F,
			0x81066, 0x8106F, 0x81078, kSixteen, 0x81088, 0x81092, 0x8109B, 0x810A4};
	if (n >= 0 && n <= 20)
		return text(kWords[n]);
	return _text.fill("%d", std::vector<TextArg>(1, TextArg(n)));       // the rules only need numbers up to 16
}

} // namespace DGate
