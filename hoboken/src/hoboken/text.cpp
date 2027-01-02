#include "hoboken/text.h"

#include "hoboken/tables/text.inc"

namespace Hoboken {

bool GameText::load(const Common::GameFiles &files) {
	Common::Bytes messages;
	return files.load("HOBOSTR.DAT", messages) && _messages.load(messages) && files.load("OBJECT.DAT", _names) && files.load("SLH.EXE", _exe);
}

std::string GameText::exeString(size_t at) const {
	std::string s;
	for (; at < _exe.size() && _exe[at]; at++)
		s += (char)_exe[at];
	return s;
}

std::string GameText::get(TextRef ref) const {
	if (!ref)
		return std::string();
	return (ref >> 24) == 0xF0 ? _messages.string(ref) : exeString(kExeData + ref);
}

std::string GameText::objectName(int offset) const {
	std::string s;
	// a u16 size, then the pool
	for (size_t at = (size_t)offset + 1; offset > 0 && at < _names.size() && _names[at]; at++)
		s += (char)_names[at];
	return s;
}

std::string GameText::verbForm(int index, bool third) const {
	return exeString(kExeVerbForms + 12 * index + (third ? 6 : 0));
}

} // namespace Hoboken
