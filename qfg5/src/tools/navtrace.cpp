/* navtrace (32-bit Windows): maps the ORIGINAL QfG5.exe into this process at its preferred base (0x400000), builds a real nav manager object (ctor sub_485A50 + RGD load sub_485B70, RGD data read from CDN.SPK,
 * all regions enabled unless NOENABLE=1) and calls the original PathTo (sub_487FB0). Hooks log the route builder's raw leg list (TRACE_ROUTE=1) and every StraightPathTo test (TRACE_STRAIGHT=1).
 *   navtrace <QfG5.exe> <CDN.SPK> <rgdId> reg <regionA> <regionB>     query between two region ids (points = interior points of the regions)
 *   navtrace <QfG5.exe> <CDN.SPK> <rgdId> hubs                         every ordered pair of hub regions
 *   navtrace <QfG5.exe> <CDN.SPK> <rgdId> regs <N>                     N random region pairs (may crash on unreachable pairs)
 * Env: P0,P1,P2 (the three double args), F0,F1 (flags), CFGD0 (g_config+0xD0). Retry if it says "cannot reserve 0x400000" (address-space race). Build (32-bit mingw):
 *   /c/mingw32/bin/g++ -O1 -static -Wl,--image-base=0x20000000 -o build/navtrace.exe src/tools/navtrace.cpp src/spk.cpp src/rgd.cpp */
#include "../rgd.h"
#include "../spk.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

#define IMG_BASE 0x400000u
#define TH(...) __attribute__((thiscall))

static void *myNew(size_t n) {
	char *p = (char *)calloc(n + 0x20, 1);
	return p ? p + 0x20 : 0;
}
static void myDelete(void *p) {
	if (p)
		free((char *)p - 0x20);
}

static void patchJmp(uint32_t from, void *to) {
	uint8_t *p = (uint8_t *)(uintptr_t)from;
	DWORD old;
	VirtualProtect(p, 8, PAGE_EXECUTE_READWRITE, &old);
	p[0] = 0xE9;
	*(int32_t *)(p + 1) = (int32_t)((uintptr_t)to - (from + 5));
}

static bool mapExe(const char *path) {
	FILE *f = fopen(path, "rb");
	if (!f)
		return false;
	fseek(f, 0, SEEK_END);
	long sz = ftell(f);
	fseek(f, 0, SEEK_SET);
	std::vector<uint8_t> d(sz);
	if (fread(&d[0], 1, sz, f) != (size_t)sz) {
		fclose(f);
		return false;
	}
	fclose(f);
	IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)&d[0];
	IMAGE_NT_HEADERS32 *nt = (IMAGE_NT_HEADERS32 *)&d[dos->e_lfanew];
	if (nt->OptionalHeader.ImageBase != IMG_BASE)
		return false;
	uint8_t *base = (uint8_t *)VirtualAlloc((void *)IMG_BASE, nt->OptionalHeader.SizeOfImage, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
	if (base != (uint8_t *)IMG_BASE) {
		fprintf(stderr, "cannot reserve 0x400000 (err %lu)\n", GetLastError());
		MEMORY_BASIC_INFORMATION mbi;
		VirtualQuery((void *)IMG_BASE, &mbi, sizeof(mbi));
		fprintf(stderr, "  region base %p size %lx state %lx alloc %p\n", mbi.BaseAddress, (unsigned long)mbi.RegionSize, mbi.State, mbi.AllocationBase);
		return false;
	}
	memcpy(base, &d[0], nt->OptionalHeader.SizeOfHeaders);
	IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
	for (int i = 0; i < nt->FileHeader.NumberOfSections; i++)
		memcpy(base + s[i].VirtualAddress, &d[s[i].PointerToRawData], s[i].SizeOfRawData < s[i].Misc.VirtualSize ? s[i].SizeOfRawData : s[i].Misc.VirtualSize);
	fprintf(stderr, "sections copied\n");
	/* imports */
	IMAGE_DATA_DIRECTORY imp = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
	if (imp.VirtualAddress) {
		IMAGE_IMPORT_DESCRIPTOR *id = (IMAGE_IMPORT_DESCRIPTOR *)(base + imp.VirtualAddress);
		for (; id->Name; id++) {
			fprintf(stderr, "import %s\n", (char *)(base + id->Name));
			const char *dn = (char *)(base + id->Name);
			HMODULE m = (!_stricmp(dn, "KERNEL32.dll") || !_stricmp(dn, "USER32.dll")) ? LoadLibraryA(dn) : 0;   /* DPLAYX/DDRAW/... not needed (and DPLAYX hangs on load) */
			uint32_t *thunk = (uint32_t *)(base + (id->OriginalFirstThunk ? id->OriginalFirstThunk : id->FirstThunk)), *iat = (uint32_t *)(base + id->FirstThunk);
			for (; *thunk; thunk++, iat++) {
				FARPROC p = 0;
				if (m)
					p = (*thunk & 0x80000000u) ? GetProcAddress(m, (LPCSTR)(uintptr_t)(*thunk & 0xFFFF)) : GetProcAddress(m, (char *)(base + *thunk + 2));
				*iat = (uint32_t)(uintptr_t)p;
			}
		}
	}
	patchJmp(0x481C00, (void *)myNew);       /* operator_new */
	patchJmp(0x481C20, (void *)myDelete);    /* operator_delete */
	return true;
}

/* fake QGTalkMgr: g_talkMgr (0x567394) -> object whose vtable slot +0x1C receives the message (a QG string object; we only report that it was called) */
static void __attribute__((thiscall)) talkMsg(void *self, void *str) {
	(void)self;
	(void)str;
	fprintf(stderr, "  [engine message] %s", IsBadReadPtr(str, 1) ? "?" : (const char *)str);
}
static void *g_fakeVtbl[64];
static void *g_fakeObj[4];

typedef void *(__attribute__((thiscall)) *CtorFn)(void *);
typedef char (__attribute__((thiscall)) *LoadFn)(void *, void *);
typedef char (__attribute__((thiscall)) *PathFn)(void *nav, const double *startPos, int startRegion, double c, double b, double a, int flag20, int flag24,
        const double *endPos, int endRegion, int *outCount, double **outPts, int **outRegions);

static LONG WINAPI crashH(EXCEPTION_POINTERS *e) {
	CONTEXT *c = e->ContextRecord;
	fprintf(stderr, "CRASH code %lx at eip=%08lx addr=%p  eax=%08lx ecx=%08lx edx=%08lx esi=%08lx edi=%08lx ebx=%08lx ebp=%08lx esp=%08lx\n", e->ExceptionRecord->ExceptionCode, c->Eip,
	        e->ExceptionRecord->NumberParameters > 1 ? (void *)e->ExceptionRecord->ExceptionInformation[1] : 0, c->Eax, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebx, c->Ebp, c->Esp);
	return EXCEPTION_EXECUTE_HANDLER;
}

typedef char (__attribute__((thiscall)) *StraightFn)(void *, double *, int *, double, double, double, int, int, double *, int *, double *, int);
static StraightFn g_origStraight;
static char __attribute__((thiscall)) straightHook(void *self, double *sp, int *sr, double a, double b, double c, int f1, int f2, double *ep, int *er, double *out, int z) {
	char r = g_origStraight(self, sp, sr, a, b, c, f1, f2, ep, er, out, z);
	if (getenv("TRACE_STRAIGHT"))
		fprintf(stderr, "  [from %p] straight (%.2f,%.2f,%.2f) r%d -> (%.2f,%.2f,%.2f) r%d : %d [%g %g %g f%d f%d]\n", __builtin_return_address(0), sp[0], sp[1], sp[2], *sr, ep[0], ep[1], ep[2], *er, r, a, b, c, f1, f2);
	return r;
}

static bool inPoly(const RgdRegion &R, double x, double y) {
	size_t n = R.poly.size() / 2;
	bool in = false;
	for (size_t i = 0, j = n - 1; i < n; j = i++) {
		double xi = R.poly[2 * i], yi = R.poly[2 * i + 1], xj = R.poly[2 * j], yj = R.poly[2 * j + 1];
		if (((yi > y) != (yj > y)) && (x < (xj - xi) * (y - yi) / (yj - yi) + xi))
			in = !in;
	}
	return in;
}
/* a point inside the polygon: the centroid if it is inside, else the centroid of the first ear triangle that is */
static void interiorPoint(const RgdRegion &R, double &ox, double &oy) {
	size_t n = R.poly.size() / 2;
	double cx = 0, cy = 0;
	for (size_t i = 0; i < n; i++) {
		cx += R.poly[2 * i];
		cy += R.poly[2 * i + 1];
	}
	cx /= n;
	cy /= n;
	if (inPoly(R, cx, cy)) {
		ox = cx;
		oy = cy;
		return;
	}
	for (size_t i = 0; i < n; i++) {
		size_t a = (i + n - 1) % n, b = (i + 1) % n;
		double tx = (R.poly[2 * a] + R.poly[2 * i] + R.poly[2 * b]) / 3, ty = (R.poly[2 * a + 1] + R.poly[2 * i + 1] + R.poly[2 * b + 1]) / 3;
		if (inPoly(R, tx, ty)) {
			ox = tx;
			oy = ty;
			return;
		}
	}
	ox = cx;
	oy = cy;
}

typedef char (__attribute__((thiscall)) *RouteFn)(void *, double *, int, int, int, int, int, int, int, int, double *, int);
static RouteFn g_origRoute;
static void dumpLegs(void *nav, const char *tag) {
	uint8_t *n = (uint8_t *)nav;
	int cnt = *(int *)(n + 0x1008);
	fprintf(stderr, "  %s legs=%d:", tag, cnt);
	for (int i = 0; i < cnt && i < 200; i++)
		fprintf(stderr, " r%d(%.2f,%.2f)", *(int *)(n + 0xCE8 + 4 * i), *(double *)(n + 0x68 + 16 * i), *(double *)(n + 0x70 + 16 * i));
	fprintf(stderr, "\n");
}
/* detour for sub_488500 (route builder): runs the original through a trampoline, then dumps the leg list it built */
static char __attribute__((thiscall)) routeHook(void *self, double *sp, int a1, int a2, int a3, int a4, int a5, int a6, int a7, int a8, double *ep, int a10) {
	char r = g_origRoute(self, sp, a1, a2, a3, a4, a5, a6, a7, a8, ep, a10);
	if (getenv("TRACE_ROUTE")) {
		fprintf(stderr, "  route -> %d ", r);
		dumpLegs(self, "raw");
	}
	return r;
}
static void installRouteHook() {
	uint8_t *tramp = (uint8_t *)VirtualAlloc(0, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
	memcpy(tramp, (void *)0x488500, 6);
	tramp[6] = 0xE9;
	*(int32_t *)(tramp + 7) = (int32_t)(0x488506 - ((uintptr_t)tramp + 11));
	g_origRoute = (RouteFn)tramp;
	patchJmp(0x488500, (void *)routeHook);
	*(uint8_t *)0x488505 = 0x90;
}

typedef int (__attribute__((thiscall)) *WalkFn)(void *, int, int, int, int, int, int, int, int, int, int, int, int, int, int);
static WalkFn g_origWalk;
static int __attribute__((thiscall)) walkHook(void *self, int a0, int a1, int a2, int a3, int a4, int a5, int a6, int a7, int a8, int a9, int a10, int a11, int a12, int a13) {
	int r = g_origWalk(self, a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13);
	if (getenv("TRACE_WALK")) {
		double *sp = (double *)a0, *ep = (double *)a1;
		fprintf(stderr, "    walk (%.2f,%.2f,%.2f)->(%.2f,%.2f,%.2f) ret=%d  outRegion=%d\n", sp[0], sp[1], sp[2], ep[0], ep[1], ep[2], r, *(int *)a12);
	}
	return r;
}
static void installWalkHook() {
	uint8_t *tramp = (uint8_t *)VirtualAlloc(0, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
	memcpy(tramp, (void *)0x48A450, 6);
	tramp[6] = 0xE9;
	*(int32_t *)(tramp + 7) = (int32_t)(0x48A456 - ((uintptr_t)tramp + 11));
	g_origWalk = (WalkFn)tramp;
	patchJmp(0x48A450, (void *)walkHook);
	*(uint8_t *)0x48A455 = 0x90;
}

typedef int (__attribute__((thiscall)) *RayFn)(void *, double *, double *, uint8_t *, int *, int *, int, int);
static RayFn g_origRay;
static int __attribute__((thiscall)) rayHook(void *self, double *p0, double *p1, uint8_t *reg, int *x, int *y, int e0, int e1) {
	int r = g_origRay(self, p0, p1, reg, x, y, e0, e1);
	if (getenv("TRACE_WALK"))
		fprintf(stderr, "      ray (%.3f,%.3f)->(%.3f,%.3f) in region idx %d: ret=%d x=%d y=%d\n", p0[0], p0[1], p1[0], p1[1], (int)((reg - * (uint8_t **)((uint8_t *)self + 0x54)) / 72), r, *x, *y);
	return r;
}
static void installRayHook() {
	uint8_t *tramp = (uint8_t *)VirtualAlloc(0, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
	memcpy(tramp, (void *)0x487180, 6);
	tramp[6] = 0xE9;
	*(int32_t *)(tramp + 7) = (int32_t)(0x487186 - ((uintptr_t)tramp + 11));
	g_origRay = (RayFn)tramp;
	patchJmp(0x487180, (void *)rayHook);
	*(uint8_t *)0x487185 = 0x90;
}

int main(int argc, char **argv) {
	AddVectoredExceptionHandler(1, crashH);
	setvbuf(stderr, 0, _IONBF, 0);
	fprintf(stderr, "start\n");
	if (argc < 5) {
		fprintf(stderr, "usage: navtrace QfG5.exe CDN.SPK rgdId (entryA entryB | all) [enableAll] [maxPairs]\n");
		return 2;
	}
	if (!mapExe(argv[1]))
		return 1;
	for (int i = 0; i < 64; i++)
		g_fakeVtbl[i] = (void *)talkMsg;
	g_fakeObj[0] = g_fakeVtbl;
	*(void **)0x567394 = g_fakeObj;
	{
		static uint8_t cfg[0x100];    /* g_config: only +0xD0 (a 0..100 setting) is read by the planner */
		*(uint32_t *)(cfg + 0xD0) = getenv("CFGD0") ? atoi(getenv("CFGD0")) : 100;
		*(void **)0x5687A4 = cfg;
	}

	SpkArchive cd;
	char err[128];
	if (spkOpen(&cd, argv[2], err, sizeof(err))) {
		fprintf(stderr, "%s\n", err);
		return 1;
	}
	const SpkEntry *e = spkFindId(&cd, 6, atoi(argv[3]));
	if (!e) {
		fprintf(stderr, "no RGD\n");
		return 1;
	}
	uint8_t *raw = spkRead(&cd, e);
	RgdFile rgd;
	if (!rgdParse(raw, e->size, rgd)) {
		fprintf(stderr, "rgd parse failed\n");
		return 1;
	}
	int enableAll = getenv("NOENABLE") ? 0 : 1;
	if (enableAll)   /* set bit 0 of every region's flag word (+0x40 of the 72-byte records) inside the raw buffer the engine will point into */
		for (uint32_t i = 0; i < rgd.numRegions; i++)
			*(uint32_t *)(raw + rgd.hdr[3] + 72 * (size_t)i + 0x40) |= 1;

	fprintf(stderr, "exe mapped, rgd %u regions, enableAll=%d\n", rgd.numRegions, enableAll);
	void *nav = calloc(1, 0x1020 + 0x100);
	((CtorFn)0x485A50)(nav);
	fprintf(stderr, "ctor done\n");
	if (!((LoadFn)0x485B70)(nav, raw)) {
		fprintf(stderr, "engine refused the RGD\n");
		return 1;
	}
	fprintf(stderr, "loaded\n");
	installRouteHook();
	installWalkHook();
	installRayHook();
	g_origStraight = *(StraightFn *)0x50DF4C;
	*(StraightFn *)0x50DF4C = (StraightFn)straightHook;

	/* queries: "reg A B" region ids (positions = polygon centroids on the floor plane); "hubs" = every ordered pair of hub regions; "regs N" = N random region pairs */
	std::vector<std::pair<int, int> > q;
	if (!strcmp(argv[4], "reg") && argc > 6)
		q.push_back(std::make_pair(atoi(argv[5]), atoi(argv[6])));
	else if (!strcmp(argv[4], "hubs")) {
		for (size_t i = 0; i < rgd.special.size(); i++)
			for (size_t j = 0; j < rgd.special.size(); j++)
				if (i != j)
					q.push_back(std::make_pair((int)rgd.special[i], (int)rgd.special[j]));
	} else if (!strcmp(argv[4], "regs")) {
		srand(1);
		for (int i = 0; i < atoi(argv[5]); i++)
			q.push_back(std::make_pair(rand() % rgd.numRegions, rand() % rgd.numRegions));
	}
	PathFn path = (PathFn)0x487FB0;
	for (size_t k = 0; k < q.size(); k++) {
		int ra = q[k].first, rb = q[k].second;
		double sp[3], ep[3];
		for (int w = 0; w < 2; w++) {
			const RgdRegion &R = rgd.regions[w ? rb : ra];
			double cx, cy;
			interiorPoint(R, cx, cy);
			double *o = w ? ep : sp;
			o[0] = cx;
			o[1] = cy;
			o[2] = R.floorAt(cx, cy);
		}
		int count = 0;
		double *pts = 0;
		int *regs = 0;
		static double P0 = getenv("P0") ? atof(getenv("P0")) : 0.3, P1 = getenv("P1") ? atof(getenv("P1")) : 0.8, P2 = getenv("P2") ? atof(getenv("P2")) : 1.6;
		int F0 = getenv("F0") ? atoi(getenv("F0")) : 0, F1 = getenv("F1") ? atoi(getenv("F1")) : 0;
		char ok = path(nav, sp, ra, P0, P1, P2, F0, F1, ep, rb, &count, &pts, &regs);
		printf("%d %d S(%.2f,%.2f,%.2f) E(%.2f,%.2f,%.2f) %s legs %d:", ra, rb, sp[0], sp[1], sp[2], ep[0], ep[1], ep[2], ok ? "ok" : "FAIL", ok ? count : 0);
		if (ok) {
			for (int i = 0; i < count; i++)
				printf(" %d", regs ? regs[i] : -1);
			printf(" |");
			for (int i = 0; i < count; i++)
				printf(" (%.2f,%.2f)", pts[2 * i], pts[2 * i + 1]);
		}
		printf("\n");
		fflush(stdout);
	}
	return 0;
}
