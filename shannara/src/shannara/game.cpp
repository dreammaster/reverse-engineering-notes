#include "shannara/game.h"
#include "shannara/tables/engine_names.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace Shannara {

std::string Game::num(int v) {
	char buf[16];
	snprintf(buf, sizeof buf, "%d", v);
	return buf;
}

void Game::print(const std::string &format, const std::string &a, const std::string &b, const std::string &c, const std::string &d, const std::string &e, const std::string &f, const std::string &g_, const std::string &h, const std::string &i_) {
	const std::string *args[9] = {&a, &b, &c, &d, &e, &f, &g_, &h, &i_};
	std::string out;
	int n = 0;
	for (size_t i = 0; i < format.size(); i++) {
		if (format[i] != '%' || i + 1 >= format.size()) {
			out += format[i];
			continue;
		}
		size_t j = i + 1;
		while (j < format.size() && strchr("-+ #0123456789.l", format[j]))
			j++;
		if (j >= format.size())
			break;
		if (format[j] == '%')
			out += '%';
		else if (n < 9)
			out += *args[n++];
		i = j;
	}
	_output.push_back(out);
}

int Game::callObjectHandler(int obj, int mode) {
	if (obj <= 0 || obj > _world.objectCount())
		return 0;
	std::map<int, ObjectHandler>::const_iterator it = _objectHandlers.find((int)_world.state().objects[obj - 1].handlerIndex());
	if (it == _objectHandlers.end()) {
		int idx = (int)_world.state().objects[obj - 1].handlerIndex();
		if (!hookCall || idx < 1 || idx > 0x280)
			return 0;
		uint32_t addr = rd32((idx - 1 < 0x200 ? 0xAFF58u : 0xB0758u - 4 * 0x200u) + 4 * (uint32_t)(idx - 1));
		return addr ? hookCall(*this, addr, mode) : 0;
	}
	int r = it->second(*this, mode);
	static const bool trace = getenv("SHANNARA_TRACE_HANDLERS") != NULL;
	if (trace)
		fprintf(stderr, "handler %d (object %d) mode %d -> %d\n", it->first, obj, mode, r);
	if (r)
		_handlerHits[it->first]++;
	return r;
}

uint32_t Game::stub(const char *name) {
	_stubCalls[name]++;
	if (getenv("SHANNARA_TRACE_STUBS"))
		fprintf(stderr, "stub %s\n", name);
	if (--_stubBudget < 0 && _depth > 0) {
		fprintf(stderr, "command %d %d %d abandoned: it waits on %s\n", _verb, _dobj, _iobj, name);
		longjmp(_abort, 1);
	}
	return 0;
}

int Game::command(int verb, int dobj, int iobj) {
	if (_depth == 0) {
		_stubBudget = 200000;
		if (setjmp(_abort)) {           // the command waited for input that cannot come
			_depth = 0;
			return 0;
		}
	}
	_depth++;
	// Repeating the very same command from inside a handler more than four times is refused.
	if (_depth > 1 && verb == _verb && dobj == _dobj && iobj == _iobj) {
		if (++_repeat > 4) {
			// (the original returns here without undoing the depth count)
			say("Perhaps now is not the best time");
			return 2;
		}
	} else {
		_repeat = 0;
	}
	const int savedVerb = _verb, savedDobj = _dobj, savedIobj = _iobj;
	_verb = verb;
	_dobj = dobj;
	_iobj = iobj;

	int r = callObjectHandler(currentRoom(), 1);
	if (!r && actor() != leader())
		r = callObjectHandler(leader(), 1);
	if (!r) {
		int loc = _world.location(actor());
		if (loc != currentRoom())
			r = callObjectHandler(loc, 1);
	}
	if (!r)
		r = callObjectHandler(currentRoom(), 2);
	if (!r && _commonCheck)
		r = _commonCheck(*this);
	if (!r && iobj) {
		int loc = _world.location(iobj);
		if (loc)
			r = callObjectHandler(loc, 3);
		if (!r)
			r = callObjectHandler(iobj, 4);
	}
	if (!r && dobj) {
		int loc = _world.location(dobj);
		if (loc)
			r = callObjectHandler(loc, 5);
		if (!r)
			r = callObjectHandler(dobj, 6);
	}
	if (!r) {
		std::map<int, VerbHandler>::const_iterator it = _verbDefaults.find(verb);
		if (it != _verbDefaults.end())
			r = it->second(*this);
	}
	_verb = savedVerb;
	_dobj = savedDobj;
	_iobj = savedIobj;
	_depth--;
	return r;
}

int Game::partyHasMember(int obj) {
	if (obj == 3)
		return 1;
	for (int i = 0; i < 24; i++) {
		const byte *p = _gs.at(0xADB88 + 8 * i);
		if (p && (int)(p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32)p[3] << 24)) == obj)
			return _world.location(obj) == 2;
	}
	return 0;
}

// Weights and capacities are dwords of the object record: weight at +11h (items), +14h (containers), +15h (characters); capacity at +18h (containers),
// +19h + 4 * slot (characters) (object_get_prop_dword?, sub_1A660).
static int recordDword(const World &w, int obj, int off) {
	const ObjectRecord &o = w.object(obj);
	return (int)o.u32(off);
}

static int weightOf(const World &w, int obj) {
	switch (w.type(obj)) {
	case kItem: return recordDword(w, obj, 0x11);
	case kContainer: return recordDword(w, obj, 0x14);
	case kCharacter: return recordDword(w, obj, 0x15);
	default: return 0;
	}
}

static int capacityOf(const World &w, int obj, int slot) {
	switch (w.type(obj)) {
	case kContainer: return recordDword(w, obj, 0x18);
	case kCharacter: return recordDword(w, obj, 0x19 + 4 * slot);
	default: return 0;
	}
}

int Game::canTake(int obj, int container, int slot) {
	for (int p = _world.location(container); p; p = _world.location(p))
		if (p == obj)
			return 2;
	int total = 0;
	for (int c = _world.listHead(container, slot); c; c = _world.nextSibling(c))
		total += weightOf(_world, c);
	total += weightOf(_world, obj);
	return total > capacityOf(_world, container, slot) ? 1 : 0;
}

int Game::childCount(int obj, int slot) {
	int n = 0;
	for (int c = _world.listHead(obj, slot); c; c = _world.nextSibling(c))
		if (_world.type(obj) != kRoom)
			n++;
	return n;
}

int Game::listContents(int obj, int slot) {
	int c = _world.listHead(obj, slot);
	if (_world.type(obj) == kRoom)
		while (c && c == leader())
			c = _world.nextSibling(c);
	int n = 0;
	while (c) {
		int next = _world.nextSibling(c);
		if (_world.type(obj) == kRoom)
			while (next && c == leader())
				next = _world.nextSibling(next);
		if (n > 0)
			print(next ? "," : exe(Str::aAnd));
		n++;
		po(0x83, c);
		c = next;
	}
	return n;
}

int Game::carrier(int obj) {
	int loc = _world.location(obj);
	for (int i = 0; i < 24; i++) {
		const byte *p = _gs.at(0xADB88 + 8 * i);
		int member = p ? (int)(int16_t)(p[0] | (p[1] << 8)) : 0;
		if (member == loc && (i == 0 || _world.location(loc) == 2))
			return member;
	}
	return 0;
}

int Game::inSlot(int obj, int parent, int slot) {
	if (slot < 0 || _world.slot(obj) == slot)
		return _world.location(obj) == parent;
	return 0;
}

void Game::addScore(int points, int space, int lineBreak) {
	if (!points)
		return;
	byte *p = _gs.at(0xADEAC);
	if (p) {
		uint32 s = (uint32)(p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32)p[3] << 24)) + (uint32)points;
		for (int i = 0; i < 4; i++)
			p[i] = (byte)(s >> (8 * i));
	}
	if (space)
		print(" ");
	print(exe(Str::aDPointS), num(points), points > 1 ? exe(Str::aS_0) : std::string());
	if (lineBreak)
		print("\x0b");
}

} // namespace Shannara
