#include "hoboken/game.h"

#include "hoboken/conversation.h"
#include "hoboken/scene.h"

#include <cstring>

namespace Hoboken {

// messages of the program that are not in the message files: "You can't go that way." (in the data segment) and the one for a command that
// repeats itself
static const uint16 kCannotGoOffset = 0x259E;
static const uint16 kRepeatedSegment = 0x3D41;

Game::Game(GameState &state, const GameText &text, LogicHost &host) : _host(host), _logic(state, text, *this), _turn(state, text, *this) {
}

int Game::objectHandler(int object, int phase) {
	return (uint16)_logic.handler(object, phase);
}

int Game::exitFunction(int function, int phase) {
	return (uint16)_logic.call_exit_function(function, phase);
}

int Game::specialVerb(int verb) {
	int32 r = verb == 0x12 ? sub_591E4(_logic) : verb == 0x1A ? sub_59952(_logic) : sub_5A21C(_logic);
	return (uint16)r;
}

int Game::defaultVerb(int verb) {
	if (verb < 0 || (unsigned)verb >= kVerbHandlersCount || !kVerbHandlers[verb])
		return 0;
	return (uint16)kVerbHandlers[verb](_logic);
}

void Game::cannotGo() {
	print(_logic.text(((uint32)kDataSegmentParagraph << 16) | kCannotGoOffset));
}

void Game::repeatedCommand() {
	print(_logic.text((uint32)kRepeatedSegment << 16));
}

// the new room's picture and music
void Game::roomEntered(int room) {
	Words picture, music;
	picture.add(0x40);
	music.add(room);
	_host.service("RoomItem_Draw", picture);
	_host.service("set_room_music", music);
}

void Game::advanceTime(int hours, int amount) {
	advance_time(_logic, (uint16)hours, (uint16)amount);
}

// the routines the logic calls that are the turn code's
int32 Game::service(const char *name, const Words &args) {
	if (!strcmp(name, "setup_pic_regions")) {
		_host.showPictures(roomPictures(_logic, args[0], args[1], (int16)args[2]));
		return 1;
	}
	if (!strcmp(name, "conversation_show")) {
		runConversation(_logic, args[0], args[1]);
		return 0;
	}
	if (!strcmp(name, "run_command"))
		return _turn.runCommand(args[0], args[1], args[2]);
	if (!strcmp(name, "go_to_room"))
		return _turn.goToRoom(args[0]);
	if (!strcmp(name, "move_direction"))
		return _turn.moveDirection(args[0], args[1]);
	if (!strcmp(name, "room_exit_mask"))
		return _turn.exitMask();
	if (!strcmp(name, "exec_word_handler"))
		return defaultVerb(args[0]);
	return _host.service(name, args);
}

} // namespace Hoboken
