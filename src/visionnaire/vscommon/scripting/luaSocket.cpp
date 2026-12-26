#include "vscommon/scripting/luaSocket.h"

#include <chrono>
#include <string>
#include <thread>

#include "vscommon/scripting/luaApi.h"
#include "vscommon/scripting/luaSocketModules.h"

namespace Visionnaire {
namespace Shared {

// ---------------------------------------------------------------------------------------------------------------------
// mime.core (ported from mime.c of LuaSocket 2.0.2)
//
// Every function works on a part of a stream: it takes the text so far and the next text, gives what could be converted and
// the bytes it has to see more of before it can (a nil text is the end of the stream).

namespace {

const char kCrLf[] = "\r\n";
const char kEqCrLf[] = "=\r\n";
const char kBase64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
const char kHex[] = "0123456789ABCDEF";

enum QpClass {
	kQpPlain,
	kQpQuoted,
	kQpCr,
	kQpIfLast
};

unsigned char g_base64Unbase[256];
unsigned char g_qpClass[256];
unsigned char g_qpUnbase[256];
bool g_mimeTablesReady = false;

void setupMimeTables() {
	if (g_mimeTablesReady)
		return;

	for (int i = 0; i < 256; i++)
		g_base64Unbase[i] = 255;
	for (int i = 0; i < 64; i++)
		g_base64Unbase[static_cast<unsigned char>(kBase64[i])] = static_cast<unsigned char>(i);
	g_base64Unbase[static_cast<unsigned char>('=')] = 0;

	for (int i = 0; i < 256; i++)
		g_qpClass[i] = kQpQuoted;
	for (int i = 33; i <= 60; i++)
		g_qpClass[i] = kQpPlain;
	for (int i = 62; i <= 126; i++)
		g_qpClass[i] = kQpPlain;
	g_qpClass[static_cast<unsigned char>('\t')] = kQpIfLast;
	g_qpClass[static_cast<unsigned char>(' ')] = kQpIfLast;
	g_qpClass[static_cast<unsigned char>('\r')] = kQpCr;

	for (int i = 0; i < 256; i++)
		g_qpUnbase[i] = 255;
	for (int i = 0; i < 10; i++)
		g_qpUnbase['0' + i] = static_cast<unsigned char>(i);
	for (int i = 0; i < 6; i++) {
		g_qpUnbase['A' + i] = static_cast<unsigned char>(10 + i);
		g_qpUnbase['a' + i] = static_cast<unsigned char>(10 + i);
	}

	g_mimeTablesReady = true;
}

/** The text of an optional string argument; false when it is nil or missing (the end of the stream). */
bool optInput(lua_State *state, int index, std::string &text) {
	if (lua_isnoneornil(state, index))
		return false;

	size_t size = 0;
	const char *data = luaL_checklstring(state, index, &size);

	text.assign(data, size);
	return true;
}

/** Pushes the result of a stream function when the stream ended: the text (nil when it is empty) and nil. */
int pushFinal(lua_State *state, const std::string &out) {
	if (out.empty())
		lua_pushnil(state);
	else
		lua_pushlstring(state, out.data(), out.size());
	lua_pushnil(state);
	return 2;
}

size_t base64Encode(unsigned char c, unsigned char *input, size_t size, std::string &out) {
	input[size++] = c;

	if (size == 3) {
		unsigned long value = 0;

		value += input[0];
		value <<= 8;
		value += input[1];
		value <<= 8;
		value += input[2];

		char code[4];

		code[3] = kBase64[value & 0x3F];
		value >>= 6;
		code[2] = kBase64[value & 0x3F];
		value >>= 6;
		code[1] = kBase64[value & 0x3F];
		value >>= 6;
		code[0] = kBase64[value];
		out.append(code, 4);
		size = 0;
	}

	return size;
}

void base64Pad(const unsigned char *input, size_t size, std::string &out) {
	unsigned long value = 0;
	char code[4] = {'=', '=', '=', '='};

	switch (size) {
	case 1:
		value = static_cast<unsigned long>(input[0]) << 4;
		code[1] = kBase64[value & 0x3F];
		value >>= 6;
		code[0] = kBase64[value];
		out.append(code, 4);
		break;
	case 2:
		value = input[0];
		value <<= 8;
		value |= input[1];
		value <<= 2;
		code[2] = kBase64[value & 0x3F];
		value >>= 6;
		code[1] = kBase64[value & 0x3F];
		value >>= 6;
		code[0] = kBase64[value];
		out.append(code, 4);
		break;
	default:
		break;
	}
}

size_t base64Decode(unsigned char c, unsigned char *input, size_t size, std::string &out) {
	// (invalid characters are ignored)
	if (g_base64Unbase[c] > 64)
		return size;

	input[size++] = c;

	if (size == 4) {
		int value = g_base64Unbase[input[0]];

		value <<= 6;
		value |= g_base64Unbase[input[1]];
		value <<= 6;
		value |= g_base64Unbase[input[2]];
		value <<= 6;
		value |= g_base64Unbase[input[3]];

		char decoded[3];

		decoded[2] = static_cast<char>(value & 0xFF);
		value >>= 8;
		decoded[1] = static_cast<char>(value & 0xFF);
		value >>= 8;
		decoded[0] = static_cast<char>(value);

		// (the padding)
		const int valid = (input[2] == '=') ? 1 : (input[3] == '=') ? 2 : 3;

		out.append(decoded, valid);
		return 0;
	}

	return size;
}

void qpQuote(unsigned char c, std::string &out) {
	out += '=';
	out += kHex[c >> 4];
	out += kHex[c & 0x0F];
}

size_t qpEncode(unsigned char c, unsigned char *input, size_t size, const char *marker, std::string &out) {
	input[size++] = c;

	while (size > 0) {
		switch (g_qpClass[input[0]]) {
		case kQpCr:
			// (might be the CR of a CRLF)
			if (size < 2)
				return size;
			if (input[1] == '\n') {
				out += marker;
				return 0;
			}
			qpQuote(input[0], out);
			break;
		case kQpIfLast:
			// (a space or a tab is quoted at the end of a line)
			if (size < 3)
				return size;
			if (input[1] == '\r' && input[2] == '\n') {
				qpQuote(input[0], out);
				out += marker;
				return 0;
			}
			out += static_cast<char>(input[0]);
			break;
		case kQpQuoted:
			qpQuote(input[0], out);
			break;
		default:
			out += static_cast<char>(input[0]);
			break;
		}

		input[0] = input[1];
		input[1] = input[2];
		size--;
	}

	return 0;
}

void qpPad(const unsigned char *input, size_t size, std::string &out) {
	for (size_t i = 0; i < size; i++) {
		if (g_qpClass[input[i]] == kQpPlain)
			out += static_cast<char>(input[i]);
		else
			qpQuote(input[i], out);
	}

	if (size > 0)
		out += kEqCrLf;
}

size_t qpDecode(unsigned char c, unsigned char *input, size_t size, std::string &out) {
	input[size++] = c;

	switch (input[0]) {
	case '=': {
		if (size < 3)
			return size;
		// (a soft line break)
		if (input[1] == '\r' && input[2] == '\n')
			return 0;

		const unsigned char high = g_qpUnbase[input[1]];
		const unsigned char low = g_qpUnbase[input[2]];

		// (an invalid code is not decoded)
		if (high > 15 || low > 15)
			out.append(reinterpret_cast<const char *>(input), 3);
		else
			out += static_cast<char>((high << 4) + low);
		return 0;
	}
	case '\r':
		if (size < 2)
			return size;
		if (input[1] == '\n')
			out.append(reinterpret_cast<const char *>(input), 2);
		return 0;
	default:
		if (input[0] == '\t' || (input[0] > 31 && input[0] < 127))
			out += static_cast<char>(input[0]);
		return 0;
	}
}

// A, n = wrp(l, B, length): B broken into lines of at most `length` bytes, `l` is what is left of the first line.
int mimeWrp(lua_State *state) {
	int left = static_cast<int>(luaL_checknumber(state, 1));
	std::string input;
	const bool hasInput = optInput(state, 2, input);
	const int length = static_cast<int>(luaL_optnumber(state, 3, 76));

	if (!hasInput) {
		// (the end of the stream: a last line that was not ended gets its break)
		if (left < length)
			lua_pushstring(state, kCrLf);
		else
			lua_pushnil(state);
		lua_pushnumber(state, length);
		return 2;
	}

	std::string out;

	for (unsigned char c : input) {
		switch (c) {
		case '\r':
			break;
		case '\n':
			out += kCrLf;
			left = length;
			break;
		default:
			if (left <= 0) {
				left = length;
				out += kCrLf;
			}
			out += static_cast<char>(c);
			left--;
			break;
		}
	}

	lua_pushlstring(state, out.data(), out.size());
	lua_pushnumber(state, left);
	return 2;
}

// A, B = b64(C, D)
int mimeB64(lua_State *state) {
	std::string first, second, out;
	unsigned char atom[3];
	size_t atomSize = 0;

	// (the end of the stream)
	if (!optInput(state, 1, first)) {
		lua_pushnil(state);
		lua_pushnil(state);
		return 2;
	}

	for (unsigned char c : first)
		atomSize = base64Encode(c, atom, atomSize, out);

	if (!optInput(state, 2, second)) {
		base64Pad(atom, atomSize, out);
		return pushFinal(state, out);
	}

	for (unsigned char c : second)
		atomSize = base64Encode(c, atom, atomSize, out);

	lua_pushlstring(state, out.data(), out.size());
	lua_pushlstring(state, reinterpret_cast<const char *>(atom), atomSize);
	return 2;
}

// A, B = unb64(C, D)
int mimeUnb64(lua_State *state) {
	std::string first, second, out;
	unsigned char atom[4];
	size_t atomSize = 0;

	if (!optInput(state, 1, first)) {
		lua_pushnil(state);
		lua_pushnil(state);
		return 2;
	}

	for (unsigned char c : first)
		atomSize = base64Decode(c, atom, atomSize, out);

	if (!optInput(state, 2, second))
		return pushFinal(state, out);

	for (unsigned char c : second)
		atomSize = base64Decode(c, atom, atomSize, out);

	lua_pushlstring(state, out.data(), out.size());
	lua_pushlstring(state, reinterpret_cast<const char *>(atom), atomSize);
	return 2;
}

// A, B = qp(C, D, marker)
int mimeQp(lua_State *state) {
	std::string first, second, out;
	unsigned char atom[3];
	size_t atomSize = 0;

	if (!optInput(state, 1, first)) {
		lua_pushnil(state);
		lua_pushnil(state);
		return 2;
	}

	const char *marker = luaL_optstring(state, 3, kCrLf);

	for (unsigned char c : first)
		atomSize = qpEncode(c, atom, atomSize, marker, out);

	if (!optInput(state, 2, second)) {
		qpPad(atom, atomSize, out);
		return pushFinal(state, out);
	}

	for (unsigned char c : second)
		atomSize = qpEncode(c, atom, atomSize, marker, out);

	lua_pushlstring(state, out.data(), out.size());
	lua_pushlstring(state, reinterpret_cast<const char *>(atom), atomSize);
	return 2;
}

// A, B = unqp(C, D)
int mimeUnqp(lua_State *state) {
	std::string first, second, out;
	unsigned char atom[3];
	size_t atomSize = 0;

	if (!optInput(state, 1, first)) {
		lua_pushnil(state);
		lua_pushnil(state);
		return 2;
	}

	for (unsigned char c : first)
		atomSize = qpDecode(c, atom, atomSize, out);

	if (!optInput(state, 2, second))
		return pushFinal(state, out);

	for (unsigned char c : second)
		atomSize = qpDecode(c, atom, atomSize, out);

	lua_pushlstring(state, out.data(), out.size());
	lua_pushlstring(state, reinterpret_cast<const char *>(atom), atomSize);
	return 2;
}

// A, n = qpwrp(l, B, length): quoted-printable B in lines of at most `length` bytes (an =XX is not broken).
int mimeQpwrp(lua_State *state) {
	int left = static_cast<int>(luaL_checknumber(state, 1));
	std::string input;
	const bool hasInput = optInput(state, 2, input);
	const int length = static_cast<int>(luaL_optnumber(state, 3, 76));

	if (!hasInput) {
		if (left < length)
			lua_pushstring(state, kEqCrLf);
		else
			lua_pushnil(state);
		lua_pushnumber(state, length);
		return 2;
	}

	std::string out;

	for (unsigned char c : input) {
		switch (c) {
		case '\r':
			break;
		case '\n':
			left = length;
			out += kCrLf;
			break;
		case '=':
			if (left <= 3) {
				left = length;
				out += kEqCrLf;
			}
			out += static_cast<char>(c);
			left--;
			break;
		default:
			if (left <= 1) {
				left = length;
				out += kEqCrLf;
			}
			out += static_cast<char>(c);
			left--;
			break;
		}
	}

	lua_pushlstring(state, out.data(), out.size());
	lua_pushnumber(state, left);
	return 2;
}

bool isEolCandidate(int c) {
	return c == '\r' || c == '\n';
}

/** One character to the uniform line ending: a \r or \n alone, or followed by the other, makes one marker; the same twice makes two. */
int eolProcess(int c, int last, const char *marker, std::string &out) {
	if (isEolCandidate(c)) {
		if (isEolCandidate(last)) {
			if (c == last)
				out += marker;
			return 0;
		}

		out += marker;
		return c;
	}

	out += static_cast<char>(c);
	return 0;
}

// A, n = eol(o, B, marker)
int mimeEol(lua_State *state) {
	int context = luaL_checkint(state, 1);
	std::string input;
	const bool hasInput = optInput(state, 2, input);
	const char *marker = luaL_optstring(state, 3, kCrLf);

	if (!hasInput) {
		lua_pushnil(state);
		lua_pushnumber(state, 0);
		return 2;
	}

	std::string out;

	for (unsigned char c : input)
		context = eolProcess(c, context, marker, out);

	lua_pushlstring(state, out.data(), out.size());
	lua_pushnumber(state, context);
	return 2;
}

// A, n = dot(l, D): the "dot stuffing" of SMTP (a line that starts with a dot gets another).
int mimeDot(lua_State *state) {
	size_t dotState = static_cast<size_t>(luaL_checknumber(state, 1));
	std::string input;

	if (!optInput(state, 2, input)) {
		lua_pushnil(state);
		lua_pushnumber(state, 2);
		return 2;
	}

	std::string out;

	for (unsigned char c : input) {
		out += static_cast<char>(c);

		switch (c) {
		case '\r':
			dotState = 1;
			break;
		case '\n':
			dotState = (dotState == 1) ? 2 : 0;
			break;
		case '.':
			if (dotState == 2)
				out += '.';
			dotState = 0;
			break;
		default:
			dotState = 0;
			break;
		}
	}

	lua_pushlstring(state, out.data(), out.size());
	lua_pushnumber(state, static_cast<lua_Number>(dotState));
	return 2;
}

int openMimeCore(lua_State *state) {
	static const luaL_Reg functions[] = {
		{"dot", mimeDot},
		{"b64", mimeB64},
		{"eol", mimeEol},
		{"qp", mimeQp},
		{"qpwrp", mimeQpwrp},
		{"unb64", mimeUnb64},
		{"unqp", mimeUnqp},
		{"wrp", mimeWrp},
		{nullptr, nullptr}
	};

	setupMimeTables();

	// (luaL_openlib() with a name also makes the global `mime`, as the original's library does)
	luaL_register(state, "mime", functions);
	lua_pushstring(state, "_VERSION");
	lua_pushstring(state, "MIME 1.0.2");
	lua_rawset(state, -3);
	return 1;
}

// ---------------------------------------------------------------------------------------------------------------------
// socket.core: what does not need a network

// socket.gettime(): the time in seconds since 1970, with the fraction.
int socketGettime(lua_State *state) {
	using namespace std::chrono;

	const double seconds = duration_cast<duration<double>>(system_clock::now().time_since_epoch()).count();

	lua_pushnumber(state, seconds);
	return 1;
}

// socket.sleep(seconds)
int socketSleep(lua_State *state) {
	const double seconds = luaL_checknumber(state, 1);

	if (seconds > 0)
		std::this_thread::sleep_for(std::chrono::duration<double>(seconds));
	return 0;
}

// socket.skip(n, ...): the arguments after the first n + 1.
int socketSkip(lua_State *state) {
	const int amount = luaL_checkint(state, 1);
	const int rest = lua_gettop(state) - amount - 1;

	return (rest >= 0) ? rest : 0;
}

// The rest of socket.core in Lua: the error handling of except.c (newtry, protect), and the functions that need a network, which
// say that there is none.
const char kSocketCoreLua[] =
	"local core = ...\n"
	"local unavailable = 'network access is not available'\n"
	"\n"
	"-- try = newtry(f): try(a, b, ...) returns its arguments when a is true; else it calls f and throws {b}\n"
	"function core.newtry(atexit)\n"
	"\tatexit = atexit or function() end\n"
	"\treturn function(...)\n"
	"\t\tif (...) then return ... end\n"
	"\t\tatexit()\n"
	"\t\terror({(select(2, ...))}, 0)\n"
	"\tend\n"
	"end\n"
	"\n"
	"-- g = protect(f): g(...) is f(...), but an error thrown by a try becomes nil, message\n"
	"local function results(ok, ...)\n"
	"\tif ok then return ... end\n"
	"\tlocal e = ...\n"
	"\tif type(e) == 'table' then return nil, e[1] end\n"
	"\terror(e, 0)\n"
	"end\n"
	"function core.protect(f)\n"
	"\treturn function(...) return results(pcall(f, ...)) end\n"
	"end\n"
	"\n"
	"function core.tcp() return nil, unavailable end\n"
	"function core.udp() return nil, unavailable end\n"
	"function core.select(recvt, sendt, timeout)\n"
	"\tif timeout and timeout > 0 then core.sleep(timeout) end\n"
	"\treturn {}, {}, 'timeout'\n"
	"end\n"
	"core.dns = {\n"
	"\ttoip = function() return nil, unavailable end,\n"
	"\ttohostname = function() return nil, unavailable end,\n"
	"\tgethostname = function() return 'localhost' end,\n"
	"}\n"
	"function core.__unload() end\n"
	"return core\n";

int openSocketCore(lua_State *state) {
	static const luaL_Reg functions[] = {
		{"gettime", socketGettime},
		{"sleep", socketSleep},
		{"skip", socketSkip},
		{nullptr, nullptr}
	};

	luaL_register(state, "socket", functions);
	lua_pushstring(state, "_VERSION");
	lua_pushstring(state, "LuaSocket 2.0.2");
	lua_rawset(state, -3);

	if (luaL_loadbuffer(state, kSocketCoreLua, sizeof(kSocketCoreLua) - 1, "=socket.core") != 0)
		return lua_error(state);

	lua_pushvalue(state, -2);
	lua_call(state, 1, 1);
	return 1;
}

// The preload function of a module that is Lua text: the original (luaopen_socket() and the like) loads the text with
// luaL_loadbuffer() and runs it with the arguments it was given.
int openLuaModule(lua_State *state) {
	const LuaSocketModule &module = kLuaSocketModules[lua_tointeger(state, lua_upvalueindex(1))];
	std::string text;

	for (const char *const *line = module.lines; *line; line++)
		text += *line;

	const int top = lua_gettop(state);

	if (luaL_loadbuffer(state, text.data(), text.size(), module.name) != 0)
		return lua_error(state);

	lua_insert(state, 1);
	lua_call(state, top, 1);
	return 1;
}

} // End of anonymous namespace

void OpenLuaSocketLibs(lua_State *state) {
	lua_getfield(state, LUA_GLOBALSINDEX, "package");
	lua_getfield(state, -1, "preload");

	lua_pushcclosure(state, openSocketCore, 0);
	lua_setfield(state, -2, "socket.core");
	lua_pushcclosure(state, openMimeCore, 0);
	lua_setfield(state, -2, "mime.core");

	for (size_t i = 0; i < sizeof(kLuaSocketModules) / sizeof(kLuaSocketModules[0]); i++) {
		lua_pushinteger(state, static_cast<lua_Integer>(i));
		lua_pushcclosure(state, openLuaModule, 1);
		lua_setfield(state, -2, kLuaSocketModules[i].name);
	}

	lua_settop(state, -3);
}

} // End of namespace Shared
} // End of namespace Visionnaire
