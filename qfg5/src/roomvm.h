/*
 * A room DLL running in the interpreter (x86.h): its image, stack and heaps in one guest address space, the Windows functions its C run-time
 * imports, and the engine's side of the calls it makes. A subclass supplies what the engine does (roomengine.h); this file knows nothing about
 * the game.
 *
 * Engine objects are guest memory too, laid out as the rooms expect: a vtable pointer first, and fields the room code reads and writes directly.
 * Their vtables hold trap addresses, outside the code, that stand for {class, slot}; calling one reaches engine(). The classes, the slots and the
 * number of arguments each slot pops are those of QfG5.exe (roomvm_slots.inc).
 */
#ifndef QFG5_ROOMVM_H
#define QFG5_ROOMVM_H

#include "x86.h"
#include <map>
#include <string>
#include <vector>

/// Memory handed out from a range of guest addresses.
class GuestHeap {
public:
	GuestHeap() : _lo(0), _hi(0) {
	}
	void reset(uint32_t lo, uint32_t hi);
	uint32_t alloc(uint32_t size, uint32_t align = 16);   ///< 0 when full
	void release(uint32_t addr);
	uint32_t sizeOf(uint32_t addr) const;                 ///< 0 if not an allocation

private:
	uint32_t _lo, _hi;
	std::map<uint32_t, uint32_t> _free, _used;           ///< address to size
};

/// The engine classes rooms call into, in the order of roomvm_slots.inc.
enum VmClassId {
	kVmGame, kVmScript, kVmSound, kVmTree, kVmChar, kVmPage, kVmEffect, kVmApp, kVmHero, kVmInventory, kVmTalk, kVmPlayer, kVmCharSub,
	kVmPlayerSub, kVmModel, kVmWorldObject, kVmFreeModel, kVmSys, kVmResMgr, kVmParticles, kVmNavMgr, kVmNodeSub, kVmScript2, kVmScript3, kVmRoom,
	kVmVoice, kVmGraphic, kVmObject2D, kVmPanorama, kVmMenuDlg,
	kVmClasses,
	// not in roomvm_slots.inc: they are made up here
	kVmAtom = kVmClasses,   ///< a script step: Execute, Fire, SetStatus, SetRepeat, GetDone
	kVmFunction,            ///< plain __cdecl functions of the engine that rooms are handed pointers to
	kVmStandIn,             ///< an object FindObject makes up: the second base class of a character, but slot +0x3C takes an argument
	kVmNull,                ///< objects nothing is known about: every slot answers 0 and pops nothing
	kVmTimer,               ///< QGTimer: destroy, unlink, Start(milliseconds)
	kVmRegions,             ///< the walk regions of the view (QGPanorama +0xB8): destroy, Region(number)
	kVmEmitter,             ///< second base class of an effect: destroy, unlink, Start(three doubles, count), Stop
	kVmValue,               ///< a number the world keeps: destroy, and +0x34 Set(value)
	kVmStack,               ///< a stack of the inventory: destroy
	kVmAllClasses
};

class RoomVm : public X86::Host {
public:
	RoomVm();

	enum {
		kImageBase = 0x10000000,   ///< where every room DLL is linked to load
		kStackTop = 0x10180000,
		kThreadBlock = 0x10180000,
		kRoomHeap = 0x10200000,    ///< the DLL's own allocations; emptied by unload()
		kEngineHeap = 0x10C00000,  ///< engine objects; kept across rooms
		kMemoryEnd = 0x11000000
	};

	/// Map a room DLL, run its DllMain. False with `error` set if it cannot.
	bool load(const uint8_t *dll, size_t size, std::string *error);
	void unload();
	bool loaded() const {
		return _constructor != 0;
	}
	/// Call the DLL's Constructor(game) and return the room object.
	uint32_t construct(uint32_t game);

	/// Call a guest function (__cdecl or __thiscall). A fault is logged and returns 0.
	uint32_t call(uint32_t fn, uint32_t thisPtr, int numArgs, uint32_t a = 0, uint32_t b = 0, uint32_t c = 0);
	/// The address in slot `slot` of the vtable of the object at `obj`.
	uint32_t method(uint32_t obj, int slot) {
		return cpu.read32(cpu.read32(obj) + 4 * slot);
	}
	bool isCode(uint32_t a) const {
		return a >= cpu.codeLo && a < cpu.codeHi;
	}

	// guest memory
	uint32_t read32(uint32_t a) const {
		return cpu.read32(a);
	}
	void write32(uint32_t a, uint32_t v) {
		cpu.write32(a, v);
	}
	double readDouble(uint32_t a) const;
	void writeDouble(uint32_t a, double v);
	std::string readString(uint32_t a) const;
	void writeString(uint32_t a, const std::string &s);
	void clear(uint32_t a, uint32_t size);
	uint32_t newString(const std::string &s);          ///< in the engine heap
	uint32_t engineAlloc(uint32_t size);               ///< zeroed
	void engineFree(uint32_t a) {
		_engineHeap.release(a);
	}

	/// The address that stands for slot `slot` of class `cls`, e.g. a kVmFunction to pass as a callback.
	static uint32_t trap(VmClassId cls, int slot) {
		return 0xE0000000 | (uint32_t)cls << 16 | 4 * slot;
	}
	/// A vtable of class `cls`, made once. An object is a block whose first dword is one.
	uint32_t vtable(VmClassId cls);
	static const char *className(int cls);
	static const char *slotName(int cls, int slot);
	static int slotArgs(int cls, int slot);            ///< -1 unknown
	static int slotCount(int cls);

	/// Faults and calls nobody implemented, newest last.
	std::vector<std::string> log;
	void note(const std::string &what);

	/// While engine() runs: where the room will continue.
	uint32_t returnAddress() const {
		return _returnAddress;
	}

	X86 cpu;
	/// Set to follow faults with the engine calls that led to them.
	bool traceCalls;
	/// What GetTickCount answers, in ms: rooms time some moves by it. Never 0, which they take for "not begun".
	uint32_t tickCount;

protected:
	/// A call to slot `slot` of an object of class `cls`; `self` is the address the room used. Returns eax.
	virtual uint32_t engine(VmClassId cls, int slot, uint32_t self, const uint32_t *args, int numArgs) = 0;

private:
	std::vector<uint8_t> _memory;
	GuestHeap _roomHeap, _engineHeap;
	uint32_t _vtables[kVmAllClasses];
	uint32_t _constructor;
	uint32_t _tlsNext, _lastError, _returnAddress;
	std::map<uint32_t, uint32_t> _tls;
	std::vector<int> _imports;                          ///< which Windows function each import trap stands for
	std::vector<std::string> _recent;                   ///< the latest engine calls, with traceCalls

	bool external(X86 &cpu) override;
	uint32_t windows(int function, const uint32_t *args);
};

#endif
