/* The game's strings, read from the user's files: messages (HOBOSTR.DAT), object names (OBJECT.DAT) and the words the name formatter uses, which are
 * compiled into SLH.EXE.
 *
 * A TextRef is how the original passes a string around: 0 = none, 0xF0BBIIII = a message, anything else an offset in the executable's data segment.
 */
#ifndef HOBOKEN_TEXT_H
#define HOBOKEN_TEXT_H

#include "common/files.h"
#include "legend/messages.h"

namespace Hoboken {

typedef uint32 TextRef;

inline TextRef messageRef(int block, int index) {
	return 0xF0000000u | ((uint32)block << 16) | (uint32)index;
}

class GameText {
public:
	bool load(const Common::GameFiles &files);

	std::string get(TextRef ref) const;
	/** A name in the pool of OBJECT.DAT, by its 1-based offset. */
	std::string objectName(int offset) const;
	/** One of the five irregular verbs: its plain form, or its form for he, she and it. */
	std::string verbForm(int index, bool third) const;
	static const int kVerbForms = 5;

private:
	std::string exeString(size_t at) const;

	Legend::MessageFile _messages;
	Common::Bytes _names, _exe;
};

} // namespace Hoboken

#endif
