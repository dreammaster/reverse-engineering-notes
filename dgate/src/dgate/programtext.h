/* Texts that are only in the program itself: a few object names, names of verbs, buttons. They are read from the user's DGATE.EXE, by the
 * address they have in the SVGA version, so none of them is in our source. The VGA version has the same data, a few bytes further down from
 * 0x83818 on: the addresses are translated here. */
#ifndef DGATE_PROGRAMTEXT_H
#define DGATE_PROGRAMTEXT_H

#include "common/types.h"

namespace DGate {

class ProgramText {
public:
	/** False if this isn't DGATE.EXE 1.2.0, SVGA or VGA. */
	bool load(const Common::Bytes &exe);
	bool isVga() const { return _vga; }
	/** The NUL-terminated string at an address of the program; empty if there is nothing at the address. */
	std::string string(uint32 address) const;
	/** `size` bytes of data; empty if they aren't there. */
	std::string bytes(uint32 address, uint32 size) const;
	/** The SVGA address for one that was read from the program's own data, which points into the version that is running. */
	uint32 fromProgram(uint32 address) const;

private:
	/** Where what has an SVGA address is in the running version. */
	uint32 local(uint32 address) const;

	struct Segment {
		uint32 address, size;
		size_t offset;       // in the file
	};
	Common::Bytes _exe;
	std::vector<Segment> _segments;
	bool _vga = false;
};

} // namespace DGate

#endif
