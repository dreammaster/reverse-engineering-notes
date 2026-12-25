/* The on-line tutorial of the help menu: SHAN000.HLP is a recording of pointer moves, clicks and captions (tutorial_start?, sub_1FC4C). */
#ifndef SHANNARA_TUTORIAL_H
#define SHANNARA_TUTORIAL_H

#include <cstdio>
#include <string>
#include <vector>

namespace Shannara {

struct TutorialEvent {
	enum Kind { Move, Click, Cancel, Caption };
	Kind kind;
	int delay;              // milliseconds after the event before it
	int x, y, width;        // the pointer's place; for a caption the box (x 0 = centred)
	std::string text;
};

/** Reads the recording: lines "delay type x y button", type 8 = move, 4 = a button pressed (1 left, 2 right), 4000h = a caption on the next line "x, y, width, text", 8000h = the end. */
inline std::vector<TutorialEvent> parseTutorial(const std::vector<unsigned char> &data) {
	std::vector<std::string> lines(1);
	for (size_t i = 0; i < data.size(); i++)
		if (data[i] == '\n')
			lines.push_back(std::string());
		else if (data[i] != '\r')
			lines.back() += (char)data[i];
	std::vector<TutorialEvent> out;
	for (size_t i = 0; i < lines.size(); i++) {
		int delay = 0, x = 0, y = 0, key = 0;
		unsigned type = 0;
		if (sscanf(lines[i].c_str(), "%d %x %d %d %d", &delay, &type, &x, &y, &key) != 5)
			continue;
		if (type == 0x8000)
			break;
		TutorialEvent e;
		e.kind = type != 4 ? TutorialEvent::Move : key == 2 ? TutorialEvent::Cancel : TutorialEvent::Click;     // (a release, type 2, only moves the pointer)
		e.delay = delay;
		e.x = x;
		e.y = y;
		e.width = 0;
		if (type == 0x4000) {
			if (++i >= lines.size())
				break;
			int used = 0;
			if (sscanf(lines[i].c_str(), "%d, %d, %d,%n", &e.x, &e.y, &e.width, &used) != 3)
				continue;
			while (used < (int)lines[i].size() && lines[i][used] == ' ')
				used++;
			e.kind = TutorialEvent::Caption;
			e.text = lines[i].substr((size_t)used);
		}
		out.push_back(e);
	}
	return out;
}

} // namespace Shannara

#endif
