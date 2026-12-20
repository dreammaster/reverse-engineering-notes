#include "shannara/game.h"

#include <cstdio>
#include <cstring>

namespace Shannara {

std::string Game::num(int v) {
	char buf[16];
	snprintf(buf, sizeof buf, "%d", v);
	return buf;
}

void Game::print(const std::string &format, const std::string &a, const std::string &b, const std::string &c, const std::string &d, const std::string &e, const std::string &f) {
	const std::string *args[6] = {&a, &b, &c, &d, &e, &f};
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
		else if (n < 6)
			out += *args[n++];
		i = j;
	}
	_output.push_back(out);
}

int Game::callObjectHandler(int obj, int mode) {
	if (obj <= 0 || obj > _world.objectCount())
		return 0;
	std::map<int, ObjectHandler>::const_iterator it = _objectHandlers.find((int)_world.state().objects[obj - 1].handlerIndex());
	return it == _objectHandlers.end() ? 0 : it->second(*this, mode);
}

int Game::command(int verb, int dobj, int iobj) {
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

} // namespace Shannara
