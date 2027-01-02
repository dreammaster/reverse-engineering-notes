#include "wasteland1/host.h"
#include "wasteland1/sound.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <stdexcept>
#include <thread>
#include <vector>

namespace wl {
namespace {

constexpr int64_t kInterruptUs = 7918;   // 1193182 Hz / 24E3h
constexpr uint16_t countDown = 0xD150;

int64_t nowUs() {
	return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
Host &host(Machine &m) {
	if (!m.host) throw std::runtime_error("no host: openHost() was not called");
	return *m.host;
}
std::string lower(std::string s) {
	for (auto &c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
	return s;
}

} // namespace

Host::~Host() {
	if (file) std::fclose(file);
}

void openHost(Machine &m, const std::string &gameDir) {
	m.host = std::make_shared<Host>();
	m.host->gameDir = gameDir;
	for (const auto &e : std::filesystem::directory_iterator(gameDir)) {
		const std::string n = e.path().filename().string();
		m.host->names[lower(n)] = n;
	}
}

bool openHostFile(Machine &m, const std::string &name) {
	Host &h = host(m);
	closeHostFile(m);
	const auto it = h.names.find(lower(name));
	if (it == h.names.end()) return false;
	h.file = std::fopen((h.gameDir + "/" + it->second).c_str(), h.readOnly ? "rb" : "r+b");
	if (!h.file) h.file = std::fopen((h.gameDir + "/" + it->second).c_str(), "rb");   // the read only start up files
	h.openName = it->second;
	return h.file != nullptr;
}

void closeHostFile(Machine &m) {
	Host &h = host(m);
	if (h.file) std::fclose(h.file);
	h.file = nullptr;
}

uint16_t readHostFile(Machine &m, uint32_t to, uint16_t count) {
	Host &h = host(m);
	if (!h.file) throw std::runtime_error("read without an open file");
	std::fseek(h.file, 0, SEEK_CUR);
	const size_t got = std::fread(&m.mem[to], 1, count, h.file);
	return uint16_t(got);
}

void writeHostFile(Machine &m, uint32_t from, uint16_t count) {
	Host &h = host(m);
	if (!h.file) throw std::runtime_error("write without an open file");
	if (h.readOnly) {
		h.writeLog += h.openName + "@" + std::to_string(std::ftell(h.file)) + ":" + std::to_string(count) + "=" +
		              std::string(reinterpret_cast<const char *>(&m.mem[from]), count);
		std::fseek(h.file, count, SEEK_CUR);
		return;
	}
	std::fseek(h.file, 0, SEEK_CUR);   // C streams need a positioning call between reading and writing
	if (std::fwrite(&m.mem[from], 1, count, h.file) != count) throw std::runtime_error("cannot write " + h.openName);
	std::fflush(h.file);
}

void seekHostFile(Machine &m, int32_t offset) {
	Host &h = host(m);
	if (!h.file) throw std::runtime_error("seek without an open file");
	std::fseek(h.file, offset, SEEK_CUR);
}

bool loadHostFile(Machine &m, const std::string &name, uint32_t to, uint16_t count) {
	if (!openHostFile(m, name)) return false;
	readHostFile(m, to, count);
	closeHostFile(m);
	return true;
}

void timerInterrupt(Machine &m) {
	Host &h = host(m);
	m.setD16(countDown, uint16_t(m.d16(countDown) - 1));
	const SpeakerState speaker = soundTick(m);
	const int hz = speaker.gate == 3 && speaker.divisor > 1 ? int(1193182u / speaker.divisor) : 0;
	if (hz != h.speakerHz) {
		h.speakerHz = hz;
		if (h.onSpeaker) h.onSpeaker(hz);
	}
	if (++h.interrupts % 6 == 0)   // the BIOS handler, chained to at the old rate
		for (uint32_t a = 0x46C; a != 0x470 && ++m.mem[a] == 0; ++a) {}
}

void idle(Machine &m) {
	if (!m.host) return;
	Host &h = *m.host;
	if (++h.idles == h.maxIdles) throw std::runtime_error("stalled");
	if (h.realtime) {
		const int64_t now = nowUs();
		if (now < h.nextTickUs) {
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
			if (h.onTick) h.onTick();   // input and repaint go on while the program waits
			return;
		}
		if (h.nextTickUs == 0 || now - h.nextTickUs > 500000) h.nextTickUs = now;   // start, or after a stall
		for (; h.nextTickUs <= now; h.nextTickUs += kInterruptUs) timerInterrupt(m);
	} else {
		if (!h.pollsPerTick || h.idles % h.pollsPerTick) return;
		timerInterrupt(m);
	}
	if (h.onTick) h.onTick();
}

void delayLoop(Machine &m, uint8_t al) {
	if (!m.host || !m.host->realtime) {
		idle(m);
		return;
	}
	// al * al / 2 passes of the original loop, at about a microsecond each (an AT class machine; the original had no fixed speed)
	const int64_t end = nowUs() + al * al / 2;
	do {
		idle(m);
	} while (nowUs() < end);
}

void delayFrames(Machine &m, uint8_t count) {
	do delayLoop(m, 0xFF);
	while (--count != 0);
}

} // namespace wl
