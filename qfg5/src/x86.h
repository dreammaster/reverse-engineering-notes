/*
 * An interpreter for the 32-bit x86 code of the room DLLs (MSVC 6 output: integer, string and x87 instructions).
 *
 * The rooms are the game's scripts, compiled to machine code. Running them here keeps their logic - story flags, click handlers, menus -
 * without translating 65 DLLs by hand, and without needing an x86 host.
 *
 * Guest memory is reached through `base`: guest address a is the host byte base + a. A host that maps the guest image into its own arena sets
 * base to (arena - guest address of the arena); the trace host, itself a 32-bit x86 program, uses 0 and shares memory with the code it runs.
 */
#ifndef QFG5_X86_H
#define QFG5_X86_H

#include <stdint.h>
#include <string>

class X86 {
public:
	enum { kEax, kEcx, kEdx, kEbx, kEsp, kEbp, kEsi, kEdi };

	/// Where control goes when it leaves the code range: the engine, or a system function the DLL imports. The handler sees eip at the target
	/// with the return address on top of the stack; it must pop it (and the arguments of a callee-popped call) and set eip.
	struct Host {
		virtual ~Host() {
		}
		virtual bool external(X86 &cpu) = 0;
	};

	explicit X86(Host *host);

	uint32_t reg[8];
	uint32_t eip;
	uintptr_t base;
	uint32_t memLo, memSize;        ///< the guest addresses that exist; an access outside them is a fault. All of them unless set
	uint32_t codeLo, codeHi;        ///< the guest addresses that are interpreted
	uint32_t fsBase;                ///< guest address of 64 bytes for the thread block the exception frames are chained in; the host's to set

	/// Call a guest function and return its eax. The arguments are removed again, so this suits __cdecl and __thiscall (`thisPtr` goes to ecx)
	/// alike. Calls may nest: a handler run by external() can call back into the guest. On a fault it returns 0 and ok() is false.
	uint32_t call(uint32_t fn, const uint32_t *args, int numArgs, uint32_t thisPtr = 0);

	bool ok() const {
		return _error.empty();
	}
	const std::string &error() const {
		return _error;
	}
	void clearError() {
		_error.clear();
	}
	uint64_t maxSteps;              ///< per call(), so that a room waiting for something cannot hang the host

	uint32_t read32(uint32_t a) const;
	uint16_t read16(uint32_t a) const;
	uint8_t read8(uint32_t a) const;
	void write32(uint32_t a, uint32_t v);
	void write16(uint32_t a, uint16_t v);
	void write8(uint32_t a, uint8_t v);
	void push(uint32_t v);
	uint32_t pop();

	/// For a function of the host that returns a double: leaves `v` where the caller expects it.
	void returnDouble(double v) {
		fpush(v);
	}

private:
	struct Operand {
		bool isReg;
		int reg;          ///< the register operand, when isReg
		uint32_t addr;    ///< else the guest address
		int ext;          ///< the reg field of the ModRM byte
	};

	Host *_host;
	mutable std::string _error;   // a bad read is a fault too
	bool _cf, _pf, _zf, _sf, _of, _df;
	double _st[8];
	int _top;
	uint16_t _status, _control;
	bool _fsOverride;

	void step();
	void stepTwoByte(int size);
	void stepFpu(uint8_t op);
	void fault(const char *what, uint32_t at) const;

	uint8_t fetch8();
	uint16_t fetch16();
	uint32_t fetch32();
	uint32_t fetchImm(int size);
	Operand modrm();

	bool valid(uint32_t a, int size) const;
	uint32_t load(uint32_t a, int size) const;
	void store(uint32_t a, int size, uint32_t v);
	uint32_t getReg(int r, int size) const;
	void setReg(int r, int size, uint32_t v);
	uint32_t get(const Operand &o, int size) const;
	void set(const Operand &o, int size, uint32_t v);

	uint32_t alu(int op, uint32_t a, uint32_t b, int size);
	uint32_t shift(int op, uint32_t a, unsigned count, int size);
	uint32_t incDec(uint32_t a, int delta, int size);
	void setResultFlags(uint32_t r, int size);
	bool condition(int cc) const;
	uint32_t flags() const;
	void setFlags(uint32_t f);
	void stringOp(uint8_t op, int size, int repeat);
	void group3(int size);

	double &st(int i) {
		return _st[(_top + i) & 7];
	}
	void emptyFpu();
	void fpush(double v);
	double fpop();
	void fcompare(double a, double b);
	double farith(int op, double a, double b) const;
	double fround(double v) const;
	double loadFloat(uint32_t a, int size) const;
	void storeFloat(uint32_t a, int size, double v);
};

#endif
