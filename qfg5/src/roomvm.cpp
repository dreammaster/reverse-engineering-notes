#include "roomvm.h"

#include <stdio.h>
#include <string.h>

namespace {

struct VmSlot {
	const char *name;
	int nargs;
};
struct VmClass {
	const char *name;
	const VmSlot *slots;
	int count;
};
#include "roomvm_slots.inc"

const VmSlot kSlots_ATOM[] = {{"Execute", 0}, {"Fire", 0}, {"SetStatus", 1}, {"SetRepeat", 2}, {"GetDone", 0}};
const VmSlot kSlots_FUNCTION[] = {{"StepDone", 0}};
const VmSlot kSlots_TIMER[] = {{"destroy", 1}, {"unlink", 0}, {"Start", 1}};
const VmSlot kSlots_REGIONS[] = {{"destroy", 1}, {"Region", 1}};
const VmSlot kSlots_EMITTER[] = {{"destroy", 1}, {"unlink", 0}, {"Start", 7}, {"Stop", 0}};
const VmSlot kSlots_VALUE[] = {{"destroy", 1}, {"?", 0}, {"?", 0}, {"?", 0}, {"?", 0}, {"?", 0}, {"?", 0}, {"?", 0}, {"?", 0}, {"?", 0}, {"?", 0}, {"?", 0},
	{"?", 0}, {"Set", 1}
};
const VmSlot kSlots_STACK[] = {{"destroy", 1}};
const VmClass kExtraClasses[] = {{"QGScriptAtom", kSlots_ATOM, 5}, {"engine function", kSlots_FUNCTION, 1}, {"looked up object", 0, 0}, {"unknown object", 0, 0}, {"QGTimer", kSlots_TIMER, 3}, {"walk regions", kSlots_REGIONS, 2}, {"effect emitter", kSlots_EMITTER, 4},
	{"world value", kSlots_VALUE, 14}, {"inventory stack", kSlots_STACK, 1}
};

const VmClass &classOf(int cls) {
	return cls < kVmClasses ? kClasses[cls] : kExtraClasses[cls - kVmClasses];
}

const uint32_t kSlotTrap = 0xE0000000;     // | class << 16 | slot * 4; see RoomVm::trap
const uint32_t kImportTrap = 0xE8000000;   // | index * 4

/* The KERNEL32 functions the room DLLs import: the C run-time starting up and keeping its heap. All __stdcall. */
#define WINDOWS_FUNCTIONS(X) \
	X(CloseHandle, 1) X(DeleteCriticalSection, 1) X(EnterCriticalSection, 1) X(ExitProcess, 1) X(FlushFileBuffers, 1) \
	X(FreeEnvironmentStringsA, 1) X(FreeEnvironmentStringsW, 1) X(GetACP, 0) X(GetCPInfo, 2) X(GetCommandLineA, 0) X(GetCurrentProcess, 0) \
	X(GetCurrentThreadId, 0) X(GetEnvironmentStrings, 0) X(GetEnvironmentStringsW, 0) X(GetFileType, 1) X(GetLastError, 0) X(GetLocaleInfoA, 4) \
	X(GetLocaleInfoW, 4) X(GetModuleFileNameA, 3) X(GetModuleHandleA, 1) X(GetOEMCP, 0) X(GetProcAddress, 2) X(GetStartupInfoA, 1) \
	X(GetStdHandle, 1) X(GetStringTypeA, 5) X(GetStringTypeW, 4) X(GetTickCount, 0) X(GetVersion, 0) X(GlobalAlloc, 2) X(GlobalFree, 1) \
	X(HeapAlloc, 3) X(HeapCreate, 3) X(HeapDestroy, 1) X(HeapFree, 3) X(HeapReAlloc, 4) X(HeapSize, 3) X(InitializeCriticalSection, 1) \
	X(InterlockedDecrement, 1) X(InterlockedIncrement, 1) X(IsBadCodePtr, 1) X(IsBadReadPtr, 2) X(IsBadWritePtr, 2) X(LCMapStringA, 6) \
	X(LCMapStringW, 6) X(LeaveCriticalSection, 1) X(LoadLibraryA, 1) X(MultiByteToWideChar, 6) X(RaiseException, 4) X(RtlUnwind, 4) \
	X(SetFilePointer, 4) X(SetHandleCount, 1) X(SetLastError, 1) X(SetStdHandle, 2) X(SetUnhandledExceptionFilter, 1) X(TerminateProcess, 2) \
	X(TlsAlloc, 0) X(TlsFree, 1) X(TlsGetValue, 1) X(TlsSetValue, 2) X(VirtualAlloc, 4) X(VirtualFree, 3) X(VirtualLock, 2) X(VirtualUnlock, 2) \
	X(WideCharToMultiByte, 8) X(WriteFile, 5)

enum {
#define X(name, args) kWin_##name,
	WINDOWS_FUNCTIONS(X)
#undef X
	kWinCount
};

struct WinFunction {
	const char *name;
	int nargs;
};
const WinFunction kWindows[] = {
#define X(name, args) {#name, args},
	WINDOWS_FUNCTIONS(X)
#undef X
};

inline uint32_t get32(const uint8_t *p) {
	return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

inline uint16_t get16(const uint8_t *p) {
	return (uint16_t)(p[0] | p[1] << 8);
}

} // End of anonymous namespace

/*------------------------------------------------------------------------*/

void GuestHeap::reset(uint32_t lo, uint32_t hi) {
	_lo = lo;
	_hi = hi;
	_used.clear();
	_free.clear();
	_free[lo] = hi - lo;
}

uint32_t GuestHeap::alloc(uint32_t size, uint32_t align) {
	if (!size)
		size = 1;
	size = (size + 15) & ~15u;
	for (std::map<uint32_t, uint32_t>::iterator it = _free.begin(); it != _free.end(); ++it) {
		const uint32_t start = it->first, length = it->second;
		const uint32_t at = (start + align - 1) & ~(align - 1);
		if (at - start > length || length - (at - start) < size)
			continue;
		const uint32_t tail = length - (at - start) - size;
		_free.erase(it);
		if (at != start)
			_free[start] = at - start;
		if (tail)
			_free[at + size] = tail;
		_used[at] = size;
		return at;
	}
	return 0;
}

void GuestHeap::release(uint32_t addr) {
	std::map<uint32_t, uint32_t>::iterator it = _used.find(addr);
	if (it == _used.end())
		return;
	uint32_t start = it->first, length = it->second;
	_used.erase(it);
	std::map<uint32_t, uint32_t>::iterator next = _free.lower_bound(start);
	if (next != _free.end() && next->first == start + length) {
		length += next->second;
		next = _free.erase(next);
	}
	if (next != _free.begin()) {
		--next;
		if (next->first + next->second == start) {
			next->second += length;
			return;
		}
	}
	_free[start] = length;
}

uint32_t GuestHeap::sizeOf(uint32_t addr) const {
	const std::map<uint32_t, uint32_t>::const_iterator it = _used.find(addr);
	return it == _used.end() ? 0 : it->second;
}

/*------------------------------------------------------------------------*/

RoomVm::RoomVm() : cpu(this), traceCalls(false), tickCount(1), _memory(kMemoryEnd - kImageBase + 16, 0), _constructor(0), _tlsNext(1), _lastError(0), _returnAddress(0) {
	memset(_vtables, 0, sizeof(_vtables));
	cpu.base = (uintptr_t)&_memory[0] - kImageBase;
	cpu.memLo = kImageBase;
	cpu.memSize = kMemoryEnd - kImageBase;
	cpu.fsBase = kThreadBlock;
	cpu.maxSteps = 20000000;
	_roomHeap.reset(kRoomHeap, kEngineHeap);
	_engineHeap.reset(kEngineHeap, kMemoryEnd);
}

void RoomVm::note(const std::string &what) {
	if (log.size() < 1000)
		log.push_back(what);
}

const char *RoomVm::className(int cls) {
	return classOf(cls).name;
}

int RoomVm::slotCount(int cls) {
	if (cls == kVmStandIn)
		cls = kVmCharSub;
	return classOf(cls).count;
}

const char *RoomVm::slotName(int cls, int slot) {
	if (cls == kVmStandIn)
		cls = kVmCharSub;
	return slot >= 0 && slot < classOf(cls).count ? classOf(cls).slots[slot].name : "?";
}

int RoomVm::slotArgs(int cls, int slot) {
	if (cls == kVmNull)
		return 0;
	if (cls == kVmStandIn) {
		if (slot * 4 == 0x3C)
			return 1;
		cls = kVmCharSub;
	}
	return slot >= 0 && slot < classOf(cls).count ? classOf(cls).slots[slot].nargs : -1;
}

void RoomVm::clear(uint32_t a, uint32_t size) {
	if (a >= kImageBase && a < kMemoryEnd && size <= kMemoryEnd - a)
		memset((void *)(cpu.base + a), 0, size);
}

uint32_t RoomVm::engineAlloc(uint32_t size) {
	const uint32_t a = _engineHeap.alloc(size);
	if (a)
		clear(a, size);
	else
		note("engine heap full");
	return a;
}

double RoomVm::readDouble(uint32_t a) const {
	const uint64_t u = cpu.read32(a) | (uint64_t)cpu.read32(a + 4) << 32;
	double d;
	memcpy(&d, &u, 8);
	return d;
}

void RoomVm::writeDouble(uint32_t a, double v) {
	uint64_t u;
	memcpy(&u, &v, 8);
	cpu.write32(a, (uint32_t)u);
	cpu.write32(a + 4, (uint32_t)(u >> 32));
}

std::string RoomVm::readString(uint32_t a) const {
	std::string s;
	for (int i = 0; a && i < 2048; i++) {
		const char c = (char)cpu.read8(a + i);
		if (!c)
			break;
		s += c;
	}
	return s;
}

void RoomVm::writeString(uint32_t a, const std::string &s) {
	for (size_t i = 0; i <= s.size(); i++)
		cpu.write8(a + (uint32_t)i, (uint8_t)s.c_str()[i]);
}

uint32_t RoomVm::newString(const std::string &s) {
	const uint32_t a = engineAlloc((uint32_t)s.size() + 1);
	if (a)
		writeString(a, s);
	return a;
}

uint32_t RoomVm::vtable(VmClassId cls) {
	if (!_vtables[cls]) {
		// room for the slots of the longest vtable, so that an index past a class's own slots traps too rather than reading a neighbour
		const uint32_t a = engineAlloc(4 * 260);
		for (int i = 0; i < 260; i++)
			cpu.write32(a + 4 * i, kSlotTrap | (uint32_t)cls << 16 | 4 * i);
		_vtables[cls] = a;
	}
	return _vtables[cls];
}

bool RoomVm::load(const uint8_t *dll, size_t size, std::string *error) {
	unload();
	auto bad = [error](const char *what) {
		if (error)
			*error = what;
		return false;
	};
	if (size < 0x100 || dll[0] != 'M' || dll[1] != 'Z')
		return bad("not a PE file");
	const uint32_t pe = get32(dll + 0x3C);
	if (pe + 0x100 > size || memcmp(dll + pe, "PE\0\0", 4))
		return bad("not a PE file");
	const int sections = get16(dll + pe + 6), optional = get16(dll + pe + 20);
	const uint8_t *opt = dll + pe + 24;
	const uint32_t entry = get32(opt + 16), imageBase = get32(opt + 28), imageSize = get32(opt + 56);
	if (imageBase != kImageBase || imageSize > 0x100000)
		return bad("not linked where a room is");
	for (int i = 0; i < sections; i++) {
		const uint8_t *h = opt + optional + 40 * i;
		if (h + 40 > dll + size)
			return bad("truncated");
		const uint32_t vsize = get32(h + 8), va = get32(h + 12), rawSize = get32(h + 16), raw = get32(h + 20);
		const uint32_t n = rawSize < vsize ? rawSize : vsize;
		if (va > imageSize || vsize > 0x100000 || raw > size || n > size - raw || va + n > 0x100000)
			return bad("bad section");
		memcpy(&_memory[va], dll + raw, n);
		if (get32(h + 36) & 0x20) {   // code
			cpu.codeLo = kImageBase + va;
			cpu.codeHi = cpu.codeLo + vsize;
		}
	}

	// the import address table gets one trap per function
	const uint32_t imports = get32(opt + 96 + 8);
	for (uint32_t d = kImageBase + imports; imports && cpu.read32(d + 12); d += 20) {
		const uint32_t names = cpu.read32(d) ? cpu.read32(d) : cpu.read32(d + 16), thunks = cpu.read32(d + 16);
		for (uint32_t i = 0; cpu.read32(kImageBase + names + 4 * i); i++) {
			const std::string name = readString(kImageBase + cpu.read32(kImageBase + names + 4 * i) + 2);
			int f = 0;
			while (f < kWinCount && name != kWindows[f].name)
				f++;
			if (f == kWinCount) {
				note("unknown import " + name);
				return bad("unknown import");
			}
			cpu.write32(kImageBase + thunks + 4 * i, kImportTrap | 4 * (uint32_t)_imports.size());
			_imports.push_back(f);
		}
	}

	// the export "Constructor"
	const uint32_t exports = kImageBase + get32(opt + 96);
	const uint32_t count = cpu.read32(exports + 24), functions = kImageBase + cpu.read32(exports + 28);
	const uint32_t names = kImageBase + cpu.read32(exports + 32), ordinals = kImageBase + cpu.read32(exports + 36);
	for (uint32_t i = 0; i < count && i < 64; i++)
		if (readString(kImageBase + cpu.read32(names + 4 * i)) == "Constructor")
			_constructor = kImageBase + cpu.read32(functions + 4 * cpu.read16(ordinals + 2 * i));
	if (!_constructor)
		return bad("no Constructor export");

	cpu.reg[X86::kEsp] = kStackTop - 16;
	write32(kThreadBlock, 0xFFFFFFFF);
	if (!call(kImageBase + entry, 0, 3, kImageBase, 1 /* DLL_PROCESS_ATTACH */, 0)) {
		_constructor = 0;
		return bad("DllMain failed");
	}
	return true;
}

void RoomVm::unload() {
	_constructor = 0;
	_imports.clear();
	_tls.clear();
	_tlsNext = 1;
	cpu.codeLo = cpu.codeHi = 0;
	cpu.clearError();
	memset(&_memory[0], 0, kEngineHeap - kImageBase);   // the image, the stack and the room's own heap
	_roomHeap.reset(kRoomHeap, kEngineHeap);
}

uint32_t RoomVm::construct(uint32_t game) {
	return _constructor ? call(_constructor, 0, 1, game) : 0;
}

uint32_t RoomVm::call(uint32_t fn, uint32_t thisPtr, int numArgs, uint32_t a, uint32_t b, uint32_t c) {
	const uint32_t args[3] = {a, b, c};
	const uint32_t r = cpu.call(fn, args, numArgs, thisPtr);
	if (!cpu.ok()) {
		note("room code: " + cpu.error());
		for (size_t i = 0; i < _recent.size(); i++)
			note("  after " + _recent[i]);
		_recent.clear();
		cpu.clearError();
		return 0;
	}
	return r;
}

bool RoomVm::external(X86 &x) {
	const uint32_t target = x.eip;
	if ((target & 0xF8000000) == kSlotTrap) {
		const int cls = (target >> 16) & 0xFF, slot = (target & 0xFFFF) / 4;
		if (cls >= kVmAllClasses)
			return false;
		const int n = slotArgs(cls, slot);
		const uint32_t ra = x.pop();
		if (n < 0) {   // the stack cannot be kept right
			char text[96];
			snprintf(text, sizeof(text), "call to unknown slot +0x%X of %s from %08X", slot * 4, className(cls), (unsigned)ra);
			note(text);
			return false;
		}
		uint32_t args[16];
		for (int i = 0; i < n && i < 16; i++)
			args[i] = x.pop();
		const uint32_t self = x.reg[X86::kEcx];
		x.eip = ra;   // where the call returns to; a nested call restores it
		const uint32_t esp = x.reg[X86::kEsp];
		const uint32_t outer = _returnAddress;
		_returnAddress = ra;
		const uint32_t r = engine((VmClassId)cls, slot, self, args, n);
		_returnAddress = outer;
		x.reg[X86::kEsp] = esp;
		x.eip = ra;
		x.reg[X86::kEax] = r;
		if (traceCalls) {
			char text[200];
			int len = snprintf(text, sizeof(text), "%s+0x%X %s(", className(cls), slot * 4, slotName(cls, slot));
			for (int i = 0; i < n && i < 6; i++)
				len += snprintf(text + len, sizeof(text) - len, "%s%X", i ? ", " : "", (unsigned)args[i]);
			snprintf(text + len, sizeof(text) - len, ") on %X -> %X, returning to %X, esp %X", (unsigned)self, (unsigned)r, (unsigned)ra, (unsigned)esp);
			if (_recent.size() >= 12)
				_recent.erase(_recent.begin());
			_recent.push_back(text);
		}
		return true;
	}
	if ((target & 0xF8000000) == kImportTrap) {
		const uint32_t index = (target - kImportTrap) / 4;
		if (index >= _imports.size())
			return false;
		const int f = _imports[index];
		const uint32_t ra = x.pop();
		uint32_t args[8];
		for (int i = 0; i < kWindows[f].nargs; i++)
			args[i] = x.pop();
		x.reg[X86::kEax] = windows(f, args);
		x.eip = ra;
		return true;
	}
	return false;
}

/// What the C run-time gets from Windows. It only has to be good enough to start up and to manage memory.
uint32_t RoomVm::windows(int function, const uint32_t *a) {
	switch (function) {
	case kWin_GetVersion:
		return 0x0A280105;   // Windows XP: the run-time then uses the system heap for everything
	case kWin_GetTickCount:
		return tickCount;
	case kWin_HeapCreate:
		return 1;
	case kWin_HeapAlloc: {
		const uint32_t p = _roomHeap.alloc(a[2]);
		if (p)
			clear(p, a[2]);
		else
			note("room heap full");
		return p;
	}
	case kWin_GlobalAlloc:
		return _roomHeap.alloc(a[1]);
	case kWin_GlobalFree:
		_roomHeap.release(a[0]);
		return 0;
	case kWin_HeapFree:
		_roomHeap.release(a[2]);
		return 1;
	case kWin_HeapSize:
		return _roomHeap.sizeOf(a[2]);
	case kWin_HeapReAlloc: {
		const uint32_t old = _roomHeap.sizeOf(a[2]), p = _roomHeap.alloc(a[3]);
		if (!p)
			return 0;
		clear(p, a[3]);
		memcpy((void *)(cpu.base + p), (const void *)(cpu.base + a[2]), old < a[3] ? old : a[3]);
		_roomHeap.release(a[2]);
		return p;
	}
	case kWin_VirtualAlloc:
		return a[0] ? a[0] : _roomHeap.alloc(a[1], 0x10000);
	case kWin_VirtualFree:
		if (a[2] & 0x8000)   // MEM_RELEASE
			_roomHeap.release(a[0]);
		return 1;
	case kWin_TlsAlloc:
		return _tlsNext++;
	case kWin_TlsSetValue:
		_tls[a[0]] = a[1];
		return 1;
	case kWin_TlsGetValue:
		return _tls[a[0]];
	case kWin_SetLastError:
		_lastError = a[0];
		return 0;
	case kWin_GetLastError:
		return _lastError;
	case kWin_GetCurrentThreadId:
	case kWin_SetHandleCount:
	case kWin_GetStdHandle:
		return function == kWin_GetStdHandle ? 8 - a[0] : 32;
	case kWin_GetFileType:
		return 2;   // a character device
	case kWin_GetStartupInfoA:
		clear(a[0], 68);
		write32(a[0], 68);
		return 0;
	case kWin_GetCommandLineA:
	case kWin_GetEnvironmentStrings: {
		const uint32_t p = _roomHeap.alloc(16);
		clear(p, 16);
		return p;
	}
	case kWin_GetModuleFileNameA:
		writeString(a[1], "room.dll");
		return 8;
	case kWin_GetACP:
		return 1252;
	case kWin_GetOEMCP:
		return 437;
	case kWin_GetCPInfo:
		clear(a[1], 18);
		write32(a[1], 1);   // one byte characters
		return 1;
	case kWin_MultiByteToWideChar:   // (codepage, flags, src, srcLen, dst, dstLen)
	case kWin_WideCharToMultiByte: { // (codepage, flags, src, srcLen, dst, dstLen, default, used)
		const bool widen = function == kWin_MultiByteToWideChar;
		const uint32_t src = a[2], dst = a[4], dstLen = a[5];
		uint32_t len = a[3];
		if (len == 0xFFFFFFFF)
			for (len = 0; (widen ? cpu.read8(src + len) : cpu.read16(src + 2 * len)) && len < 4096; len++) {
			}
		if (a[3] == 0xFFFFFFFF)
			len++;
		if (!dstLen)
			return len;
		for (uint32_t i = 0; i < len && i < dstLen; i++) {
			if (widen)
				cpu.write16(dst + 2 * i, cpu.read8(src + i));
			else
				cpu.write8(dst + i, (uint8_t)cpu.read16(src + 2 * i));
		}
		return len < dstLen ? len : dstLen;
	}
	case kWin_InterlockedIncrement:
	case kWin_InterlockedDecrement: {
		const uint32_t v = read32(a[0]) + (function == kWin_InterlockedIncrement ? 1 : -1);
		write32(a[0], v);
		return v;
	}
	case kWin_ExitProcess:
	case kWin_TerminateProcess:
	case kWin_RaiseException:
		note(std::string("the room called ") + kWindows[function].name);
		return 0;
	case kWin_CloseHandle:
	case kWin_FlushFileBuffers:
	case kWin_SetStdHandle:
	case kWin_WriteFile:
	case kWin_FreeEnvironmentStringsA:
	case kWin_FreeEnvironmentStringsW:
		return 1;
	default:
		return 0;   // nothing: no other modules, no locale data, no bad pointers
	}
}
