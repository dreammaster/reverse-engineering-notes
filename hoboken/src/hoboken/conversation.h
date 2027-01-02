// Conversations: single lines and menus of things to say, chained by what follows each.
// The dialogue half of the original's conversation_show; the drawing is the front end's.

#ifndef HOBOKEN_CONVERSATION_H
#define HOBOKEN_CONVERSATION_H

namespace Hoboken {

class Logic;

/**
 * Holds a conversation from a line or menu (ids from 0x8000 are menus) until it ends,
 * against a picture. The host shows the lines and asks the player to choose.
 */
void runConversation(Logic &logic, int start, int picture);

} // namespace Hoboken

#endif
