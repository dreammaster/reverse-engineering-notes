#pragma once
// The game's use of GAME1 / GAME2: which block is read or written, its checksum and encryption, saving and loading.
// The DOS file calls underneath (open, seek, read, write, the disk prompts) are still the original routines.
#include "wasteland1/machine.h"

namespace wl {

// 119DB: reads the 4 byte "msq" block header; false when it is not the wanted disk's (hard disk installs skip the test)
bool readBlockHeader(Machine &m);
// 11AA3: reads an encrypted block (2 byte checksum, then `count` bytes) to `buffer`; false when the checksum is wrong
bool readEncrypted(Machine &m, uint16_t buffer, uint16_t count);
// 11A10: writes `count` bytes at `buffer` as checksum + encrypted data; the buffer is left as it was
void writeEncrypted(Machine &m, uint16_t buffer, uint16_t count);
// 11A59: decrypts the location block read at ds:0 and checks its checksum
bool decryptLocation(Machine &m);

void saveGame(Machine &m);               // 18801: the savegame block of the current disk
void loadSavegame(Machine &m);           // 18744: the newer of the two savegame blocks
void saveLocation(Machine &m);           // 183B1: saves the game and writes the current location back
void saveShopStock(Machine &m);          // 18654: writes back the stock of the shop
void loadItemDetails(Machine &m);        // 185E6: the item table of the current map section
void loadLocation(Machine &m);           // 1841F: the data of location ds:4655

} // namespace wl
