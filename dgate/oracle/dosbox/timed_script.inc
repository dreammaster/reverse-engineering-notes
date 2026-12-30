/* ---- timed script ----------------------------------------------------------
   DOSBOX_TSCRIPT=<file>: input, screenshots and memory access driven by the emulated time, whatever way the program reads its keys and mouse.
   One command per line, '#' starts a comment:

     <ms> <command>      at this time (emulated milliseconds since DOSBox started)
     +<ms> <command>     this long after the command before it

     key NAME|c ...      keys into the BIOS buffer: names as in script_special() without braces (ENTER, ESC, F1, UP ...) or single characters
     type TEXT           the rest of the line as keys
     move X Y            mouse to this pixel of a 640x480 screen
     down / up           left button;  rdown / rup: right button;  click: down, and up 100 ms later
     shot FILE           screen as "DGSHOT1\n<w> <h>\n", 768 palette bytes (6 bit), w*h pixels (8 bit modes only)
     dump FILE [HEXADDR HEXSIZE]   physical memory
     poke HEXADDR HEXBYTES
     waitmem HEXADDR HEXBYTES [LIMIT]   until memory has these bytes, at most LIMIT ms (default 60000; quits with an error after that)
     waitnot HEXADDR HEXBYTES [LIMIT]   until it has not
     exit

   Files are relative to DOSBOX_TSDIR. DOSBOX_TSLOG=<file>: what was done when. DOSBOX_FAST=1: emulated time runs as fast as it can. */
#include "vga.h"
#include "timer.h"
#include "mem.h"
extern bool ticksLocked;

struct ts_line { double at; bool rel; std::string cmd, rest; };
static std::vector<ts_line> ts_lines;
static size_t ts_pos = 0;
static double ts_now = 0, ts_prev = 0, ts_up = -1;
static double ts_again = -1;                 // when the mouse moves once more, and where it is
static float ts_x = 0, ts_y = 0;
static double ts_waitstart = -1;
static bool ts_fast = false;

static void ts_log(const char *s) {
	const char *fn = getenv("DOSBOX_TSLOG");
	FILE *f = fn ? fopen(fn, "a") : 0;
	if (f) { fprintf(f, "%.0f %s\n", ts_now, s); fclose(f); }
}
static std::string ts_path(const std::string &n) {
	const char *d = getenv("DOSBOX_TSDIR");
	return d ? std::string(d) + "/" + n : n;
}
static void ts_shot(const std::string &name) {
	Bitu w = vga.draw.width, h = vga.draw.height, pitch = vga.config.scan_len * 8, start = vga.config.display_start * 4;
	const Bit8u *mem = vga.mem.linear;
	char b[160];
	if (vga.mode == M_VGA) { mem = vga.fastmem; pitch = vga.config.scan_len * 8; start = vga.config.display_start * 4; w = 320; h = 200; }
	else if (vga.mode != M_LIN8) { sprintf(b, "shot: mode %d is not an 8 bit one, %s not written", (int)vga.mode, name.c_str()); ts_log(b); return; }
	FILE *f = fopen(ts_path(name).c_str(), "wb");
	if (!f) { ts_log("shot: cannot write"); return; }
	fprintf(f, "DGSHOT1\n%d %d\n", (int)w, (int)h);
	for (int i = 0; i < 256; i++) { fputc(vga.dac.rgb[i].red, f); fputc(vga.dac.rgb[i].green, f); fputc(vga.dac.rgb[i].blue, f); }
	for (Bitu y = 0; y < h; y++) fwrite(mem + start + y * pitch, 1, w, f);
	fclose(f);
	sprintf(b, "shot %s %dx%d", name.c_str(), (int)w, (int)h); ts_log(b);
}
static bool ts_same(const char *rest, double *limit) {
	unsigned addr = 0; char hex[256] = ""; double l = 60000;
	sscanf(rest, "%x %255s %lf", &addr, hex, &l); *limit = l;
	for (size_t i = 0; hex[i] && hex[i + 1]; i += 2) { unsigned v = 0; sscanf(hex + i, "%2x", &v); if (phys_readb(addr + (unsigned)(i / 2)) != v) return false; }
	return true;
}
/* returns false if the command has to wait */
static bool ts_do(const ts_line &l) {
	const std::string &c = l.cmd, &r = l.rest;
	if (c == "key" || c == "type") {
		size_t i = 0;
		if (c == "type") { for (; i < r.size(); i++) BIOS_AddKeyToBuffer((Bit16u)(script_scan_of_ascii(r[i]) | (unsigned char)r[i])); }
		else while (i < r.size()) {
			size_t e = r.find(' ', i); if (e == std::string::npos) e = r.size();
			std::string w = r.substr(i, e - i); i = e + 1; Bit16u k;
			if (w.empty()) continue;
			if (w.size() == 1) k = (Bit16u)(script_scan_of_ascii(w[0]) | (unsigned char)w[0]);
			else if (!script_special(w, k)) { ts_log(("unknown key " + w).c_str()); continue; }
			BIOS_AddKeyToBuffer(k);
		}
	} else if (c == "move") {
		// programs that ask for the movement (int 33h, 0Bh) must see some, and once more: they may have asked for the position before
		float x = 0, y = 0;
		sscanf(r.c_str(), "%f %f", &x, &y);
		Mouse_CursorMoved(x - ts_x, y - ts_y, (x + 0.25f) / 639.0f, (y + 0.25f) / 479.0f, false);
		ts_x = x;
		ts_y = y;
		ts_again = ts_now + 20;
	}
	else if (c == "down") Mouse_ButtonPressed(0);
	else if (c == "up") Mouse_ButtonReleased(0);
	else if (c == "rdown") Mouse_ButtonPressed(1);
	else if (c == "rup") Mouse_ButtonReleased(1);
	else if (c == "click") { Mouse_ButtonPressed(0); ts_up = ts_now + 100; }
	else if (c == "shot") { ts_shot(r); return true; }
	else if (c == "dump") {
		char fn[256] = ""; unsigned a = 0, n = 0; sscanf(r.c_str(), "%255s %x %x", fn, &a, &n);
		if (!n) n = (unsigned)(MEM_TotalPages() * 4096);
		FILE *f = fopen(ts_path(fn).c_str(), "wb"); if (f) { fwrite(GetMemBase() + a, 1, n, f); fclose(f); }
	} else if (c == "poke") {
		unsigned a = 0; char hex[256] = ""; sscanf(r.c_str(), "%x %255s", &a, hex);
		for (size_t i = 0; hex[i] && hex[i + 1]; i += 2) { unsigned v = 0; sscanf(hex + i, "%2x", &v); phys_writeb(a + (unsigned)(i / 2), (Bit8u)v); }
	} else if (c == "waitmem" || c == "waitnot") {
		double limit; bool same = ts_same(r.c_str(), &limit);
		if (same != (c == "waitmem")) {
			if (ts_waitstart < 0) ts_waitstart = ts_now;
			if (ts_now - ts_waitstart < limit) return false;
			ts_log(("ERROR: gave up " + c + " " + r).c_str()); _exit(3);
		}
		ts_waitstart = -1;
	} else if (c == "exit") { ts_log("exit"); _exit(0); }    /* an exception does not get through the dynamic core */
	else ts_log(("unknown command " + c).c_str());
	ts_log((c + " " + r + " " + Script_MouseInfo()).c_str());
	return true;
}
static void ts_tick(void) {
	ts_now += 1;
	if (ts_fast) ticksLocked = true;
	if (ts_again >= 0 && ts_now >= ts_again) { ts_again = -1; Mouse_CursorMoved(2, 2, (ts_x + 0.25f) / 639.0f, (ts_y + 0.25f) / 479.0f, false); }
	if (ts_up >= 0 && ts_now >= ts_up) { ts_up = -1; Mouse_ButtonReleased(0); }
	while (ts_pos < ts_lines.size()) {
		const ts_line &l = ts_lines[ts_pos];
		if (ts_now < (l.rel ? ts_prev + l.at : l.at) || !ts_do(l)) return;
		ts_prev = ts_now; ts_pos++;
	}
}
static void ts_setup(void) {
	const char *fn = getenv("DOSBOX_TSCRIPT"); FILE *f = fn && *fn ? fopen(fn, "rb") : 0;
	if (!f) return;
	const char *q = getenv("DOSBOX_FAST"); ts_fast = q && *q == '1';
	char b[1024];
	while (fgets(b, sizeof b, f)) {
		std::string s(b); while (!s.empty() && strchr("\r\n ", s[s.size() - 1])) s.erase(s.size() - 1);
		if (s.empty() || s[0] == '#') continue;
		ts_line l; l.rel = s[0] == '+'; l.at = atof(s.c_str() + (l.rel ? 1 : 0));
		size_t p = s.find(' '); if (p == std::string::npos) continue;
		size_t e = s.find(' ', p + 1); l.cmd = s.substr(p + 1, e == std::string::npos ? e : e - p - 1);
		if (e != std::string::npos) l.rest = s.substr(e + 1);
		ts_lines.push_back(l);
	}
	fclose(f);
	TIMER_AddTickHandler(ts_tick);
}
/* ---- end of the timed script ---------------------------------------------- */
