#pragma once
// The game's drawing into EGA planes: tiles, the title and location pictures and their animation, the map scrolls.
// The mouse cursor routines these call (10EBE / 10EFA) are still the original ones.
#include "wasteland1/machine.h"

namespace wl {

void convertTiles(Machine &m);                        // 10088: the loaded tile set from packed pixels to planes
void drawTitlePicture(Machine &m);                    // 10F12
void drawLocationPicture(Machine &m, uint16_t from);  // 10A1A: ds:from, 96 x 84 packed pixels
void setupAnimation(Machine &m, uint8_t picture);     // 10A7A: unpacks the animation lists of a location picture
void animateLocation(Machine &m);                     // 10B11: one step, at most once per timer tick
void drawTile(Machine &m, uint8_t tile);              // 10156: map tile at ds:4685 (column), ds:4686 (line)
void drawSprite(Machine &m, uint8_t sprite, uint8_t background);   // 1029B: a sprite over a tile
void swapTiles(Machine &m, uint8_t a, uint8_t b);      // 10C5A: a map action exchanges two tile images
void scrollMapLeft(Machine &m);                       // 108A3
void scrollMapRight(Machine &m);                      // 108FF
void scrollMapUp(Machine &m);                         // 1095D
void scrollMapDown(Machine &m);                       // 109BC

} // namespace wl
