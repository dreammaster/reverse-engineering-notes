#pragma once
// The map-script interpreter (KEH.EXE doScript) with a host interface for everything UI related.
#include "fod/world.h"

namespace fod {

// Script event classes (record head low nibble / doScript arg_4).
enum EventClass { kEvEnter = 0, kEvUseItem = 3, kEvSkill = 4, kEvMonster = 6, kEvHire = 7 };

// Key codes returned by Host::readKey (KEH getKeypress): ASCII upper-case, F1-F5 = 0x3B..0x3F,
// cursor keys 0xFD up / 0xFC down / 0xFB left / 0xFA right, ESC 0xFF, Enter/Space 0xFE.
// One page-able list of a shop or service screen (KEH listMenuSelect).
struct ShopList {
	std::string title;               // drawn from column 2 of the list window; '\r' returns to column 0
	std::vector<std::string> rows;   // without the "1>" numbering
	std::vector<bool> inverse;       // rows to highlight (jammed weapons), may be empty
	int firstRow = 3;                // window row of the first entry
	bool equippedColumn = false;     // rows start with a '*' / ' ' marker
};
constexpr int kShopCancel = -1;
inline int shopFKey(int n) { return -2 - n; }   // F1..F5 pressed in a list: n = 0..4

class Host {
public:
	virtual ~Host() = default;
	virtual void print(const std::string &text) = 0;          // append text to the dialog window ('\r' = newline)
	// op 23: KEH prints in whatever window is current, which need not be the dialog window
	virtual void scriptPrint(const std::string &text) { print(text); }
	virtual void message(const std::string &text) = 0;        // show text and wait for space (KEH showMessage)
	virtual int readKey() = 0;
	virtual bool quitting() const { return false; }       // the window was closed: menus must end
	virtual bool yesNo(const std::string &prompt) = 0;
	virtual std::string readLine() = 0;                       // typed word (op 15)
	virtual void sound(int /*n*/) {}
	virtual void redrawMap() {}
	virtual void showMenu(const std::string &text, bool npcMode) { print(text); (void)npcMode; }
	virtual void shop(int /*idx*/, int /*member*/) {}
	virtual void service(int /*idx*/, int /*member*/) {}
	virtual void characterInfo(int /*member*/) {}
	virtual void ending(int /*n*/) {}
	// KEH printSkillLevel: in the combat log; from a script's skill check in the message strip; alone after unjamming
	virtual void skillRaised(const std::string & /*member*/, int /*skill*/, int /*level*/) {}
	virtual void scriptSkillRaised(const std::string &member, int skill, int level) { skillRaised(member, skill, level); }
	virtual void log(const std::string & /*msg*/) {}
	virtual void gameOver() {}                                  // the whole party is dead (KEH checkPartyWipeAndQuit)
	// monster conversations (KEH npcDialogMode)
	// a small picture inside the message window (the mutation events), up to hidePortrait
	virtual void showWindowPicture(int /*pictureId*/) {}
	virtual void showPortrait(int /*pictureId*/) {}              // KANI picture set shown beside the dialog (shops, NPCs)
	virtual void hidePortrait() {}
	// shop and service screens (KEH showShopHeader .. restoreAfterShop); the defaults are for console hosts
	virtual void openShop(int pictureId, const std::string &name) { showPortrait(pictureId); print("\r" + name + "\r"); }
	virtual void closeShop() { hidePortrait(); }
	virtual int shopMenu(const std::string &cash, int /*member*/) { showMenu(cash + "\rB)uy    S)ell    L)eave", false); return readKey(); }
	virtual int shopPick(const std::string &cash, int /*member*/, const ShopList &list, int & /*top*/) {
		return pickFromList(cash + "\r" + list.title, list.rows);
	}
	virtual void shopMessage(const std::string &text, int /*member*/) { message(text); }
	virtual void beginEncounter(int /*monsterIndex*/) {}
	virtual void useCommandInCombat(int /*slot*/) {}           // combat commands 0Ah/0Bh: use skill/item/weapon on the party cell
	virtual bool npcMode() const { return false; }
	virtual int pickFromList(const std::string & /*title*/, const std::vector<std::string> & /*items*/) { return -1; }
	// Lists party members as "F<slot+1>> name" and reads keys: returns the slot of an F key (0-4; it need not be a listed
	// one), -1 for Esc, or -2 for any other key. With untilFKey other keys are ignored.
	virtual int pickMember(const std::string & /*title*/, const std::vector<std::pair<int, std::string>> & /*rows*/,
	                       bool /*untilFKey*/) { return -1; }
	// KEH showMessageAt: an empty window with the text on its second row, gone at any key
	virtual void notice(const std::string &text) { message(text); }
	virtual void resultLine(const std::string &text) { message(text); }   // a line in the log that any key moves past
	virtual void menuFooter(bool /*npcMode*/) {}              // the key line under a script menu (op 47)
	virtual void clearWindow() {}   // the next menu or message starts on an empty dialog window
	virtual void showList(const std::string & /*title*/, const std::vector<std::string> & /*items*/) {}   // then wait for a key
	virtual int chooseUseItem(int /*member*/, int & /*slot*/) { return -1; }   // returns the member index, or -1 to cancel
};

struct ScriptCall {
	int cellScript = -1;       // script index (map cell +6 / monster +0x66)
	int event = kEvEnter;
	int member = 0;            // current party slot
	int arg8 = 0;              // item slot / monster index / skill index depending on the event
	int argA = 0;
};

struct ScriptResult {
	bool ran = false;          // block existed and contained the event class
	bool changedMap = false;
	int request = -1;          // KEH _scriptRequest: 8 start combat, 6 run the monster's own script, 0 redraw, -1 none
	int monsterIndex = 0;      // monster concerned by request 6 / 8
	int chainScript = -1;      // script to run next for request 6
};

class ScriptVM {
public:
	ScriptVM(World &world, Host &host) : _w(world), _h(host) {}
	ScriptResult run(const ScriptCall &call);
	void damageParty(const std::string &message, int min, int max, bool ignoreArmor);   // KEH damageParty
	void applyRepeatingHazard();                                                        // KEH applyRepeatingHazard
private:
	struct Frame { size_t loopStart, loopEnd; int condDepth; };

	World &_w;
	Host &_h;
	int _lastKey = 0;
	std::string _typed;
};

} // namespace fod
