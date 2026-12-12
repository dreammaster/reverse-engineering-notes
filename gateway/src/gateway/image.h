/* The memory image of the original program (see rt.h): the RTLink-flattened executable (rtlink_decode output) loaded the way IDA shows it - the
 * body after the MZ header at paragraph 0x1000 with the relocation table applied - so that every address of the disassembly is an index into g_mem.
 */
#ifndef GATEWAY_IMAGE_H
#define GATEWAY_IMAGE_H

#include "common/types.h"

namespace GW {

enum { kLoadParagraph = 0x1000 };

/** Loads a decoded exe into g_mem. False if the file is not a plausible MZ executable that fits. */
bool loadImage(const Common::Bytes &decodedExe);

/** Loads the image from the folder that gw_extract wrote (segments.txt and one file per segment: the data of the game, no code): the segments are put at their paragraphs.
 *  False if the manifest or a file is missing. */
bool loadImageFromFolder(const char *folder);

} // namespace GW

#endif
