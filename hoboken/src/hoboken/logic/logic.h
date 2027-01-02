/* What the translated game logic (the other files in this folder, written by reversing/scripts/gen_logic.py) runs on.
 *
 * The translation keeps the original's model: 16 bit words, one memory (GameState) addressed by segment:offset or by address in the analysis database,
 * and far pointers as two words. A Logic member is a routine of the original that is not translated: either written by hand (logic.cpp) or a screen,
 * sound or input service that is passed on to the host.
 */
#ifndef HOBOKEN_LOGIC_H
#define HOBOKEN_LOGIC_H

#include <string>
#include <vector>

#include "hoboken/describe.h"

namespace Hoboken {

/** A far pointer passed on as one value: a message id (0xF0BBIIII) or segment:offset. */
struct Far {
	uint32 value;
	explicit Far(int32 v) : value((uint32)v) {}
};

// ---- memory references ----
struct ByteRef {
	byte *p;
	uint32 address;
	operator uint8() const { return *p; }
	const ByteRef &operator=(int v) const { *p = (byte)v; return *this; }
	const ByteRef &operator=(const ByteRef &o) const { *p = *o.p; return *this; }
	const ByteRef &operator+=(int v) const { return *this = *p + v; }
	const ByteRef &operator-=(int v) const { return *this = *p - v; }
	const ByteRef &operator|=(int v) const { return *this = *p | v; }
	const ByteRef &operator&=(int v) const { return *this = *p & v; }
	void operator++(int) const { *this += 1; }
	void operator--(int) const { *this -= 1; }
	uint16 off() const;
};

struct WordRef {
	byte *p;
	uint32 address;
	operator uint16() const { return (uint16)(p[0] | (p[1] << 8)); }
	const WordRef &operator=(int v) const { p[0] = (byte)v; p[1] = (byte)(v >> 8); return *this; }
	const WordRef &operator=(const WordRef &o) const { return *this = (int)(uint16)o; }
	const WordRef &operator+=(int v) const { return *this = (uint16)*this + v; }
	const WordRef &operator-=(int v) const { return *this = (uint16)*this - v; }
	const WordRef &operator|=(int v) const { return *this = (uint16)*this | v; }
	const WordRef &operator&=(int v) const { return *this = (uint16)*this & v; }
	void operator++(int) const { *this += 1; }
	void operator--(int) const { *this -= 1; }
	/** As an offset in the data segment (which is also the stack). */
	uint16 off() const;
};

struct DwordRef {
	byte *p;
	operator int32() const { return (int32)(p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32)p[3] << 24)); }
	const DwordRef &operator=(int32 v) const {
		for (int i = 0; i < 4; i++)
			p[i] = (byte)((uint32)v >> (8 * i));
		return *this;
	}
	const DwordRef &operator=(const DwordRef &o) const { return *this = (int32)o; }
};

static const uint16 kDataSegmentParagraph = 0x9E42;
static const uint32 kDataSegmentBase = 0x9E420;

inline uint16 ByteRef::off() const {
	return (uint16)(address - kDataSegmentBase);
}

inline uint16 WordRef::off() const {
	return (uint16)(address - kDataSegmentBase);
}

/** The words of a call, in the order the original has them on its stack. */
class Words {
public:
	std::vector<uint16> w;
	Words() {}
	void add() {}
	template<class First, class... Rest>
	void add(const First &first, const Rest &... rest) {
		push(first);
		add(rest...);
	}
	size_t size() const { return w.size(); }
	uint16 operator[](size_t i) const { return i < w.size() ? w[i] : 0; }
	/** The far pointer at i (offset, then segment). */
	uint32 far(size_t i) const { return (uint32)(*this)[i] | ((uint32)(*this)[i + 1] << 16); }

private:
	void push(const Far &f) {
		w.push_back((uint16)f.value);
		w.push_back((uint16)(f.value >> 16));
	}
	void push(const WordRef &r) { w.push_back(r); }
	void push(const ByteRef &r) { w.push_back(r); }
	void push(const DwordRef &r) { push(Far((int32)r)); }
	void push(int v) { w.push_back((uint16)v); }
};

class LogicHost {
public:
	virtual ~LogicHost() {}
	/** Text for the text window. */
	virtual void print(const std::string &text) { (void)text; }
	/** The room's picture: these, bottom first (file * 256 + entry). */
	virtual void showPictures(const std::vector<uint16> &pictures) { (void)pictures; }
	/** A conversation opens against a picture, and closes. */
	virtual void conversationBegins(int picture) { (void)picture; }
	virtual void conversationEnds() {}
	/** Somebody says a line; voice is its track, 0xFFFF if it has none. */
	virtual void conversationLine(const std::string &text, int voice) {
		(void)voice;
		print(text);
	}
	/** The player picks something to say; negative leaves the conversation. */
	virtual int conversationChoice(const std::vector<std::string> &options, int highlighted) {
		(void)options;
		(void)highlighted;
		return -1;
	}
	/** A screen, sound or input routine of the original; what it returns. */
	virtual int32 service(const char *name, const Words &args) {
		(void)name;
		(void)args;
		return 0;
	}
	/** A routine that is not translated was reached. */
	virtual void untranslated(const char *name) { (void)name; }
};

class Logic {
public:
	Logic(GameState &state, const GameText &text, LogicHost &host);

	// ---- memory ----
	ByteRef b(uint32 address) {
		ByteRef r = {&_state.at(address), address};
		return r;
	}
	WordRef w(uint32 address) {
		WordRef r = {&_state.at(address), address};
		return r;
	}
	DwordRef d(uint32 address) {
		DwordRef r = {&_state.at(address)};
		return r;
	}
	static uint32 linear(uint16 segment, uint16 offset) { return (uint32)segment * 16 + offset; }

	/** The top of the free stack; a Frame takes its locals from it. */
	uint16 stackTop;

	/** The text a far pointer stands for. */
	std::string text(uint32 farPointer) const;

	/** Runs the handler of an object (0 if it has none). */
	int handler(int object, int phase);

	GameState &state() { return _state; }
	LogicHost &host() { return _host; }

	/** Runs the condition of a picture layer, given the far pointer to it. */
	bool pictureCondition(uint32 routine, uint16 object);

	/** Collects what is printed in a string instead of showing it (0 to show it again); what it was before. */
	std::string *capture(std::string *into) {
		std::string *previous = _capture;
		_capture = into;
		return previous;
	}

	int32 untranslated(const char *name) {
		_host.untranslated(name);
		return 0;
	}

#include "hoboken/logic/services.inc"

private:
	void print(const std::string &s) {
		if (_capture)
			*_capture += s;
		else
			_host.print(s);
	}
	std::string format(const Words &args, size_t first);
	int32 keep(const std::string &s, uint32 buffer);

	GameState &_state;
	ObjectModel _objects;
	const GameText &_text;
	LogicHost &_host;
	Describer _describer;
	SceneHost _noScenes;
	int _nameBuffer, _textBuffer;
	std::string *_capture = nullptr;
};

/** The locals of a routine whose addresses are taken: LB(-6) and so on are at that distance below the frame pointer. */
class Frame {
public:
	Frame(Logic &g, int size) : _g(g), _saved(g.stackTop) {
		_base = (uint16)(g.stackTop - 2);
		g.stackTop = (uint16)(_base - size - 2);
	}
	~Frame() { _g.stackTop = _saved; }
	ByteRef b(int at) { return _g.b(kDataSegmentBase + (uint16)(_base + at)); }
	WordRef w(int at) { return _g.w(kDataSegmentBase + (uint16)(_base + at)); }
	DwordRef d(int at) { return _g.d(kDataSegmentBase + (uint16)(_base + at)); }

private:
	Logic &_g;
	uint16 _saved, _base;
};

typedef int32 (*LogicFn)(Logic &g, uint16 arg);

typedef int32 (*VerbFn)(Logic &g);

/** A menu's routine: the menu and the option chosen. */
typedef int32 (*CallbackFn)(Logic &g, uint16 menu, uint16 option);

/** The routine that says whether a layer of a room's picture is shown. */
struct LayerCondition {
	uint32 address;
	LogicFn routine;
};
extern const LayerCondition kLayerConditions[];
extern const unsigned kLayerConditionsCount;

extern const LogicFn kObjectHandlers[], kExitFunctions[], kConversationTexts[];
extern const CallbackFn kConversationCallbacks[];
extern const unsigned kConversationCallbacksCount, kConversationTextsCount;
extern const unsigned kObjectHandlersCount, kExitFunctionsCount;
/** The default handler of each verb. */
extern const VerbFn kVerbHandlers[];
extern const unsigned kVerbHandlersCount;

// ---- the names the generated code uses ----
#define B(a) (g.b(a))
#define W(a) (g.w(a))
#define D(a) (g.d(a))
#define M8(s, o) (g.b(Logic::linear((uint16)(s), (uint16)(o))))
#define M16(s, o) (g.w(Logic::linear((uint16)(s), (uint16)(o))))
#define M32(s, o) (g.d(Logic::linear((uint16)(s), (uint16)(o))))
#define LB(n) (fr.b(n))
#define LW(n) (fr.w(n))
#define LD(n) (fr.d(n))
#define OFF(x) ((x).off())
#define DS kDataSegmentParagraph
#define MSG(block, index) (index), (0xF000 | (block))
#define MKL(low, high) ((int32)(((uint32)(uint16)(high) << 16) | (uint16)(low)))
#define lo(x) ((uint16)(int32)(x))
#define hi(x) ((uint16)((uint32)(int32)(x) >> 16))
#define FARPTR(x) Far(x)
/** The high word that `cwd` gives a word. */
inline uint16 sext(uint16 x) { return (int16)x < 0 ? 0xFFFF : 0; }
/** The high word of a product, unsigned (`mul`) and signed (`imul`). */
inline uint16 mulhi(uint16 a, uint16 b) { return (uint16)(((uint32)a * b) >> 16); }
inline uint16 imulhi(uint16 a, uint16 b) { return (uint16)((uint32)((int32)(int16)a * (int16)b) >> 16); }
#define FAR(segment, offset) Far(MKL(offset, segment))
// a routine passed by address, by offset in its segment (only by the helper that walks the objects)
#define callIndirect(offset, ...) objectCallback(g, offset, __VA_ARGS__)

#include "hoboken/logic/functions.inc"
#include "hoboken/logic/symbols.inc"

/** What the walk through the objects calls for each one. */
int32 objectCallback(Logic &g, uint16 offset, uint16 object, uint16 depth, uint16 relation);

} // namespace Hoboken

#endif
