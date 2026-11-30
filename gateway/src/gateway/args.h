/* Reading the arguments of a host function. The generated code passes every 16-bit word of a call as one argument, so a far pointer is two arguments
 * (offset, segment) and a 32-bit value two (low, high).
 */
#ifndef GATEWAY_ARGS_H
#define GATEWAY_ARGS_H

#include "gateway/rt.h"

namespace GW {

struct ArgCursor {
	const intptr_t *a;
	int n, i;
	ArgCursor(const intptr_t *args, int nargs) : a(args), n(nargs), i(0) {}
	intptr_t word() { return i < n ? a[i++] : 0; }
	/** a far pointer: the words offset, segment */
	intptr_t ptr() {
		intptr_t lo = word(), hi = word();
		return (intptr_t)(((uint32_t)(hi & 0xFFFF) << 16) | (uint32_t)(lo & 0xFFFF));
	}
	/** a 32-bit value: the words low, high */
	intptr_t dword() {
		return ptr();
	}
};

} // namespace GW

#endif
