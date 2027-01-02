/* Carries out commands of the rules and writes down what they do: one line per command from stdin, one line of answer. tests/compare_rules.py gives the
 * same commands to the original.
 *
 *     rules_ops <game folder>
 *
 *     load <savegame>, scene <address> <value>, shown <picture>, keep       the state that "fresh" goes back to; keep: the present one
 *     fresh                                                                 go back to it; then changes of it:
 *     var <name> <index> <value>;  sceneset <address> <value>;  move <object> <place> <slot>;  attr <object> <attribute> <on>;
 *     lines b<0 or 1 for each line of the conversations>
 *     pending <event> <turns>;  party <object>
 *     run|turn <seed> <verb> <object> <second object>;  call <seed> <object> <phase>;  ask <seed> <verb> <object> <second object> <object asked> <phase>;
 *     exit <seed> <number> <going> <direction>;  event <seed> <id>
 *     talk <seed> <text or menu> <picture>
 *     time <seed> <until something> <turns>;  room <seed> <room>;  go <seed> <direction>;  dirs <seed>;  light <seed> <tell>
 *     answers <n> ...                                                       what the next questions of a command are answered with
 *     look;  see <object> ...                                               where the player is and what is to be seen, for walk.py
 *     state                                                                 the state after the last command, in hexadecimal
 *     texts                                                                 all messages
 *
 * The answer: result, checksum of the state, then the texts and the calls to the stage in their order. */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <iostream>
#include <sstream>

#include "common/files.h"
#include "dgate/logic/logic.h"

using namespace DGate;

namespace DGate {
struct LogicTest {
	static void talk(Logic &logic, int id, int picture) { logic.converse(id, picture); }
	/** Asks the function of one object about a command, whatever the others would say. */
	static int ask(Logic &logic, int verb, int dobj, int iobj, int obj, int phase) {
		logic._verb = verb;
		logic._dobj = dobj;
		logic._iobj = iobj;
		return logic.callObject(obj, phase);
	}
};
} // namespace DGate

static std::string hex(const std::string &s) {
	static const char *const kDigits = "0123456789abcdef";
	std::string out;
	for (size_t i = 0; i < s.size(); i++) {
		out += kDigits[(byte)s[i] >> 4];
		out += kDigits[s[i] & 15];
	}
	return out;
}

static uint32 crc32(const std::string &s) {
	uint32 crc = 0xFFFFFFFF;
	for (size_t i = 0; i < s.size(); i++) {
		crc ^= (byte)s[i];
		for (int k = 0; k < 8; k++)
			crc = crc & 1 ? crc >> 1 ^ 0xEDB88320 : crc >> 1;
	}
	return ~crc;
}

/** Answers with numbers that look random but are the same in compare_rules.py. */
class LogStage : public Stage {
public:
	void begin(uint32 seed) {
		_seed = seed;
		_count = 0;
		_text.clear();
		_out.str("");
	}
	/** Answers that come before the made up ones. */
	std::deque<int> answers;
	/** walk.py: nothing is made up. Without an answer the last line is chosen, everything else gives 0. */
	bool scripted = false;
	std::string log() {
		flush();
		return _out.str();
	}
	void post(const char *name, const Command &c) { log(name, {c.verb, c.dobj, c.iobj}); }

	void print(const std::string &text) override { _text += text; }
	void showWindow(const std::string &text) override {
		flush();
		_out << " window:" << hex(text);
	}
	void showCommand(int a, int b, int c, int d, int e, int f) override { log("showCommand", {a, b, c, d, e, f}); }
	void speak(int voice) override { log("speak", {voice}); }
	void redraw(int what) override { log("redraw", {what}); }
	void drawRoom() override { log("drawRoom", {}); }
	void drawParty(int count, bool always) override { log("drawParty", {count, always}); }
	void selectPictureWindow(int which) override { log("selectPictureWindow", {which}); }
	void showPictures(int a, int b, int c) override { log("showPictures", {a, b, c}); }
	void drawPicture(int a, int b) override { log("drawPicture", {a, b}); }
	void fullScreenPicture(int a) override { log("fullScreenPicture", {a}); }
	void hideOverlays(uint32 a, int b) override { log("hideOverlays", {(int)a, b}); }
	int drawOverlays(uint32 a, int b) override { return ask("drawOverlays", {(int)a, b}, 3); }
	void highlight(uint32 a) override { log("highlight", {(int)a}); }
	void clearHighlights() override { log("clearHighlights", {}); }
	void unloadPictures() override { log("unloadPictures", {}); }
	void stopAnimations() override { log("stopAnimations", {}); }
	int loadAnimation(int a, int b, int c, int d) override { return ask("loadAnimation", {a, b, c, d}, 8); }
	void setAnimationCallback(int a, uint32 b) override { log("setAnimationCallback", {a, (int)b}); }
	void removeAnimation(int a) override { log("removeAnimation", {a}); }
	void startAnimation(int a) override { log("startAnimation", {a}); }
	void startAnimations() override { log("startAnimations", {}); }
	void pauseAnimation(int a) override { log("pauseAnimation", {a}); }
	void showFrame(int a, int b, int c) override { log("showFrame", {a, b, c}); }
	void animate(int a) override { log("animate", {a}); }
	void animateUntilInput(int a) override { log("animateUntilInput", {a}); }
	void animateUntil(uint8 &flag) override {
		if (!flag)
			log("animateUntil", {});
		flag = 1;
	}
	void nextFrame010() override { log("nextFrame010", {}); }
	void animateDwarf() override { log("animateDwarf", {}); }
	void drawWorker(int a) override { log("drawWorker", {a}); }
	void playSound(int a, int b, uint32 c) override { log("playSound", {a, b, (int)c}); }
	void stopSound(int a) override { log("stopSound", {a}); }
	void fadeInSound(int a) override { log("fadeInSound", {a}); }
	void fadeOutSound(int a) override { log("fadeOutSound", {a}); }
	bool isSoundPlaying(int a) override { return ask("isSoundPlaying", {a}, 2) != 0; }
	void setRegular(uint32 a) override { log("setRegular", {(int)a}); }
	void playMusic(int a, uint32 b) override { log("playMusic", {a, (int)b}); }
	void setSoundVolume(int a, int b) override { log("setSoundVolume", {a, b}); }
	void speakNow(int a, uint32 b) override { log("speakNow", {a, (int)b}); }
	bool hasVoices() override { return false; }
	bool isTimeout() override { return true; }
	int waitForInput(int a) override { return ask("waitForInput", {a}, 2); }
	void waitForRelease() override { log("waitForRelease", {}); }
	void setTimeout(int a) override { log("setTimeout", {a}); }
	int readBook(int a, int b) override { return ask("readBook", {a, b}, 6); }
	int chooseSpell() override {
		const int i = ask("chooseSpell", {}, 19);
		return i < 2 ? i - 1 : i + 29;
	}
	int choosePlace(int a, uint32 b, int c) override {
		static const int kPlaces[] = {-1, 43, 93, 201, 251, 303, 338, 357, 394, 471};
		return kPlaces[ask("choosePlace", {a, (int)b, c}, 10)];
	}
	void conversationStarts(int picture) override {
		log("conversation", {picture});
		_choices = 0;
	}
	void conversationEnds() override { log("conversationEnds", {}); }
	bool hasVoice(int voice) override { return (voice * 7 + _seed) % 5 != 0; }
	void conversationText(int, const std::string &text, int voice, Following following) override {
		print(text);
		if (voice >= 0)
			log("say", {voice});
		if (following != kMenu)
			log("wait", {});
	}
	int chooseLine(const std::vector<std::string> &lines, int selected) override {
		std::string all = lines[0];
		for (size_t i = 1; i < lines.size(); i++)
			all += '\n' + lines[i];
		print(all);
		const int choice = ask("choose", {selected}, (int)lines.size());
		return ++_choices > kMostChoices ? -1 : choice;
	}
	void speakLine(int voice) override { log("say", {voice}); }
	void changePortrait(int a, int b) override { log("changePortrait", {a, b}); }
	void changePalette(int a) override { log("changePalette", {a}); }
	void playCutscene(uint32 a, int b, uint32 c) override { log("playCutscene", {(int)a, b, (int)c}); }
	int pipePuzzle() override { return ask("pipePuzzle", {}, 2); }
	int valvePuzzle() override { return ask("valvePuzzle", {}, 2); }
	int clockPuzzle() override { return ask("clockPuzzle", {}, 2); }
	int boardPuzzle() override { return ask("boardPuzzle", {}, 2); }
	int focusPuzzle(int a) override { return ask("focusPuzzle", {a}, 2); }
	void shipLeaves(int a) override { log("shipLeaves", {a}); }
	void nexusVideo() override { log("nexusVideo", {}); }
	int gatewayVideo() override { return ask("gatewayVideo", {}, 2); }
	void ending() override { log("ending", {}); }
	void gameOver() override { log("gameOver", {}); }
	void quit() override { log("quit", {}); }

private:
	void flush() {
		if (!_text.empty())
			_out << " text:" << hex(_text);
		_text.clear();
	}
	void log(const char *name, std::initializer_list<int> args) {
		flush();
		_out << ' ' << name;
		for (std::initializer_list<int>::const_iterator i = args.begin(); i != args.end(); ++i)
			_out << ',' << *i;
	}
	int ask(const char *name, std::initializer_list<int> args, int choices) {
		log(name, args);
		const uint32 x = (_seed + ++_count) * 2654435761u;
		if (!answers.empty()) {
			const int answer = answers.front();
			answers.pop_front();
			return !strcmp(name, "choose") && answer >= choices ? choices - 1 : answer;
		}
		if (scripted)
			return !strcmp(name, "choose") ? choices - 1 : 0;
		return (x >> 16) % choices;
	}

	/** After that the player has had enough. */
	enum { kMostChoices = 25 };

	uint32 _seed = 0, _count = 0;
	int _choices = 0;
	std::string _text;
	std::ostringstream _out;
};

/** What is compared: objects, saved variables, events, variables of the rooms. */
static std::string stateBytes(const GameState &state, SceneVars &x) {
	const Common::Bytes save = state.save();
	std::string out((const char *)&save[GameState::kTitleSize], Tables::kObjectBytes + Tables::kSavedBytes + 4 + 3 * state.eventCount);
	// The fifth place of the party has remains in it, and in the original those of the next variable
	size_t at = Tables::kObjectBytes;
	for (int i = 0; i < Tables::kSavedFieldCount; i++) {
		const Tables::SavedField &f = Tables::kSavedFields[i];
		if (f.offset == offsetof(SavedVars, partyList))
			std::fill(out.begin() + at + 32, out.begin() + at + 40, '\0');
		at += f.size * f.count;
	}
#define DGATE_WRITE(address, type, name, start) \
	for (size_t i = 0; i < sizeof(type); i++) \
		out += (char)((uint32)x.name >> (8 * i));
	DGATE_SCENE_VARS(DGATE_WRITE)
#undef DGATE_WRITE
	return out;
}

static void setSceneVar(SceneVars &x, uint32 where, int value) {
#define DGATE_SET(address, type, name, start) \
	if (where == address) \
		x.name = (type)value;
	DGATE_SCENE_VARS(DGATE_SET)
#undef DGATE_SET
}

int main(int argc, char **argv) {
	Common::GameFiles files;
	Common::Bytes data;
	Legend::MessageFile messages;
	ObjectDat names;
	ProgramText program;
	if (argc < 2 || !files.setFolder(argv[1]) || !files.load("DGATESTR.DAT", data) || !messages.load(data) || !files.load("OBJECT.DAT", data) || !names.load(data) ||
			!files.load("DGATE.EXE", data) || !program.load(data)) {
		fprintf(stderr, "rules_ops <game folder>\n");
		return 77;
	}
	GameState state, keptState;
	World world(state);
	Text text(messages, names, program, world);
	Random random;
	LogStage stage;
	SceneVars scene, keptScene;
	int shown = 0;

	std::string line;
	while (std::getline(std::cin, line)) {
		std::istringstream in(line);
		std::string op, s;
		in >> op;
		if (op == "load") {
			std::getline(in >> std::ws, s);
			std::ifstream f(s.c_str(), std::ios::binary);
			data.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
			keptScene = SceneVars();
			if (!keptState.load(data))
				return 1;
			continue;
		} else if (op == "scene") {
			uint32 where = 0;
			int value = 0;
			in >> where >> value;
			setSceneVar(keptScene, where, value);
			continue;
		} else if (op == "shown") {
			in >> shown;
			continue;
		} else if (op == "texts") {
			for (size_t b = 0; b < messages.blockCount(); b++) {
				for (size_t i = 0; i < messages.stringCount(b); i++)
					std::cout << msg((int)b, (int)i) << ' ' << hex(messages.string(b, i)) << '\n';
			}
			continue;
		} else if (op == "keep") {
			keptState = state;
			keptScene = scene;
			continue;
		} else if (op == "fresh") {
			state = keptState;
			scene = keptScene;
			continue;
		} else if (op == "lines") {
			in >> s;
			for (size_t i = 0; i < sizeof(state.vars.dialogItemFlags) && i + 1 < s.size(); i++)
				state.vars.dialogItemFlags[i] = s[i + 1] == '1';
			continue;
		} else if (op == "var" || op == "sceneset" || op == "move" || op == "attr" || op == "pending" || op == "party") {
			if (op == "var")
				in >> s;
			uint32 a = 0;
			int b = 0, c = 0;
			in >> a >> b >> c;
			if (op == "var")
				setSavedVar(state.vars, s, (int)a, b);
			else if (op == "sceneset")
				setSceneVar(scene, a, b);
			else if (op == "move")
				world.move(a, b, c);
			else if (op == "attr" && c)
				world.setAttr(a, b);
			else if (op == "attr")
				world.clearAttr(a, b);
			else {
				Logic logic(world, text, program, random, stage);
				logic.sceneVars() = scene;
				if (op == "party")
					logic.joinParty(a);
				else
					logic.setEvent(a, b);
				scene = logic.sceneVars();
			}
			continue;
		} else if (op == "state") {
			std::cout << hex(stateBytes(state, scene)) << std::endl;
			continue;
		} else if (op == "answers") {
			stage.answers.clear();
			stage.scripted = true;
			for (int n; in >> n;)
				stage.answers.push_back(n);
			continue;
		} else if (op == "see") {
			// can the player see these objects? 1 or 0 for each
			Logic logic(world, text, program, random, stage);
			logic.sceneVars() = scene;
			stage.begin(1);
			for (int n; in >> n;)
				std::cout << logic.canSee(n);
			std::cout << std::endl;
			continue;
		} else if (op == "members") {
			// the objects travelling with the player, who are nowhere while they do
			for (int i = 0; i < state.vars.partyCount; i++)
				std::cout << state.vars.partyList[i].object << ' ';
			std::cout << std::endl;
			continue;
		} else if (op == "look") {
			// room, score, exits; then every object somewhere: id:location:slot
			Logic logic(world, text, program, random, stage);
			logic.sceneVars() = scene;
			stage.begin(1);
			std::cout << state.vars.currentRoom << ' ' << (int)state.vars.score << ' ' << logic.exitDirections();
			for (int i = 1; i <= Tables::kObjectCount; i++) {
				if (world.location(i))
					std::cout << ' ' << i << ':' << world.location(i) << ':' << world.slot(i);
			}
			std::cout << std::endl;
			continue;
		}

		int seed = 0, a = 0, b = 0, c = 0, d = 0, e = 0, result = 0;
		in >> seed >> a >> b >> c >> d >> e;
		random.setSeed(seed);
		stage.begin(seed);
		Logic logic(world, text, program, random, stage);
		logic.sceneVars() = scene;
		logic.setShownPicture(shown);
		if (op == "run")
			result = logic.run(a, b, c);
		else if (op == "turn")
			logic.command(a, b, c);
		else if (op == "call")
			result = logic.callObject(a, b);
		else if (op == "ask")
			result = LogicTest::ask(logic, a, b, c, d, e);
		else if (op == "exit")
			result = logic.exitTo(a, b != 0, c);
		else if (op == "event")
			result = logic.fireEvent(a);
		else if (op == "talk")
			LogicTest::talk(logic, a, b);
		else if (op == "time")
			logic.advanceTime(a != 0, b);
		else if (op == "room")
			result = logic.goToRoom(a);
		else if (op == "go")
			result = logic.goDirection(a);
		else if (op == "dirs")
			result = (int)logic.exitDirections();
		else if (op == "light")
			result = logic.updateLight(a != 0);
		else
			return 1;
		for (size_t i = 0; i < logic.posted().size(); i++)
			stage.post("post", logic.posted()[i]);
		scene = logic.sceneVars();
		std::cout << result << ' ' << crc32(stateBytes(state, scene)) << stage.log() << std::endl;     // at once: if a command ends the program, it is known which
	}
	return 0;
}
