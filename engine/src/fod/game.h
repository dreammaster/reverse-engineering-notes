#pragma once
// Top-level game controller: exploration loop, dialog text, script hosting.
#include "fod/screen.h"
#include <memory>
#include "fod/vm.h"
#include "fod/charsheet.h"
#include "fod/combat.h"
#include <functional>

namespace fod {

// Platform services (window, keyboard). Implemented by the front-ends in engine/platform.
class Platform {
public:
	virtual ~Platform() = default;
	virtual int waitKey() = 0;                      // KEH key codes (see vm.h); returns -1 when the window closes
	virtual int waitKeyTimeout(int /*ms*/) { return waitKey(); }   // -2 when the time ran out with no key
	virtual void present(const Screen &s) = 0;
	// While on, waitKey reports printable characters as typed (case and space kept), for name entry.
	virtual void textInput(bool /*on*/) {}
	// Lets time pass while messages scroll; false when the window closes. Headless front-ends return at once.
	virtual bool delay(int /*ms*/) { return true; }
	virtual void playPcm(const std::vector<int16_t> & /*samples*/, int /*rate*/) {}   // fire-and-forget sound effect
};

class Game : public Host {
public:
	Game(const GameData &data, const Assets &assets, Platform &platform, Disk1 disk,
	     std::vector<std::pair<int, Bytes>> maps = {}, std::string saveDir = "");
	static Disk1 defaultParty(const GameData &data);    // 4 starter characters (stand-in for FOD.EXE)
	void run();

	World &world() { return _w; }
	void fightNearby();   // test entry: fight whatever stands around the party, as after "Uh oh!"

	// Host interface
	void print(const std::string &text) override;
	void message(const std::string &text) override;
	int readKey() override;
	bool quitting() const override { return _quit; }
	void menuFooter(bool npcMode) override { _footer = npcMode ? 2 : 1; }
	bool yesNo(const std::string &prompt) override;
	std::string readLine() override;
	void redrawMap() override { redraw(); }
	void showMenu(const std::string &text, bool npcMode) override;
	void log(const std::string &msg) override { _log.push_back(msg); }
	void skillRaised(const std::string &member, int skill, int level) override;
	void scriptSkillRaised(const std::string &member, int skill, int level) override;
	std::string skillLine(const std::string &member, int skill, int level) const;
	void resultLine(const std::string &text) override { print(text); readKey(); }
	void gameOver() override;              // KEH checkPartyWipeAndQuit: the farewell, then quit
	void ending(int n) override;
	void showPortrait(int pictureId) override;
	void showWindowPicture(int pictureId) override;
	void hidePortrait() override;
	void openShop(int pictureId, const std::string &name) override;
	void closeShop() override;
	int shopMenu(const std::string &cash, int member) override;
	int shopPick(const std::string &cash, int member, const ShopList &list, int &top) override;
	void shopMessage(const std::string &text, int member) override;
	Combat::Outcome runFight(Combat &cb, bool useMaxRange);   // the combat screen is up while Combat::run plays
	void sound(int n) override;
	void beginEncounter(int monsterIndex) override;
	void useCommandInCombat(int slot) override;
	bool npcMode() const override { return _npcMode; }
	int pickFromList(const std::string &title, const std::vector<std::string> &items) override;
	void notice(const std::string &text) override;
	void clearWindow() override { _dialogStale = true; _printToStrip = false; }
	void scriptPrint(const std::string &text) override;
	void openList(const std::string &title, int firstRow);
	void showList(const std::string &title, const std::vector<std::string> &items) override;
	int _lootTaker = -1;           // who the loot list gives things to: their F key is highlighted
	int lootPick(const std::vector<std::string> &rows, int &top);
	int pickMember(const std::string &title, const std::vector<std::pair<int, std::string>> &rows, bool untilFKey) override;
	int chooseUseItem(int member, int &slot) override;

	bool movePartyStep(int dir, bool forced = false);                    // KEH movePartyStep; false if the game should end
	void runScriptChain(int script, int event, int arg8 = 0);

private:
	// KEH's message window beside the clock: kept until the next step, direction prompt or other screen
	std::string _info = "Welcome to the beautiful island of Florida!";
	void info(const std::string &text) { _info += text; redraw(); }
	std::vector<std::string> infoLines() const;
	std::vector<std::string> wrapInfo() const;   // every line, before the strip keeps the last three
	bool _printToStrip = false;   // the message strip is the current window (after a step or a "Which way?")
	void offMapMessage(int n);
	void redraw();
	void passTime();
	void startPendingFight(int monsterIndex);   // KEH startPendingFight: combat against one scripted monster
	int characterInfo(int partyNum, bool inCombat);   // KEH characterInfo: returns the member with a queued command, or -1
	void afterRosterScreen(int result);
	void quitMenu();                                  // KEH _main 'Q' menu: quit / save
	int rosterScreen();                               // KEH rosterScreen: returns the member with a queued command or -1
	void reorderRoster();
	void banishMember();
	void endOfTurn(bool skipMonsters = false);
	void moveMonstersAndCheckEncounter();
	// ---- the combat screen (combat_ui.cpp)
	struct CombatText { int col, row; std::string text; };   // placed text in the lower window
	struct CombatView {
		std::string names[3];
		std::vector<int> pictures;               // what the three portrait windows hold
		std::string rows[5];                     // a member's chosen command, shown instead of the statistics
		int highlight = -1;
		std::vector<CombatText> prompt;          // a menu; the scrolling messages show when it is empty
		char log[4][40];
		int col = 0, row = 3;
		bool newLine = false;                    // a line break not yet carried out
		const ShopList *list = nullptr;          // a list over the portraits
		int top = 0;
	};
	CombatView _cv;
	std::function<Combat::GroupAction(Combat &, int, Combatant &)> combatCommands();
	void combatPortraits(const Combat &cb);
	void drawCombat();
	bool combatScreen() const { return _combatView && !_sheetActive && !_rosterActive; }
	void clearCombatLog();
	void logPrint(const std::string &text);
	void combatPrompt(std::vector<CombatText> lines);
	void combatNotice(const std::string &text);                  // one line, then any key
	int combatList(const std::string &title, const std::vector<std::string> &rows);   // -1 when left with ESC
	int combatTarget(Combat &cb, int slot, int range);           // index in cb.list, or -1
	bool combatAttack(Combat &cb, int slot, Combatant &rec);
	bool combatLoad(int slot, Combatant &rec);
	bool combatWeapon(int slot, Combatant &rec);
	bool combatUse(Combat &cb, int slot, Combatant &rec);
	std::string commandRow(const Combat &cb, int slot, const Combatant &rec) const;
	void useUpAmmoFor(int slot, int itemSlot);
	void lootCell(int x, int y);                // KEH lootCell: pick up the items lying on a cell
	bool chooseCommandTarget(int slot);         // KEH chooseCommandTargetCell
	void useCommandOnCell(int slot, bool inCombat);
	void useWeaponOnCell(int slot, bool inCombat);
	void useItemScriptOnCell(int slot, int event, bool inCombat);
	void handleScriptResult(const ScriptResult &r);
	bool askDirection(int &dx, int &dy);        // KEH askDirectionGetCell / getDirectionKey
	bool pickMapCell(int &x, int &y);           // KEH pickMapCell              // KEH moveMonstersAndCheckEncounter: random encounters and combat
	void openDialog();
	void flushDialogPage();

	const GameData &_data;
	const Assets &_assets;
	Platform &_platform;
	World _w;
	ScriptVM _vm;
	Screen _screen;
	std::vector<std::string> _log;
	std::string _dialog;           // pending dialog text ('\r' = newline)
	bool _dialogOpen = false;
	std::string _rosterBox;        // the roster screen's own window: reorder and banish
	std::vector<int> _rosterRows;  // the members picked so far while reordering
	bool _reordering = false;
	void rosterList(const std::string &title, const std::vector<bool> &shown);
	int rosterPick(const std::vector<bool> &shown);
	int _footer = 0;              // 1 "L)eave", 2 the NPC conversation keys
	bool _dialogStale = false;     // the next text replaces what the window shows
	bool _quit = false;
	int _targetX[5] = {}, _targetY[5] = {};   // per-member command target cell
	bool _rosterActive = false;
	bool _sheetActive = false;
	bool _whichWay = false;       // asking for a direction on the map screen
	int _fleeDir = 5;             // direction picked with R)un, F)lee
	SheetState _sheet;
	int _sheetMember = 0;
	std::string _saveDir;
	int _saveSlot = 1;
	int nextKey();                 // waitKey that keeps the portrait animation running
	void stepPortrait();
	struct Portrait {
		int id = -1;
		std::unique_ptr<PictureSet> set;
		size_t pos = 0;
		int ox = 8, oy = 8;        // picture window origin in pixels (KEH window table at dseg 1E74)
		bool inWindow = false;     // drawn over the message window, without a frame of its own
	};
	std::vector<Portrait> _portraits;   // up to 3
	bool _combatView = false;           // portraits drawn over the map area, messages in the lower half
	Screen _portraitCanvas;
	bool loadPortrait(int pictureId, int ox, int oy);
	std::string _npcName;          // shown under the portrait during a conversation
	int _npcPicture = -1;
	// what the shop screen is showing (KEH window10 and window7)
	struct ShopView {
		bool open = false;
		std::string name, cash, message;
		bool menu = false;
		const ShopList *list = nullptr;
		int top = 0, member = 0;
	};
	ShopView _shop;
	void drawShop();
	bool _npcMode = false;         // a monster conversation is open (KEH npcDialogMode)
};

} // namespace fod
