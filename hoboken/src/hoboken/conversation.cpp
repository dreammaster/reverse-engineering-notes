#include "hoboken/conversation.h"

#include <string>
#include <vector>

#include "hoboken/logic/logic.h"

namespace Hoboken {

namespace {

// where the original keeps the segment values of the two data segments
const uint32 kDataSegment = 0xA5E5E, kTextSegment = 0xA5E60;
// how many lines and menus there are
const uint32 kLineCount = 0xA0538, kMenuCount = 0xA053E;
// the voice track of the line being said, 0xFFFF if none
const uint32 kVoice = 0xA0622;
// cleared by a callback that does not want the room drawn again
const uint32 kRedraw = 0xA100A;
// in the data segment
const uint16 kLineFlags = 0x84, kLines = 0x13C, kOptionFlags = 0x418, kOptions = 0x50E, kMenuFlags = 0x92A, kMenus = 0x958;

const uint16 kEnd = 0xFFFF, kMenuBase = 0x8000;

class Conversation {
public:
	explicit Conversation(Logic &g) : _g(g), _data(g.w(kDataSegment)) {}

	void run(uint16 id, uint16 picture) {
		uint16 shownMenu = kEnd, following = kEnd;     // to highlight the next thing to say on coming back
		_g.host().conversationBegins(picture);
		while (id != kEnd) {
			if (id >= kMenuBase)
				id = menu(id, shownMenu, following);
			else
				id = line(id);
		}
		_g.host().conversationEnds();
		if ((byte)_g.b(kRedraw)) {
			ask("RoomItem_Draw", 0x10);
			ask("Regions_setV1", 1);
		}
		_g.b(kRedraw) = 1;
	}

private:
	// a screen or sound routine of the original's
	int32 ask(const char *name, uint16 argument) {
		Words words;
		words.add(argument);
		return _g.host().service(name, words);
	}
	uint16 word(uint16 offset) { return _g.w(Logic::linear(_data, offset)); }
	bool enabled(uint16 offset) { return (byte)_g.b(Logic::linear(_data, offset)) & 1; }

	// a text is a message or string, or above 0x8000 what a function puts together
	std::string text(uint16 index) {
		std::string said;
		std::string *previous = _g.capture(&said);
		uint32 far;
		if (index >= kMenuBase) {
			unsigned n = index - kMenuBase;
			far = n < kConversationTextsCount && kConversationTexts[n] ? (uint32)kConversationTexts[n](_g, 0) : 0;
		} else {
			far = _g.d(Logic::linear((uint16)_g.w(kTextSegment), (uint16)(index * 4)));
		}
		// some functions print the text themselves and return nothing of use
		if (said.empty() && far)
			_g.Font_WriteMessage((uint16)far, (uint16)(far >> 16));
		_g.capture(previous);
		return said;
	}

	uint16 line(uint16 id) {
		uint16 record = (uint16)(kLines + 4 * id);
		if (id < (uint16)_g.w(kLineCount) && enabled((uint16)(kLineFlags + id))) {
			_g.w(kVoice) = ask("voc_track_length", id) > 0 ? id : kEnd;
			std::string said = text(word(record));
			_g.host().conversationLine(said, (uint16)_g.w(kVoice));
		}
		return word((uint16)(record + 2));
	}

	uint16 menu(uint16 id, uint16 &shownMenu, uint16 &following) {
		unsigned m = id - kMenuBase;
		uint16 record = (uint16)(kMenus + 6 * m);
		unsigned count = (byte)_g.b(Logic::linear(_data, record));
		uint16 first = word((uint16)(record + 2)), callback = word((uint16)(record + 4));

		std::vector<uint16> offered;
		std::vector<std::string> options;
		for (unsigned i = 0; m < (uint16)_g.w(kMenuCount) && i < count; i++) {
			if (!enabled((uint16)(kOptionFlags + first + i)))
				continue;
			offered.push_back((uint16)i);
			text(word((uint16)(kOptions + 4 * (first + i))));       // the original asks once to measure it
		}
		for (size_t i = 0; i < offered.size(); i++)
			options.push_back(text(word((uint16)(kOptions + 4 * (first + offered[i])))));
		if (offered.empty())
			return kEnd;

		int highlighted = 0;
		if (shownMenu == id) {
			for (size_t i = 0; i < offered.size(); i++)
				if (offered[i] == following)
					highlighted = (int)i;
		} else {
			shownMenu = id;
		}
		int chosen = _g.host().conversationChoice(options, highlighted);
		if (chosen < 0 || (size_t)chosen >= offered.size())
			return kEnd;
		following = (size_t)chosen + 1 < offered.size() ? offered[chosen + 1] : kEnd;
		uint16 option = offered[chosen];
		if (callback && callback < kConversationCallbacksCount && kConversationCallbacks[callback])
			kConversationCallbacks[callback](_g, id, option);
		return word((uint16)(kOptions + 4 * (first + option) + 2));
	}

	Logic &_g;
	uint16 _data;
};

} // namespace

void runConversation(Logic &logic, int start, int picture) {
	Conversation(logic).run((uint16)start, (uint16)picture);
}

} // namespace Hoboken
