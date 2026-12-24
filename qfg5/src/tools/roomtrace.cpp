// roomtrace: load a QfG5 room DLL into a 32-bit host, give it a fake QGGame built from thiscall stubs and log every
// engine call it makes while running Constructor() / Init().  Build with the i686 MinGW:
//   /c/mingw32/bin/g++ -O1 -static -fno-omit-frame-pointer -o build/roomtrace.exe src/tools/roomtrace.cpp src/x86.cpp
// Usage: roomtrace <RoomNNN.dll> [steps]     (steps: 0 = Constructor only, 1 = + Init (default), 2 = + Cleanup)
// Environment: QFG5_HOUR (time of day, default 12), QFG5_RESTORING (run Init as after loading a saved game), QFG5_STACK (log the stack depth of
// every call), and those of the probes further down.
// Stub tables come from tools/gen_trace_stubs.py (arity of every slot taken from the original `retn N`).
#include <windows.h>
#include <stdint.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <map>
#include <vector>
#include <string>
#include "../x86.h"

static uint32_t gHeroClass = 1, gHeroStat13 = 1, gHeroOther = 1;   // probe: hero class word and stat 13 as seen by the room
enum { CLS_GAME, CLS_SCRIPT, CLS_SOUND, CLS_TREE, CLS_CHAR, CLS_PAGE, CLS_EFFECT, CLS_APP, CLS_HERO, CLS_INV, CLS_TALK, CLS_PLAYER, CLS_CSUB, CLS_PSUB, CLS_MODEL, CLS_WOBJ, CLS_FREE, CLS_SYS, CLS_RESMGR, CLS_PARTICLES, CLS_NAVMGR, CLS_G2SUB, CLS_SCRIPT2, CLS_SCRIPT3, CLS_QGROOM, CLS_VOICE, CLS_GRAPHIC, CLS_OBJECT2D, CLS_PANORAMA, CLS_MENUDLG, NCLS };
struct StubInfo {
	const char *name;
	int nargs;
	int unk;
	void *fn;
};
struct ClassInfo {
	const char *name;
	const StubInfo *tbl;
	int n;
};

// frame of the stub being run: with QFG5_STACK set, the caller's stack depth and return address are logged, which shows a call that unbalances it
static void *gFrame;
static uint32_t g_emuRa;   // while interpreted code is calling: where it will return to (a stub's own return address is in the trampoline)
static uint32_t onCall(int cls, int slot, void *self, uint32_t *v, int n);
#include "roomtrace_stubs.inc"

typedef void *(__attribute__((thiscall)) *Fn0)(void *);
typedef void (__attribute__((thiscall)) *Fn1)(void *, uint32_t);
typedef uint32_t (__attribute__((thiscall)) *Fn2)(void *, uint32_t, uint32_t);

static FILE *g_log;
static jmp_buf g_recover;
static volatile int g_canRecover;   // set while a crash in room code should return to main instead of ending the process
static DWORD g_safeSeh;   // head of the exception frame chain (fs:0) when g_recover was set
static void recoverStub() {
	__writefsdword(0, g_safeSeh);   // room code may have left stale frames behind
	longjmp(g_recover, 1);
}
// Room code that loops forever on a mock result: after `ms` without the call returning, move the main thread to the recovery point.
struct Watchdog {
	HANDLE thread;
	int ms;
};
static DWORD WINAPI watchdog(void *arg) {
	Watchdog *w = (Watchdog *)arg;
	Sleep(w->ms);
	if (g_canRecover) {
		SuspendThread(w->thread);
		CONTEXT c;
		c.ContextFlags = CONTEXT_CONTROL;
		if (g_canRecover && GetThreadContext(w->thread, &c)) {
			g_canRecover = 0;
			c.Eip = (DWORD)(uintptr_t)&recoverStub;
			SetThreadContext(w->thread, &c);
		}
		ResumeThread(w->thread);
	}
	return 0;
}
static HMODULE g_roomModule;
static uint32_t g_contextTree;   // first argument of the last SetRoomContext
struct Character {
	uint8_t *obj;                      // the QGCharacter mock
	uint32_t model, callback, tree, noun;
};
static std::vector<Character> g_characters;       // as the room creates them
static std::map<uint32_t, uint32_t> g_treeIds;    // message tree object -> its number
// A conversation menu: a dialogue page run for (tree, noun, verb, cond). `page` is 0 for a script's ShowDialogPage step.
struct Menu {
	uint32_t page, tree, noun, verb, cond, callback;
};
static std::vector<Menu> g_menus;                 // in the order they are opened
static std::map<uint32_t, uint32_t> g_pageTrees;  // QGPage object -> the tree it was made with
struct Pending {
	uint32_t fn, arg;
};
static std::vector<Pending> g_pending;            // room functions that script steps would call

static bool isRoomCode(uint32_t v) {
	MEMORY_BASIC_INFORMATION mbi;
	return VirtualQuery((const void *)(uintptr_t)v, &mbi, sizeof(mbi)) && mbi.AllocationBase == (void *)g_roomModule &&
	       (mbi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE));
}
static int g_depth;

struct Obj {
	int cls;
	int id;
};
static std::map<void *, Obj> g_objs;
static bool g_quietNew, g_inChar;
static void *mkObj(int cls, const char *what = "", int subCls = -1);
static int g_nextId = 1;

// vtable offset of the `call [reg+disp]` that ends at `ra`, -1 if it is some other kind of call
static int slotOfCall(const uint8_t *ra) {
	if (ra[-6] == 0xFF && (ra[-5] & 0xF8) == 0x90)
		return *(const int32_t *)(ra - 4);
	if (ra[-3] == 0xFF && (ra[-2] & 0xF8) == 0x50)
		return ra[-1];
	if (ra[-2] == 0xFF && (ra[-1] & 0xF8) == 0x10)
		return 0;
	return -1;
}

static uint32_t __attribute__((thiscall)) sUnknown(void *self) {
	const uint8_t *ra = (const uint8_t *)(g_emuRa ? (void *)(uintptr_t)g_emuRa : __builtin_return_address(0));
	const auto it = g_objs.find(self);
	fprintf(g_log, "  !! call through UNKNOWN vtable slot +0x%X of %s (self=%p, from %p)\n", slotOfCall(ra),
	        it != g_objs.end() ? classes[it->second.cls].name : "?", self, (const void *)ra);
	fflush(g_log);
	fflush(g_log);
	return 0;
}

// FindObject (QGGame +0x04). Some call sites use the result as it is; others treat it as the object's +0x10 subobject and subtract 0x10 to get the
// QGCharacter back. Tell them apart by looking for `add eax,-0x10` right after the call, and return the matching pointer.
static uint32_t __attribute__((thiscall)) sFindObject(void *self, uint32_t id) {
	const uint8_t *ra = (const uint8_t *)(g_emuRa ? (void *)(uintptr_t)g_emuRa : __builtin_return_address(0));
	uint32_t r = onCall(CLS_GAME, 1, self, &id, 1);
	// add reg,-0x10 / lea reg,[reg-0x10] soon after the call (not ebp or esp relative: those are locals)
	for (int i = 0; i < 16 && !IsBadReadPtr(ra + i, 3); i++)
		if ((ra[i] == 0x83 && (ra[i + 1] & 0xF8) == 0xC0 && ra[i + 2] == 0xF0) ||
		        (ra[i] == 0x8D && (ra[i + 1] & 0xC0) == 0x40 && (ra[i + 1] & 7) != 4 && (ra[i + 1] & 7) != 5 && ra[i + 2] == 0xF0))
			return r + 0x10;
	return r;
}

// ChangeRoom (QGGame +0x38): (const int dest[3] = {room, view, entry}, mode). Log the destination, not just the pointer.
static uint32_t __attribute__((thiscall)) sChangeRoom(void *self, const int *dest, uint32_t mode) {
	uint32_t args[2] = {(uint32_t)(uintptr_t)dest, mode};
	if (!IsBadReadPtr(dest, 12))
		fprintf(g_log, "== ChangeRoom %d %d %d %u\n", dest[0], dest[1], dest[2], mode);
	return onCall(CLS_GAME, 14, self, args, 2);
}

// Allocate a mock object of class `cls`: byte block (zeroed, large) with the stub vtable in the first dword.
static void *mkObj(int cls, const char *what, int subCls) {
	enum { SIZE = 0x1000 };
	uint8_t *b = (uint8_t *)calloc(1, SIZE);
	void **vt = (void **)calloc(260, sizeof(void *));
	for (int i = 0; i < 260; i++)
		vt[i] = (void *)sUnknown;
	for (int i = 0; i < classes[cls].n; i++)
		vt[i] = classes[cls].tbl[i].fn;
	if (cls == CLS_GAME) {
		vt[1] = (void *)sFindObject;
		vt[14] = (void *)sChangeRoom;
	}
	*(void ***)b = vt;
	if (cls == CLS_CHAR || cls == CLS_HERO || cls == CLS_PAGE || cls == CLS_WOBJ || cls == CLS_FREE)   // +0x30: the object's 3-D model instance
		*(void **)(b + 0x30) = mkObj(CLS_MODEL, "obj+0x30");
	if (cls == CLS_WOBJ || cls == CLS_FREE)   // the pointer rooms get is the object's +0x10 subobject, so the model is at +0x20
		*(void **)(b + 0x20) = *(void **)(b + 0x30);
	if ((cls == CLS_CHAR || cls == CLS_PAGE || cls == CLS_EFFECT) && !g_inChar) {   // +0x20: a nested object of the same family
		g_inChar = true;
		*(void **)(b + 0x20) = mkObj(cls, "obj+0x20", cls == CLS_CHAR ? CLS_CSUB : -1);
		g_inChar = false;
	}
	if (cls == CLS_HERO || cls == CLS_CHAR || cls == CLS_PLAYER) {
		// e.g. int at +0x7C compared with 0x8000, a pointer at +0x8C, and a vtable that rooms call slots without arguments on
		uint8_t *s = (uint8_t *)calloc(1, 0x1000);
		void **svt = (void **)calloc(260, sizeof(void *));
		for (int i = 0; i < 260; i++)
			svt[i] = (void *)sUnknown;
		*(void ***)s = svt;
		*(void **)(s + 0x8C) = calloc(1, 0x400);
		*(void **)(b + 0x280) = s;
	}
	if (cls == CLS_SOUND)
		*(void **)(b + 0x1C) = calloc(1, 0x400);   // sound impl (+0x4A etc. written directly by rooms)
	// objects with a secondary vtable at +0x10 (G2Node-derived): point it at the same table
	*(void ***)(b + 0x10) = vt;
	if (subCls < 0 && (cls == CLS_SOUND || cls == CLS_SCRIPT || cls == CLS_SCRIPT2 || cls == CLS_SCRIPT3 || cls == CLS_PAGE || cls == CLS_EFFECT))
		subCls = CLS_G2SUB;
	if (subCls >= 0) {   // secondary vtable at +0x10; the secondary part's +0x20 points back at the primary object
		void **vt2 = (void **)calloc(260, sizeof(void *));
		for (int i = 0; i < 260; i++)
			vt2[i] = (void *)sUnknown;
		for (int i = 0; i < classes[subCls].n; i++)
			vt2[i] = classes[subCls].tbl[i].fn;
		*(void ***)(b + 0x10) = vt2;
		if (subCls == CLS_PSUB) {
			*(void **)(b + 0x30) = mkObj(CLS_MODEL, "player+0x30");
		}
	}
	Obj o = {cls, g_nextId++};
	g_objs[b] = o;
	g_objs[b + 0x10] = o;
	if (!g_quietNew)
		fprintf(g_log, "%*s[new %s#%d %s -> %p]\n", g_depth * 2, "", classes[cls].name, o.id, what, (void *)b);
	return b;
}

static uint8_t *g_game;
static int g_unwound;

// What `QGGame` slot returns which kind of mock.  Offsets are the slot's byte offset in QGGame_vtbl.
static int returnClass(int off) {
	switch (off) {
	case 0x2C:
	case 0x130:
	case 0x1F8:
		return CLS_SCRIPT;
	case 0x30:
		return CLS_SCRIPT2;
	case 0x34:
		return CLS_SCRIPT3;
	case 0xB4:
	case 0xBC:
		return CLS_SOUND;
	case 0x11C:
		return CLS_TREE;
	case 0x138:
	case 0x150:
		return CLS_PAGE;
	case 0x200:
		return CLS_EFFECT;
	case 0xD4:
	case 0xD8:
	case 0xDC:
		return CLS_CHAR;   // (created with the CSUB secondary vtable, see onCall)
	case 0x22C:
	case 0x230:
		return CLS_WOBJ;
	case 0x10C:
		return CLS_FREE;
	case 0x114:
	case 0x118:
	case 0x144:
	case 0x1C0:
	case 0x224:
	case 0x14:
	case 0x1D8:
		return CLS_PAGE;   // NewObj: kind decided by arguments; PAGE is a placeholder
	default:
		return -1;
	}
}

static uint32_t onCall(int cls, int slot, void *self, uint32_t *v, int n) {
	const StubInfo &si = classes[cls].tbl[slot];
	auto it = g_objs.find(self);
	int id = it != g_objs.end() ? it->second.id : 0;
	if (cls == CLS_GAME) {
		fprintf(g_log, "%*sGame+0x%03X %s(", g_depth * 2, "", slot * 4, si.name);
	} else {
		fprintf(g_log, "%*s%s#%d +0x%02X %s(", g_depth * 2, "", classes[cls].name, id, slot * 4, si.name);
	}
	for (int i = 0; i < n; i++)
		fprintf(g_log, "%s0x%X", i ? ", " : "", v[i]);
	fprintf(g_log, ")");
	if (getenv("QFG5_STACK")) {
		const uint32_t *f = (const uint32_t *)gFrame;   // saved ebp, return address, arguments
		fprintf(g_log, " {from %X sp %p}", g_emuRa ? g_emuRa : f[1], (const void *)(f + 2 + n));
	}
	uint32_t ret = 0;
	if (cls == CLS_GAME && slot * 4 == 0x13C && n == 4) {   // RunDialogPage(page, noun, verb, cond)
		const Menu m = {v[0], g_pageTrees[v[0]], v[1] & 0xFFFF, v[2] & 0xFFFF, v[3] & 0xFFFF, 0};
		g_menus.push_back(m);
	}
	if (cls == CLS_SCRIPT && slot * 4 == 0x174 && n == 8) {   // ShowDialogPage(time, delay, tree, noun, verb, cond, callback, 1)
		const Menu m = {0, v[2], v[3] & 0xFFFF, v[4] & 0xFFFF, v[5] & 0xFFFF, v[6]};
		g_menus.push_back(m);
	}
	if (cls == CLS_SCRIPT && (slot * 4 == 0x134 || slot * 4 == 0x130) && n >= 3 && isRoomCode(v[2])) {   // CallFn1/2(time, delay, fn, arg)
		const Pending p = {v[2], n > 3 ? v[3] : 0};
		g_pending.push_back(p);
	}
	if (cls == CLS_GAME && slot * 4 == 0x184 && n > 0)
		g_contextTree = v[0];
	if (cls == CLS_GAME && slot * 4 == 0x1C8 && n == 2 && v[1] <= 0x100)   // fills (buffer, bytes): rooms read it at once, so leave no garbage
		memset((void *)(uintptr_t)v[0], 0, v[1]);
	if (cls == CLS_CSUB && slot * 4 == 0x38 && n == 2)   // SetMessageTree(tree, noun): the lines about a character
		for (size_t i = 0; i < g_characters.size(); i++)
			if (g_characters[i].obj + 0x10 == self) {
				g_characters[i].tree = v[0];
				g_characters[i].noun = v[1] & 0xFFFF;
			}
	g_quietNew = true;
	if (cls == CLS_GAME) {
		int rc = returnClass(slot * 4);
		if (rc >= 0) {
			ret = (uint32_t)(uintptr_t)mkObj(rc, si.name, rc == CLS_CHAR ? CLS_CSUB : -1);
			if (slot * 4 == 0x11C && n > 0)
				g_treeIds[ret] = v[0];
			if (slot * 4 == 0x138 && n == 4)   // NewQGPage(tree, 1, graphic, graphic)
				g_pageTrees[ret] = v[0];
			if (rc == CLS_CHAR && n > 0) {   // NewCharacter*(model, ..., callback): the callback is the argument inside the room DLL
				Character c = {(uint8_t *)(uintptr_t)ret, v[0], 0, 0, 0};
				for (int i = 1; i < n; i++)
					if (isRoomCode(v[i]))
						c.callback = v[i];
				g_characters.push_back(c);
			}
		} else if (slot * 4 == 0x4) {   // FindObject(id): one CHAR mock per id
			static std::map<uint32_t, void *> byId;
			void *&o = byId[v[0]];
			if (!o)
				o = mkObj(CLS_CHAR, "FindObject", CLS_CSUB);
			ret = (uint32_t)(uintptr_t)o;
		}
	}
	if (cls == CLS_GAME && slot * 4 == 0x1C && n == 4) {   // GetEntryPoint(entry, double pos[3], double *orientation, int *region): zeros
		if (v[1])
			memset((void *)(uintptr_t)v[1], 0, 24);
		if (v[2])
			memset((void *)(uintptr_t)v[2], 0, 8);
		if (v[3])
			memset((void *)(uintptr_t)v[3], 0, 4);
		ret = 1;
	}
	if (cls == CLS_APP && slot == 2 && n == 1)
		ret = v[0] ? (uint32_t)(rand() % v[0]) : 0;   // Random(n)
	if (cls == CLS_CHAR && slot * 4 == 0xD8)
		ret = (uint32_t)(uintptr_t)mkObj(CLS_CHAR, "char+0xD8", CLS_CSUB);   // returns another character-like object (Room200)
	if (cls == CLS_CSUB && slot * 4 == 0xD8)
		ret = (uint32_t)(uintptr_t)mkObj(CLS_VOICE, "csub+0xD8");   // returns a pointer member (+0x608 of the character)
	if (cls == CLS_MODEL && slot * 4 == 0x18) {   // returns a pointer into the model data
		static double data[64];
		ret = (uint32_t)(uintptr_t)data;
	}
	if (cls == CLS_PSUB && slot * 4 == 0xD8)
		ret = (uint32_t)(uintptr_t) * (void **)(g_game + 0x80);   // QGPlayer_GetHeroChar
	if (cls == CLS_HERO) {
		ret = gHeroOther;
		if (slot * 4 == 0x58)
			ret = gHeroClass;   // GetClassWord (+0x160)
		if (slot * 4 == 0x28 && n == 1)
			ret = v[0] == 13 ? gHeroStat13 : 1;   // GetStat(n)
	}
	if (cls == CLS_TREE && slot == 1)
		ret = (uint32_t)(uintptr_t)"MockText";   // GetValue(noun, verb, cond, seq) returns a C string
	g_quietNew = false;
	fprintf(g_log, " -> 0x%X", ret);
	if (cls == CLS_GAME && g_objs.count((void *)(uintptr_t)ret)) {
		const Obj &ro = g_objs[(void *)(uintptr_t)ret];
		fprintf(g_log, " %s#%d", classes[ro.cls].name, ro.id);
	}
	fprintf(g_log, "\n");
	fflush(g_log);
	return ret;
}

// Vectored handler: it runs even when room code has damaged the stack or the frame chain.
static LONG WINAPI crashHandler(EXCEPTION_POINTERS *e) {
	DWORD code = e->ExceptionRecord->ExceptionCode;
	if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_ILLEGAL_INSTRUCTION && code != EXCEPTION_PRIV_INSTRUCTION &&
	        code != EXCEPTION_INT_DIVIDE_BY_ZERO && code != EXCEPTION_STACK_OVERFLOW)
		return EXCEPTION_CONTINUE_SEARCH;
	fprintf(g_log, "\n!! EXCEPTION 0x%08lX at %p (access addr %p)\n", e->ExceptionRecord->ExceptionCode, e->ExceptionRecord->ExceptionAddress,
	        e->ExceptionRecord->NumberParameters > 1 ? (void *)e->ExceptionRecord->ExceptionInformation[1] : nullptr);
	CONTEXT *c = e->ContextRecord;
	fprintf(g_log, "   eax=%08lX ecx=%08lX edx=%08lX ebx=%08lX esi=%08lX edi=%08lX esp=%08lX\n", c->Eax, c->Ecx, c->Edx, c->Ebx, c->Esi, c->Edi, c->Esp);
	HMODULE m = nullptr;
	GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)e->ExceptionRecord->ExceptionAddress, &m);
	char path[MAX_PATH] = "?";
	if (m)
		GetModuleFileNameA(m, path, sizeof path);
	fprintf(g_log, "   module %s base %p  rva 0x%lX\n", path, (void *)m, (unsigned long)((uint8_t *)e->ExceptionRecord->ExceptionAddress - (uint8_t *)m));
	fprintf(g_log, "   stack words inside modules:");
	for (int i = 0; i < 96; i++) {
		uint32_t w = ((uint32_t *)c->Esp)[i];
		HMODULE mm = nullptr;
		if (w >= 0x10000 && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)(uintptr_t)w, &mm) && mm == m)
			fprintf(g_log, " %X", w);
	}
	fprintf(g_log, "\n   return addresses in the room DLL:");
	for (int i = 0; i < 256 && g_roomModule; i++) {
		uint32_t w = ((uint32_t *)c->Esp)[i];
		uint32_t off = w - (uint32_t)(uintptr_t)g_roomModule;
		MEMORY_BASIC_INFORMATION mbi;   // no IsBadReadPtr here: it faults and would re-enter this handler
		if (off >= 0x1000 && off < 0x20000 && VirtualQuery((void *)(uintptr_t)(w - 6), &mbi, sizeof mbi) && mbi.State == MEM_COMMIT) {
			const uint8_t *p = (const uint8_t *)(uintptr_t)w;
			if (p[-5] == 0xE8 || p[-6] == 0xFF || p[-3] == 0xFF || p[-2] == 0xFF)   // preceded by a call instruction
				fprintf(g_log, " %X", off);
		}
	}
	fprintf(g_log, "\n");
	fflush(g_log);
	g_unwound = 1;
	if (g_canRecover) {
		g_canRecover = 0;
		e->ContextRecord->Eip = (DWORD)(uintptr_t)&recoverStub;
		return EXCEPTION_CONTINUE_EXECUTION;
	}
	ExitProcess(2);
	return EXCEPTION_EXECUTE_HANDLER;
}

// With QFG5_EMU set the room's code is run by the interpreter of src/x86.cpp instead of by the processor, over the same memory and the same mock
// engine, so that the two traces can be compared (tools/emu_check.py).
struct HostRegs {
	uint32_t esp, ecx, edx, eax;
};
// call `target` with the interpreter's stack, ecx and edx; a callee that pops its arguments moves regs->esp
extern "C" void hostCall(uint32_t target, HostRegs *regs);
asm(".text\n"
    ".globl _hostCall\n"
    "_hostCall:\n"
    "  pushl %ebp\n"
    "  movl %esp, %ebp\n"
    "  pushl %ebx\n"
    "  pushl %esi\n"
    "  pushl %edi\n"
    "  movl 12(%ebp), %esi\n"
    "  movl 8(%ebp), %eax\n"
    "  movl %esp, %ebx\n"
    "  movl 0(%esi), %esp\n"
    "  movl 4(%esi), %ecx\n"
    "  movl 8(%esi), %edx\n"
    "  call *%eax\n"
    "  movl %esp, 0(%esi)\n"
    "  movl %ebx, %esp\n"
    "  movl %eax, 12(%esi)\n"
    "  movl %edx, 8(%esi)\n"
    "  popl %edi\n"
    "  popl %esi\n"
    "  popl %ebx\n"
    "  popl %ebp\n"
    "  ret\n");

// everything outside the room's code section is native: the mock engine and the DLL's imports
struct NativeHost : X86::Host {
	bool external(X86 &cpu) override {
		const uint32_t target = cpu.eip, ra = cpu.pop(), outer = g_emuRa;
		HostRegs r = {cpu.reg[X86::kEsp], cpu.reg[X86::kEcx], cpu.reg[X86::kEdx], 0};
		g_emuRa = ra;
		hostCall(target, &r);
		g_emuRa = outer;
		cpu.reg[X86::kEsp] = r.esp;
		cpu.reg[X86::kEax] = r.eax;
		cpu.reg[X86::kEdx] = r.edx;
		cpu.eip = ra;
		return true;
	}
};
static X86 *g_emu;

// Call into the room: __thiscall on `self` with up to two arguments, or, with no `self`, __cdecl with up to three.
static uint32_t roomCall(const void *fn, void *self, int n, uint32_t a = 0, uint32_t b = 0, uint32_t c = 0) {
	if (g_emu) {
		const uint32_t args[3] = {a, b, c};
		const uint32_t r = g_emu->call((uint32_t)(uintptr_t)fn, args, n, (uint32_t)(uintptr_t)self);
		if (!g_emu->ok()) {
			fprintf(g_log, "\n!! interpreter: %s\n", g_emu->error().c_str());
			g_emu->clearError();
		}
		return r;
	}
	if (!self)
		return ((uint32_t(__cdecl *)(uint32_t, uint32_t, uint32_t))fn)(a, b, c);
	if (n == 0)
		return (uint32_t)(uintptr_t)((Fn0)fn)(self);
	if (n == 1) {
		((Fn1)fn)(self, a);
		return 0;
	}
	return ((Fn2)fn)(self, a, b);
}

// Run what this is where many talk handlers build their menu.
static void runPending() {
	for (size_t i = 0; i < g_pending.size() && i < 16; i++) {
		fprintf(g_log, "== Run(rva 0x%X)\n", (unsigned)(g_pending[i].fn - (uint32_t)(uintptr_t)g_roomModule));
		g_depth = 1;
		roomCall((const void *)(uintptr_t)g_pending[i].fn, nullptr, 2, g_pending[i].arg, 0);
		g_depth = 0;
	}
	g_pending.clear();
}

// The room function of a menu: (message {+0 tree, +0xC noun, +0xE verb, +0x10 cond}, phase). Phase 1 asks whether a choice is offered, phase 2
// says it has been picked; the latter returning 0 means the function has done everything itself.
static uint32_t menuCall(const Menu &m, const char *key, int phase) {
	const uint32_t fn = m.page ? *(const uint32_t *)((const uint8_t *)(uintptr_t)m.page + 0x54) : m.callback;
	if (!fn || !isRoomCode(fn))
		return 1;
	unsigned noun = 0, verb = 0, cond = 0;
	sscanf(key, "%u.%u.%u", &noun, &verb, &cond);
	static uint8_t msg[0x100];
	memset(msg, 0, sizeof(msg));
	*(uint32_t *)msg = m.tree;
	*(uint16_t *)(msg + 0xC) = (uint16_t)noun;
	*(uint16_t *)(msg + 0xE) = (uint16_t)verb;
	*(uint16_t *)(msg + 0x10) = (uint16_t)cond;
	g_depth = 1;
	const uint32_t r = roomCall((const void *)(uintptr_t)fn, nullptr, 3, (uint32_t)(uintptr_t)msg, (uint32_t)phase, 0);
	g_depth = 0;
	return r;
}

static void printMenu() {
	if (!g_menus.empty()) {
		const Menu &m = g_menus.back();
		fprintf(g_log, "== Menu %u %u %u %u, %u opened\n", g_treeIds[m.tree], m.noun, m.verb, m.cond, (unsigned)g_menus.size());
	}
}

// QFG5_PROBE=<triples file> QFG5_PROBE_CB=<rva>: call a room's message-line callback (mode 1) for each "tree noun verb cond" line under several
// game flag presets and print the result and the changed game bytes. Used to decode the market's topic filter (0x10008090).
static int gMode = 1;
static void probeCallback(HMODULE h, const char *file, uint32_t rva) {
	typedef int(__cdecl * CbFn)(void *, int, int);
	CbFn cb = (CbFn)((uint8_t *)h + rva);
	if (getenv("QFG5_HERO_CLASS"))
		gHeroClass = (uint32_t)strtoul(getenv("QFG5_HERO_CLASS"), 0, 0);
	if (getenv("QFG5_HERO_OTHER"))
		gHeroOther = (uint32_t)strtoul(getenv("QFG5_HERO_OTHER"), 0, 0);
	if (getenv("QFG5_HERO_STAT13"))
		gHeroStat13 = (uint32_t)strtoul(getenv("QFG5_HERO_STAT13"), 0, 0);
	if (getenv("QFG5_PROBE_MODE"))
		gMode = atoi(getenv("QFG5_PROBE_MODE"));
	uint8_t *base = (uint8_t *)h;
	void *trees[6];
	for (int i = 0; i < 6; i++)
		trees[i] = calloc(1, 0x80);
	uint8_t *ctx = (uint8_t *)calloc(1, 0x1000);
	*(void **)(base + 0x17970) = g_game;
	*(void **)(base + 0x17a4c) = ctx;
	*(void **)(base + 0x17a50) = trees[2];   // 202
	*(void **)(base + 0x17a54) = trees[1];   // 201
	*(void **)(base + 0x17a58) = trees[4];
	*(void **)(base + 0x17a5c) = trees[3];   // 203
	*(void **)(base + 0x17978) = trees[0];   // 200
	uint8_t *player = (uint8_t *) * (void **)((uint8_t *) * (void **)(g_game + 0x54) + 0x144);
	*(void **)(base + 0x1797c) = player;
	// (these are the module's own globals, at its preferred base 0x10000000: RVA = VA - 0x10000000)
	FILE *f = fopen(file, "r");
	if (!f)
		return;
	char line[256];
	const int kFlagLo = 0x90, kFlagHi = 0x110;
	while (fgets(line, sizeof line, f)) {
		int tree, noun, verb, cond;
		if (sscanf(line, "%d %d %d %d", &tree, &noun, &verb, &cond) != 4)
			continue;
		void *t = tree == 200 ? trees[0] : tree == 201 ? trees[1] : tree == 202 ? trees[2] : tree == 203 ? trees[3] : trees[4];
		uint8_t msg[0x40];
		memset(msg, 0, sizeof msg);
		*(void **)msg = t;
		*(uint16_t *)(msg + 0xC) = (uint16_t)noun;
		*(uint16_t *)(msg + 0xE) = (uint16_t)verb;
		*(uint16_t *)(msg + 0x10) = (uint16_t)cond;
		int rets[2] = {0, 0};
		printf("%d/%d/%d/%d", tree, noun, verb, cond);
		for (int preset = 0; preset < 2; preset++) {
			memset(g_game + kFlagLo, preset ? 0xFF : 0, kFlagHi - kFlagLo);
			memset(ctx, preset ? 0xFF : 0, 0x200);
			uint8_t before[0x80];
			memcpy(before, g_game + kFlagLo, kFlagHi - kFlagLo);
			int r = cb(msg, gMode, 0);
			rets[preset] = r;
			printf("  [%d] ret=%d", preset, r);
			for (int i = 0; i < kFlagHi - kFlagLo; i++)
				if (g_game[kFlagLo + i] != before[i])
					printf(" +%X:%02X->%02X", kFlagLo + i, before[i], g_game[kFlagLo + i]);
		}
		if (rets[0] != rets[1]) {   // which single bit decides?
			for (int pre = 0; pre < 2; pre++) {
				for (int bit = 0; bit < (kFlagHi - kFlagLo) * 8; bit++) {
					memset(g_game + kFlagLo, pre ? 0xFF : 0, kFlagHi - kFlagLo);
					memset(ctx, pre ? 0xFF : 0, 0x200);
					g_game[kFlagLo + bit / 8] ^= (uint8_t)(1 << (bit % 8));
					if (cb(msg, gMode, 0) != rets[pre])
						printf(" {%s game+0x%X bit %d}", pre ? "clear" : "set", kFlagLo + bit / 8, bit % 8);
				}
				for (int bit = 0; bit < 0x200 * 8; bit++) {   // room context
					memset(g_game + kFlagLo, pre ? 0xFF : 0, kFlagHi - kFlagLo);
					memset(ctx, pre ? 0xFF : 0, 0x200);
					ctx[bit / 8] ^= (uint8_t)(1 << (bit % 8));
					if (cb(msg, gMode, 0) != rets[pre])
						printf(" {%s ctx+0x%X bit %d}", pre ? "clear" : "set", bit / 8, bit % 8);
				}
			}
		}
		printf("\n");
	}
	fclose(f);
}

int main(int argc, char **argv) {
	if (argc < 2) {
		fprintf(stderr, "usage: roomtrace <RoomNNN.dll> [steps]\n");
		return 1;
	}
	int steps = argc > 2 ? atoi(argv[2]) : 1;
	g_log = stdout;
	setvbuf(stdout, nullptr, _IONBF, 0);
	AddVectoredExceptionHandler(1, crashHandler);

	// Fake QGGame: 0x6A8 bytes, vtable of stubs, sub-objects in the cached-singleton fields.
	g_game = (uint8_t *)mkObj(CLS_GAME, "QGGame");
	*(void **)(g_game + 0x54) = mkObj(CLS_APP, "g_app");
	*(void **)((uint8_t *) * (void **)(g_game + 0x54) + 0xBC) = mkObj(CLS_QGROOM, "current QGRoom");
	*(void **)(g_game + 0x5C) = mkObj(CLS_TALK, "g_talkMgr");
	*(void **)(g_game + 0x60) = mkObj(CLS_INV, "g_inventory");
	*(void **)(g_game + 0x80) = mkObj(CLS_HERO, "QGHeroChar");
	// g_app+0x144: QGPlayer (rooms keep &player->secondary (+0x10) in a global)
	*(void **)((uint8_t *) * (void **)(g_game + 0x54) + 0x144) = mkObj(CLS_PLAYER, "QGPlayer", CLS_PSUB);
	{
		uint8_t *pl = (uint8_t *) * (void **)((uint8_t *) * (void **)(g_game + 0x54) + 0x144);
		*(void **)(pl + 0x588) = *(void **)(g_game + 0x80);      // hero character
		*(void **)(pl + 0x280) = calloc(1, 0x1000);              // read as a plain struct (+0x1C written 0)
	}
	// every other cached singleton: a zeroed block with a vtable of "unknown slot" stubs
	for (int off = 0x64; off <= 0x88; off += 4) {
		if (*(void **)(g_game + off))
			continue;
		uint8_t *g = (uint8_t *)calloc(1, 0x2000);
		void **gvt = (void **)calloc(260, sizeof(void *));
		for (int i = 0; i < 260; i++)
			gvt[i] = (void *)sUnknown;
		*(void ***)g = gvt;
		*(void **)(g_game + off) = g;
	}
	*(void **)(g_game + 0x88) = mkObj(CLS_SYS, "g_sys_566540");
	*(void **)(g_game + 0x70) = mkObj(CLS_RESMGR, "g_resMgr");
	*(void **)(g_game + 0x6C) = mkObj(CLS_PARTICLES, "g_sys_5687A0");
	*(void **)(g_game + 0x84) = mkObj(CLS_NAVMGR, "g_navMgr");
	// g_app+0x58: config object read directly (+0xD0 = difficulty percent)
	uint8_t *config = (uint8_t *)calloc(1, 0x400);
	*(uint32_t *)(config + 0xD0) = 50;
	*(void **)(g_game + 0x58) = config;
	// time of day in seconds (noon; QFG5_HOUR overrides): stalls are only set up in daylight (Room200: 06:30 to 18:00)
	*(double *)(g_game + 0xF8) = (getenv("QFG5_HOUR") ? atof(getenv("QFG5_HOUR")) : 12.0) * 3600.0;
	{
		// the room number, from the DLL's name (the path has digits of its own)
		const char *name = argv[1];
		for (const char *s = argv[1]; *s; s++)
			if (*s == '/' || *s == '\\')
				name = s + 1;
		*(uint32_t *)(g_game + 0x690) = (uint32_t)atoi(strpbrk(name, "0123456789") ? strpbrk(name, "0123456789") : "0");
		if (getenv("QFG5_ROOM"))   // one of the other rooms the DLL serves
			*(uint32_t *)(g_game + 0x690) = (uint32_t)atoi(getenv("QFG5_ROOM"));
	}
	{
		// the room object holds the number too (some rooms index the game object with it)
		uint8_t *room = (uint8_t *) * (void **)((uint8_t *) * (void **)(g_game + 0x54) + 0xBC);
		*(uint32_t *)(room + 8) = *(uint32_t *)(g_game + 0x690);
	}

	HMODULE h = LoadLibraryA(argv[1]);
	if (!h) {
		fprintf(stderr, "LoadLibrary(%s) failed: %lu\n", argv[1], GetLastError());
		return 1;
	}
	g_roomModule = h;
	typedef void *(__cdecl * CtorFn)(void *);
	CtorFn ctor = (CtorFn)GetProcAddress(h, "Constructor");
	if (!ctor) {
		fprintf(stderr, "no Constructor export\n");
		return 1;
	}
	fprintf(g_log, "== Constructor(game=%p)\n", (void *)g_game);
	static NativeHost nativeHost;
	static X86 cpu(&nativeHost);
	uint8_t emuStack[256 * 1024];   // on this thread's stack, so that the mock's faults are still delivered
	static uint32_t threadBlock[16] = {0xFFFFFFFF};   // fs:0, the end of the exception chain
	if (getenv("QFG5_EMU")) {
		const uint8_t *image = (const uint8_t *)h;
		const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *)(image + ((const IMAGE_DOS_HEADER *)image)->e_lfanew);
		const IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
		for (int i = 0; i < nt->FileHeader.NumberOfSections; i++)
			if (sec[i].Characteristics & IMAGE_SCN_CNT_CODE) {
				cpu.codeLo = (uint32_t)(uintptr_t)image + sec[i].VirtualAddress;
				cpu.codeHi = cpu.codeLo + sec[i].Misc.VirtualSize;
				break;
			}
		cpu.reg[X86::kEsp] = (uint32_t)(uintptr_t)(emuStack + sizeof(emuStack) - 4096);
		cpu.fsBase = (uint32_t)(uintptr_t)threadBlock;
		g_emu = &cpu;
	}
	void **room = (void **)(uintptr_t)roomCall((const void *)ctor, nullptr, 1, (uint32_t)(uintptr_t)g_game);
	fprintf(g_log, "== room object %p, vtable %p\n", (void *)room, room ? (void *)room[0] : nullptr);
	if (!room)
		return 1;
	void **vt = (void **)room[0];
	if (getenv("QFG5_PROBE")) {
		probeCallback(h, getenv("QFG5_PROBE"), (uint32_t)strtoul(getenv("QFG5_PROBE_CB"), 0, 16));
		fflush(stdout);
		ExitProcess(0);
	}
	if (steps >= 1) {
		fprintf(g_log, "== Init()\n");
		g_depth = 1;
		g_canRecover = getenv("QFG5_CLICK") != nullptr || getenv("QFG5_TRIGGER") != nullptr || getenv("QFG5_CHARCLICK") != nullptr;   // a probe continues after a partial Init
		g_safeSeh = __readfsdword(0);
		static Watchdog wd;
		if (g_canRecover) {
			DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &wd.thread, 0, FALSE, DUPLICATE_SAME_ACCESS);
			wd.ms = 2000;
			CreateThread(nullptr, 0, watchdog, &wd, 0, nullptr);
		}
		if (!setjmp(g_recover)) {
			// Init(restoring): the engine passes 0 on entering a room, 1 after loading a saved game
			roomCall(vt[2], room, 1, getenv("QFG5_RESTORING") ? 1 : 0);
			fprintf(g_log, "== Init done\n");
		} else {
			fprintf(g_log, "== Init stopped early\n");
		}
		g_canRecover = 0;
		g_depth = 0;
	}
	// QFG5_CLICK="noun,verb,type": after Init() call the room object's OnEvent (vtbl +0x20) with a click message {+0 context tree, +0xC noun,
	// +0xE verb, +0x14 type} (types: 9 look, 13 act, 14 item on scenery, see docs/formats.md) and log what the room does
	if (const char *c = getenv("QFG5_CLICK")) {
		int noun, verb, type;
		if (sscanf(c, "%d,%d,%d", &noun, &verb, &type) == 3) {
			static uint8_t msg[0x100];
			*(uint32_t *)msg = g_contextTree;
			*(uint16_t *)(msg + 0xC) = (uint16_t)noun;
			*(uint16_t *)(msg + 0xE) = (uint16_t)verb;
			*(uint32_t *)(msg + 0x14) = (uint32_t)type;
			fprintf(g_log, "== Click(noun %d, verb %d, type %d, handler rva 0x%X)\n", noun, verb, type, (unsigned)((uint8_t *)vt[8] - (uint8_t *)h));
			g_depth = 1;
			uint32_t r = roomCall(vt[8], room, 2, (uint32_t)type, (uint32_t)(uintptr_t)msg);
			g_depth = 0;
			fprintf(g_log, "== Click returned %u\n", r & 0xFF);
		}
	}
	// QFG5_CHARCLICK="index,event": after Init() click the index'th character the room created (event 9 look, 13 talk), as QGClick_Dispatch does:
	// its callback is asked first with event - 8 and, unless it takes the click there, called again with the event. A callback returning 0
	// takes the click; otherwise the engine speaks the line (tree, noun, verb) of the character.
	if (const char *c = getenv("QFG5_CHARCLICK")) {
		unsigned index, type;
		if (sscanf(c, "%u,%u", &index, &type) == 2 && index < g_characters.size()) {
			const Character &ch = g_characters[index];
			static uint8_t msg[0x100];
			*(uint32_t *)msg = ch.tree;
			*(uint16_t *)(msg + 0xC) = (uint16_t)ch.noun;
			*(uint16_t *)(msg + 0xE) = (uint16_t)(type == 9 ? 1 : 4);
			*(uint32_t *)(msg + 0x14) = type;
			fprintf(g_log, "== CharClick(model %u, tree %u, noun %u, event %u, callback rva 0x%X)\n", ch.model, g_treeIds[ch.tree], ch.noun,
			        type, ch.callback ? (unsigned)(ch.callback - (uint32_t)(uintptr_t)g_roomModule) : 0);
			uint32_t r = 1;
			if (ch.callback) {
				g_depth = 1;
				r = roomCall((const void *)(uintptr_t)ch.callback, nullptr, 3, (uint32_t)(uintptr_t)(ch.obj + 0x10), type - 8, (uint32_t)(uintptr_t)msg);
				if (r) {
					fprintf(g_log, "== CharClick delivered\n");
					r = roomCall((const void *)(uintptr_t)ch.callback, nullptr, 3, (uint32_t)(uintptr_t)(ch.obj + 0x10), type, (uint32_t)(uintptr_t)msg);
				}
				g_depth = 0;
			}
			fprintf(g_log, "== CharClick returned %u\n", r ? 1 : 0);
			runPending();
			printMenu();
			// QFG5_PICK="noun.verb.cond ...": pick these choices of the latest menu, one after another; QFG5_ASK="noun.verb.cond ...": then ask which
			// of these are offered
			char key[32];
			int used;
			for (const char *p = getenv("QFG5_PICK"); p && !g_menus.empty() && sscanf(p, "%31s%n", key, &used) == 1; p += used) {
				fprintf(g_log, "== Pick %s\n", key);
				const uint32_t taken = menuCall(g_menus.back(), key, 2);
				fprintf(g_log, "== Pick returned %u\n", taken ? 1 : 0);
				runPending();
				printMenu();
			}
			for (const char *p = getenv("QFG5_ASK"); p && !g_menus.empty() && sscanf(p, "%31s%n", key, &used) == 1; p += used)
				fprintf(g_log, "== Ask %s %u\n", key, menuCall(g_menus.back(), key, 1) ? 1 : 0);
		}
	}
	// QFG5_TRIGGER="id": after Init() call the room object's trigger hook (vtbl +0x24) as the engine does when the hero crosses a type 2 trigger
	// polygon: (hero's +0x10 subobject, id).  Every handler compares the first argument with a global plus 0x10, found by scanning its code.
	if (const char *c = getenv("QFG5_TRIGGER")) {
		const uint8_t *code = (const uint8_t *)vt[9];
		uint32_t hero = 0;
		for (int i = 0; i < 64; i++) {
			const uint8_t *g = nullptr;
			if (code[i] == 0xA1)   // mov eax, ds:imm32
				g = code + i + 1;
			else if (code[i] == 0x8B && (code[i + 1] & 0xC7) == 0x05)   // mov reg, ds:imm32
				g = code + i + 2;
			if (g) {
				const uint32_t v = **(const uint32_t *const *)g;
				hero = v ? v + 0x10 : 0;
				break;
			}
		}
		const int id = atoi(c);
		fprintf(g_log, "== Trigger(%d, handler rva 0x%X, hero %08X)\n", id, (unsigned)(code - (const uint8_t *)h), hero);
		g_depth = 1;
		roomCall(vt[9], room, 2, hero, (uint32_t)id);
		g_depth = 0;
		fprintf(g_log, "== Trigger returned\n");
	}
	if (steps >= 2) {
		fprintf(g_log, "== Cleanup()\n");
		roomCall(vt[3], room, 0);
		fprintf(g_log, "== Cleanup done\n");
	}
	fflush(g_log);
	ExitProcess(0);   // skip CRT/DLL teardown (the room DLL's atexit code would call into the mock engine)
	return 0;
}
