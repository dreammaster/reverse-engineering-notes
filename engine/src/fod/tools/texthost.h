#pragma once
// Console host for headless script runs: prints text, auto-answers prompts (yes / ESC).
#include "fod/vm.h"
#include <cstdio>
#include <vector>

class TextHost : public fod::Host {
public:
	std::vector<int> keys;
	const std::vector<uint8_t> *skillNames = nullptr;   // HDSPCT: set it to print skill gains as the game does
	void skillRaised(const std::string &member, int skill, int level) override {
		if (!skillNames) return;
		const char *name = reinterpret_cast<const char *>(skillNames->data() + 0x126 + 22 * size_t(skill));
		print(member + " now has a " + std::string(name, strnlen(name, 22)) + " level of " + std::to_string(level) + ".\r\r");
	}
	void print(const std::string &t) override {
		for (char c : t) std::putchar(c == '\r' ? '\n' : c);
	}
	void message(const std::string &t) override {
		std::printf("[message] ");
		print(t);
		std::putchar('\n');
	}
	int readKey() override {
		if (keys.empty()) return 0xFF;
		const int k = keys.front();
		keys.erase(keys.begin());
		return k;
	}
	bool yesNo(const std::string &p) override {
		std::printf("[yes/no] %s -> yes\n", p.c_str());
		return true;
	}
	std::string readLine() override { return ""; }
	void sound(int n) override { std::printf("[sound %d]\n", n); }
	void log(const std::string &m) override { std::printf("[log] %s\n", m.c_str()); }
	int pickFromList(const std::string &title, const std::vector<std::string> &items) override {
		std::printf("[list] ");
		print(title);
		std::putchar('\n');
		for (size_t i = 0; i < items.size(); ++i) std::printf("  %zu. %s\n", i + 1, items[i].c_str());
		const int k = readKey();
		if (k >= 0x3B && k <= 0x3F) return fod::shopFKey(k - 0x3B);
		return (k >= '1' && k < '1' + int(items.size())) ? k - '1' : -1;
	}
	int pickMember(const std::string &title, const std::vector<std::pair<int, std::string>> &rows, bool untilFKey) override {
		std::printf("[members] ");
		print(title);
		std::putchar('\n');
		for (const auto &r : rows) std::printf("  F%d> %s\n", r.first + 1, r.second.c_str());
		for (;;) {
			const int k = readKey();
			if (k >= 0x3B && k <= 0x3F) return k - 0x3B;
			if (k == 0xFF) return -1;
			if (!untilFKey) return -2;
		}
	}
	void showMenu(const std::string &t, bool) override {
		std::printf("[menu] ");
		print(t);
		std::putchar('\n');
	}
};
