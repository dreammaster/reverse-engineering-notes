/* The routines of the original that the translated logic calls and that are written by hand. Each takes the words the original would find on its stack. */
#include "hoboken/logic/logic.h"

#include <cstdio>
#include <cstdlib>

namespace Hoboken {

// update_room_light, within its segment
static const uint16 kRoomLightCallback = 0xD2C;
static const uint32 kRandomSeed = 0xA5AA0;
static const uint32 kMessageBufferSegment = 0xA6142;         // the buffer msg_sprintf appends to is at 0x391A of it
static const uint16 kMessageBuffer = 0x391A;
static const uint16 kNameBuffers = 0x808C;                   // in the data segment
static const int kNameBufferCount = 4, kNameBufferSize = 160;
static const uint16 kTextSegment = 0xD000;                   // free memory, for decoded messages
static const int kTextBufferCount = 16, kTextBufferSize = 2048;

Logic::Logic(GameState &state, const GameText &text, LogicHost &host)
	: stackTop(0xFF00), _state(state), _objects(state), _text(text), _host(host), _describer(state, text, _noScenes), _nameBuffer(0),
	  _textBuffer(0) {
}

std::string Logic::text(uint32 farPointer) const {
	if ((farPointer >> 24) == 0xF0)
		return _text.get(farPointer);
	std::string s;
	for (uint32 at = linear((uint16)(farPointer >> 16), (uint16)farPointer); farPointer && _state.at(at) && s.size() < 4000; at++)
		s += (char)_state.at(at);
	return s;
}

// puts a string at a place in memory and returns the far pointer to it
int32 Logic::keep(const std::string &s, uint32 farPointer) {
	uint32 at = linear((uint16)(farPointer >> 16), (uint16)farPointer);
	for (size_t i = 0; i < s.size(); i++)
		_state.at((uint32)(at + i)) = (byte)s[i];
	_state.at((uint32)(at + s.size())) = 0;
	return (int32)farPointer;
}

// printf with the original's arguments: %s takes a far pointer (or message id), %c and %d a word, %ld two
std::string Logic::format(const Words &args, size_t first) {
	std::string form = text(args.far(first)), out;
	size_t next = first + 2;
	for (size_t i = 0; i < form.size(); i++) {
		if (form[i] != '%') {
			out += form[i];
			continue;
		}
		std::string spec = "%";
		bool wide = false, far = false, near = false;
		for (i++; i < form.size(); i++) {
			char c = form[i];
			if (c == 'l') {
				wide = true;
			} else if (c == 'F') {
				far = true;
			} else if (c == 'N') {
				near = true;
			} else if (c == '*') {
				char n[8];
				snprintf(n, sizeof(n), "%d", (int16)args[next++]);
				spec += n;
			} else if ((c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.' || c == ' ' || c == '#') {
				spec += c;
			} else {
				break;
			}
		}
		if (i >= form.size())
			break;
		char c = form[i], buffer[80];
		if (c == 's') {
			std::string s;
			if (near) {
				s = text(((uint32)DS << 16) | args[next++]);
			} else {
				s = text(args.far(next));
				next += 2;
			}
			(void)far;
			size_t width = (size_t)std::abs(std::atoi(spec.c_str() + 1));
			std::string pad(width > s.size() ? width - s.size() : 0, ' ');
			out += spec.size() > 1 && spec[1] == '-' ? s + pad : pad + s;
		} else if (c == 'd' || c == 'i' || c == 'u' || c == 'o' || c == 'x' || c == 'X' || c == 'c') {
			long value;
			if (wide) {
				value = (long)(int32)args.far(next);
				next += 2;
			} else {
				value = c == 'd' || c == 'i' ? (long)(int16)args[next] : (long)args[next];
				next++;
			}
			if (c == 'c') {
				out += (char)value;
			} else {
				spec += 'l';
				spec += c;
				snprintf(buffer, sizeof(buffer), spec.c_str(), value);
				out += buffer;
			}
		} else {
			out += c;
		}
	}
	return out;
}

int32 Logic::x_Font_WriteMessage(const Words &args) {
	if (args.far(0))
		print(format(args, 0));
	return 0;
}

int32 Logic::x_wputchar(const Words &args) {
	print(std::string(1, (char)args[0]));
	return 0;
}

int32 Logic::x_msg_sprintf(const Words &args) {
	if (!args.far(0))
		return 0;
	uint16 segment = w(kMessageBufferSegment);
	std::string s = text(((uint32)segment << 16) | kMessageBuffer) + format(args, 0);
	keep(s, ((uint32)segment << 16) | kMessageBuffer);
	return 0;
}

// sprintf(destination, format, ...), both far
int32 Logic::x__sprintf(const Words &args) {
	std::string s = format(args, 2);
	keep(s, args.far(0));
	return (int32)s.size();
}

int32 Logic::x__rand(const Words &) {
	uint32 seed = (uint32)(int32)d(kRandomSeed) * 214013u + 2531011u;
	d(kRandomSeed) = (int32)seed;
	return (int32)((seed >> 16) & 0x7FFF);
}

int32 Logic::x_ResourceText_GetStr(const Words &args) {
	uint32 ref = args.far(0);
	if ((ref >> 24) != 0xF0)
		return (int32)ref;
	_textBuffer = (_textBuffer + 1) % kTextBufferCount;
	return keep(_text.get(ref), ((uint32)kTextSegment << 16) | (uint32)(_textBuffer * kTextBufferSize));
}

// memory for the moment: the strings conversations put together are the only use
int32 Logic::x_memAlloc2(const Words &args) {
	(void)args;                       // never more than a text buffer
	_textBuffer = (_textBuffer + 1) % kTextBufferCount;
	return (int32)(((uint32)kTextSegment << 16) | (uint32)(_textBuffer * kTextBufferSize));
}

// ---- the compiler's 32 bit arithmetic ----
int32 Logic::x___aFlmul(const Words &args) {
	return (int32)(args.far(0) * args.far(2));
}

int32 Logic::x___aFldiv(const Words &args) {
	int32 a = (int32)args.far(0), b = (int32)args.far(2);
	return !b || (b == -1 && a == (int32)0x80000000) ? 0 : a / b;
}

// (event): runs the routine of a timed event; non-zero if it had something to say
int32 Logic::x_sub_29432(const Words &args) {
	static int32 (*const kEvents[])(Logic &) = {sub_791D6, sub_6ED88, sub_829B8, sub_6E09E, sub_686C8, sub_6FAB0, sub_68E0C, sub_83380};
	int event = (int16)args[0];
	return event > 0 && event <= 8 ? kEvents[event - 1](*this) : 0;
}

// ---- C library ----
int32 Logic::x_strcpy(const Words &args) {
	keep(text(args.far(2)), args.far(0));
	return (int32)args.far(0);
}

int32 Logic::x_strcat(const Words &args) {
	keep(text(args.far(0)) + text(args.far(2)), args.far(0));
	return (int32)args.far(0);
}

int32 Logic::x_memcpy(const Words &args) {
	uint32 to = linear(args[1], args[0]), from = linear(args[3], args[2]);
	for (uint32 i = 0; i < args[4]; i++)
		_state.at(to + i) = _state.at(from + i);
	return (int32)args.far(0);
}

int32 Logic::x__memmove(const Words &args) {
	uint32 to = linear(args[1], args[0]), from = linear(args[3], args[2]), n = args[4];
	for (uint32 i = 0; i < n; i++) {
		uint32 k = to > from ? n - 1 - i : i;
		_state.at(to + k) = _state.at(from + k);
	}
	return (int32)args.far(0);
}

int32 Logic::x_memset(const Words &args) {
	uint32 to = linear(args[1], args[0]);
	for (uint32 i = 0; i < args[3]; i++)
		_state.at(to + i) = (byte)args[2];
	return (int32)args.far(0);
}

// `rep stosw`: a run of words
int32 Logic::x_memsetw(const Words &args) {
	uint32 to = linear(args[1], args[0]);
	for (uint32 i = 0; i < args[3]; i++)
		w(to + 2 * i) = args[2];
	return (int32)args.far(0);
}

int32 Logic::x__strupr(const Words &args) {
	for (uint32 at = linear(args[1], args[0]); _state.at(at); at++)
		if (_state.at(at) >= 'a' && _state.at(at) <= 'z')
			_state.at(at) -= 'a' - 'A';
	return (int32)args.far(0);
}

// ---- objects ----
int32 Logic::x_object_record(const Words &args) {
	int id = args[0];
	if (!_objects.valid(id))
		return 0;
	uint32 at = _state.recordAddress(id);
	return MKL(at & 15, at >> 4);
}

int32 Logic::x_object_has_attr(const Words &args) {
	return _objects.hasAttribute(args[0], args[1]);
}

int32 Logic::x_object_set_attr(const Words &args) {
	_objects.setAttribute(args[0], args[1]);
	return 0;
}

int32 Logic::x_object_clear_attr(const Words &args) {
	_objects.clearAttribute(args[0], args[1]);
	return 0;
}

int32 Logic::x_object_get_location(const Words &args) {
	return _objects.valid(args[0]) ? _objects.location(args[0]) : 0;
}

int32 Logic::x_object_get_slot(const Words &args) {
	return _objects.valid(args[0]) ? _objects.slot(args[0]) : 0;
}

int32 Logic::x_object_get_list_head(const Words &args) {
	return _objects.valid(args[0]) ? _objects.listHead(args[0], args[1]) : 0;
}

int32 Logic::x_object_get_next(const Words &args) {
	return _objects.valid(args[0]) ? _objects.nextSibling(args[0]) : 0;
}

int32 Logic::x_object_parent_is(const Words &args) {
	return _objects.valid(args[0]) && _objects.location(args[0]) == args[1];
}

int32 Logic::x_object_move(const Words &args) {
	if (_objects.valid(args[0]))
		_objects.move(args[0], args[1], args[2]);
	return 0;
}

int32 Logic::x_object_get_default_verb(const Words &args) {
	return _objects.valid(args[0]) ? _objects.defaultVerb(args[0]) : 0;
}

int32 Logic::x_object_set_default_verb(const Words &args) {
	if (_objects.valid(args[0]))
		_objects.setDefaultVerb(args[0], args[1]);
	return 0;
}

// (object, place, slot): in the place, and in that list of it unless the slot is negative
int32 Logic::x_object_is_in_list(const Words &args) {
	int id = args[0], slot = (int16)args[2];
	if (!_objects.valid(id))
		return 0;
	return (slot < 0 || _objects.slot(id) == slot) && _objects.location(id) == args[1];
}

int32 Logic::x_object_is_within(const Words &args) {
	// (place, object): 2 if the object is in the place, however deep
	int place = args[0], id = _objects.valid(args[1]) ? _objects.location(args[1]) : 0;
	for (int n = 0; id && _objects.valid(id) && n < 1000; id = _objects.location(id), n++)
		if (id == place)
			return 2;
	return 0;
}

int32 Logic::x_object_get_name(const Words &args) {
	int id = args[0];
	if (!_objects.valid(id))
		return 0;
	TextRef override = _describer.nameOverride(id, kModeName);
	std::string name = override ? text(override >> 16 ? override : ((uint32)DS << 16) | override) : _text.objectName(_objects.nameOffset(id));
	_textBuffer = (_textBuffer + 1) % kTextBufferCount;
	return keep(name, ((uint32)kTextSegment << 16) | (uint32)(_textBuffer * kTextBufferSize));
}

// (object, mode): an object's own wording, 0 if it has none
int32 Logic::x_call_name_override(const Words &args) {
	TextRef ref = _objects.valid(args[0]) ? _describer.nameOverride(args[0], args[1]) : 0;
	return (int32)(!ref || (ref >> 16) ? ref : ((uint32)DS << 16) | ref);
}

// (flags, object, [far verb]): the object's name in a sentence, printed (flag 0x80) or returned
int32 Logic::x_print_obj(const Words &args) {
	int flags = args[0], id = args[1];
	std::string verb = flags & kWithVerb ? text(args.far(2)) : std::string();
	_describer.setActor(w(0xA0618));
	std::string s = _describer.describe(flags & 0x7F, id, verb);
	if (flags & 0x80) {
		print(s);
		return 0;
	}
	if (!_objects.valid(id))
		return 0;
	_nameBuffer = (_nameBuffer + 1) % kNameBufferCount;
	return keep(s, ((uint32)DS << 16) | (uint32)(kNameBuffers + _nameBuffer * kNameBufferSize));
}

// ---- handlers ----
int Logic::handler(int object, int phase) {
	int index = _objects.valid(object) ? _objects.handlerIndex(object) : 0;
	if (index <= 0 || (unsigned)index >= kObjectHandlersCount || !kObjectHandlers[index])
		return 0;
	return (int)(int32)kObjectHandlers[index](*this, (uint16)phase);
}

int32 Logic::x_call_object_handler(const Words &args) {
	return handler(args[0], args[1]);
}

int32 Logic::x_call_exit_function(const Words &args) {
	unsigned n = args[0];
	return n < kExitFunctionsCount && kExitFunctions[n] ? kExitFunctions[n](*this, args[1]) : 0;
}

int32 objectCallback(Logic &g, uint16 offset, uint16 object, uint16 depth, uint16 relation) {
	(void)depth;
	(void)relation;
	if (offset == kRoomLightCallback)
		return update_room_light(g, object);
	return g.untranslated("callIndirect");
}

bool Logic::pictureCondition(uint32 routine, uint16 object) {
	uint32 address = linear((uint16)(routine >> 16), (uint16)routine);
	for (unsigned i = 0; i < kLayerConditionsCount; i++)
		if (kLayerConditions[i].address == address)
			return (uint16)kLayerConditions[i].routine(*this, object) != 0;
	untranslated("picture condition");
	return false;
}

} // namespace Hoboken
