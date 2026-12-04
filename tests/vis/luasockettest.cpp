#include <cstdio>
#include <string>

#include "AppGlobals.h"
#include "TStandardPaths.h"
#include "vscommon/scripting/visLua.h"
#include "vstables/visionaireGame.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static bool isTrue(const char *name) {
	lua_getfield(L, LUA_GLOBALSINDEX, name);
	bool result = lua_toboolean(L, -1) != 0;

	lua_settop(L, 0);
	return result;
}

static std::string text(const char *name) {
	lua_getfield(L, LUA_GLOBALSINDEX, name);
	const char *value = lua_tostring(L, -1);
	std::string result = value ? value : "(nil)";

	lua_settop(L, 0);
	return result;
}

// The LuaSocket libraries of package.preload (luaSocket.cpp): `require "socket"` works and gives gettime, the Lua modules load,
// mime.core encodes and decodes, the protected calls give nil and a message, and the functions that would need a network say so.
int main() {
	setvbuf(stdout, nullptr, _IONBF, 0);
	wxLog::loglevel = 2;

	TVisionaireGame game;

	InitLua(&game, wxString(L"."), wxString(L"."), wxString(L"."));

	LuaDoString(
		"local socket = require('socket')\n"
		"t1 = socket.gettime()\n"
		"socket.sleep(0.05)\n"
		"t2 = socket.gettime()\n"
		"gettime_ok = type(t1) == 'number' and t1 > 1e9 and t2 - t1 >= 0.04 and t2 - t1 < 1\n"
		"version = socket._VERSION\n"
		"-- skip(n, ...) returns the arguments after the first n\n"
		"a, b = socket.skip(1, 'x', 'y', 'z')\n"
		"skip_ok = a == 'y' and b == 'z'\n"
		"-- the modules of the original's preload load\n"
		"http = require('socket.http')\n"
		"url = require('socket.url')\n"
		"ltn12 = require('ltn12')\n"
		"mime = require('mime')\n"
		"modules_ok = type(http.request) == 'function' and type(url.parse) == 'function' and type(ltn12.source.string) == 'function' and type(mime.b64) == 'function'\n"
		"parsed = url.parse('http://example.com:8080/path?q=1').port\n"
		"-- no network: the sockets are not made and a request fails\n"
		"sock, why = socket.tcp()\n"
		"no_tcp = sock == nil and why == 'network access is not available'\n"
		"body, code = http.request('http://example.com/')\n"
		"no_http = body == nil\n"
		"-- try and protect\n"
		"local try = socket.newtry(function() cleaned = true end)\n"
		"local safe = socket.protect(function() try(nil, 'boom') return 'not reached' end)\n"
		"r1, r2 = safe()\n"
		"protect_ok = r1 == nil and r2 == 'boom' and cleaned == true\n"
		"local fine = socket.protect(function(x) return try(x, 'unused') end)\n"
		"fine1 = fine(7)\n"
		"-- mime.core\n"
		"b64a = mime.b64('hello world')\n"
		"b64b = mime.unb64(b64a)\n"
		"-- incremental: 'ab' + 'cde' leaves the bytes that do not fill a group of three\n"
		"i1, i2 = mime.b64('ab', 'cde')\n"
		"qp1 = mime.qp('caf\\233 = ok', nil)\n"
		"qp2 = mime.unqp(qp1)\n"
		"eol1 = mime.eol(0, 'a\\r\\nb\\nc\\rd', '\\r\\n')\n"
		"dot1 = mime.dot(2, '.hidden')\n"
		"wrp1 = mime.wrp(4, string.rep('x', 10), 4)\n"
		"mime_core = mime.b64('', nil)\n");

	CHECK(isTrue("gettime_ok"));
	CHECK(text("version") == "LuaSocket 2.0.2");
	CHECK(isTrue("skip_ok"));
	CHECK(isTrue("modules_ok"));
	CHECK(text("parsed") == "8080");
	CHECK(isTrue("no_tcp"));
	CHECK(isTrue("no_http"));
	CHECK(isTrue("protect_ok"));
	CHECK(text("fine1") == "7");
	CHECK(text("b64a") == "aGVsbG8gd29ybGQ=");
	CHECK(text("b64b") == "hello world");
	CHECK(text("i1") == "YWJj");
	CHECK(text("i2") == "de");
	CHECK(text("qp1") == "caf=E9 =3D ok");
	CHECK(text("qp2") == "caf\xE9 = ok");
	CHECK(text("eol1") == "a\r\nb\r\nc\r\nd");
	CHECK(text("dot1") == "..hidden");
	CHECK(text("wrp1") == "xxxx\r\nxxxx\r\nxx");

	printf("%d failures\n", failures);
	return failures ? 1 : 0;
}
