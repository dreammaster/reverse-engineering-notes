#ifndef ULTIMA6_ULTIMA6_TALK_H
#define ULTIMA6_ULTIMA6_TALK_H

#include <functional>
#include "engine/random.h"
#include "ultima6/conversation.h"
#include "ultima6/text_window.h"
#include "ultima6/world.h"

#include <memory>
#include <string>

namespace Ultima6 {
namespace Ultima6 {

struct GameClock;

/**
 * A running conversation with one actor: the script's interpreter, the game services it calls
 * (the party, inventories, stats and flags of the world) and the line the player is typing.
 * The Talk command creates one; the game routes keys to it until the conversation ends.
 */
class Talk : public ConversationHost {
public:
	Talk(World &world, TextWindow &scroll, BorlandRandom &rng, const GameClock &gameClock, int actor);
	/** Savage Empire: the prompt "You say:" and what is typed are in the window's second colour (blue). */
	void setColouredPrompt(bool on) {
		_coloured = on;
	}

	/** False if the actor cannot talk (no script, or a creature that is not one of the speaking kinds). */
	bool start();
	/** Feeds a key; false when the conversation has ended. */
	bool key(int key);

	int actor() const {
		return _actor;
	}
	/** Whether the line asked for is a number. */
	bool asksNumber() const {
		return _conv && _conv->asksNumber();
	}
	bool waitsForCommandKey() const {
		return _conv && _conv->waitsForCommandKey();
	}
	/** A key the conversation would take when it waits for a character (the first it allows, 'y' for any). */
	int allowedKey(size_t nth = 0) const {
		return _conv && !_conv->allowed().empty() ? (unsigned char)_conv->allowed()[nth % _conv->allowed().size()] : 'y';
	}
	/** What the conversation waits for (a key at a page break, a character, a line, or nothing: it has ended). */
	Conversation::State state() const {
		return _state;
	}
	/** Whose portrait is on show (a script may show others) and its caption. */
	int portraitActor() const {
		return _portrait;
	}
	/** Whether the actor can be talked to at all (the script exists). */
	static bool canTalk(const World &world, int actor);
	/** What the game does when a conversation puts the party to sleep (an inn): set by the game. */
	std::function<void()> onSleep;
	/** member_near (sub_1EE03): whether a person is within four squares of the party; set by the game. */
	std::function<bool(int)> onNearby;
	std::function<void(int)> onMount; // the script command "horse" (sub_34AC1 with 0): the person is put on a horse where the party is
	/** Martian Dreams: the game's story events (the script command 0xD1) and the moving of an object by its index (0xC8). */
	std::function<void(int)> onEvent;
	std::function<void(int, int)> onMoveObject;

	// ConversationHost
	void print(const std::string &text) override;
	void printPrompt() override;
	std::string playerName() override;
	std::string genderTitle() override;
	std::string timeOfDay() override;
	void showPortrait(int npc) override {
		_portrait = npc;
	}
	int roll(int lo, int hi) override;
	std::string scriptName(int npc) override;
	std::string partyName(int npc, bool &inParty) override;
	int talkFlags(int npc) override;
	void setTalkFlags(int npc, int flags) override;
	bool inParty(int npc) override;
	int partyMember(int index) override;
	int joinParty(int npc) override;
	int leaveParty(int npc) override;
	bool npcNearby(int npc) override;
	bool wounded(int npc) override;
	bool poisoned(int npc) override;
	void heal(int npc) override;
	void cure(int npc) override;
	void resurrect(int npc) override;
	void setWorktype(int npc, int worktype) override;
	int adjustStat(int npc, int stat, int delta) override;
	bool hasObject(int npc, int obj, int quality, bool checkQuality) override;
	int countObject(int npc, int obj) override;
	void newObject(int npc, int obj, int quality, int quantity) override;
	void deleteObject(int npc, int obj, int quality, int quantity) override;
	void giveObject(int obj, int quality, int from, int to) override;
	int whoHasObject(int obj, int quality) override;
	int maxCarry(int npc) override;
	int objectWeight(int obj, int quantity) override;
	bool horsed(int npc) override;
	void mount(int npc) override;
	void addKarma(int n) override;
	void subtractKarma(int n) override;
	void sleep() override;
	void event(int n) override;
	void moveObjectTo(int obj, int actor) override;

private:
	bool load(Bytes &script) const;
	int rosterIndex(int actor) const;
	void advance();

	World &_world;
	TextWindow &_scroll;
	void printPage(const std::string &text);
	BorlandRandom &_rng;
	const GameClock &_clock;
	int _actor;
	int _portrait;
	std::unique_ptr<Conversation> _conv;
	Conversation::State _state = Conversation::NEED_KEY;
	std::string _typed;
	bool _coloured = false, _blue = false; // the colour of the prompt in use
	std::string _nameOfActor(int actor) const;
};

} // namespace Ultima6
} // namespace Ultima6

#endif
