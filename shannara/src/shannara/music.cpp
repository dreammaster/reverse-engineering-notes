// The room music. The original asks the Miles sound library for sequences; what the game itself decides is here: which tune a music entry stands for, and when one waits for another.
//
// _room_music_table (0xAE9FC, 68 x {word room; dword entry}) says which music entry a room plays; an entry is a 32-byte record of the table at 0xAED4C (49 records):
//     0 word id      6 dword list of tunes (dwords: low word = the tune, the 0-based index of the XMIDI file in SHAN001.MUS, high word = flags)     10 word number of tunes in the list
//    16 word flags (bit 4: start at once, fading out what plays)    22 word tunes not played yet in this round    24 dword the tune that plays (a pointer to its list element)
// A negative entry id is a rule instead (-98: the tune depends on the room and on what the player did).  0xAE9F4 holds the entry that plays, 0xAE9F8 the one that waits.
#include "shannara/game.h"

namespace Shannara {

namespace {
const uint32_t kRoomTable = 0xAE9FC;
const uint32_t kEntries = 0xAED4C;
const uint32_t kFlags = 0xCD8AC;     // _game_flags
const uint32_t kPlaying = 0xAE9F4, kWaiting = 0xAE9F8;
}

// sub_20190: the record of a music entry (`id` may be a rule), 0 if there is none.
uint32_t Game::musicRecord(int32_t id) {
	int32_t n = id;
	if (id < -98) {
		if (id == -99)
			n = (int32_t)rd32(kWaiting);
		else if (id == -100)
			return musicRecord((int32_t)rd32(kPlaying));
	} else if (id == -98) {
		int room = currentRoom();
		if (room == 0x283) {
			bool a6a = object_has_attr(0x6A, 5, 0) != 0, ac6 = object_has_attr(0xC6, 5, 0) != 0, a141 = object_has_attr(0x141, 5, 0) != 0;
			if (!a6a || (ac6 && !a141))
				n = 8;
			else if (a141)
				n = object_has_attr(0x1B4, 5, 0) ? 9 : 10;
			else
				n = 9;
		} else if (room == 0x1B4)
			n = bitset_test(kFlags, 0x76, 0) ? 0x22 : 0x21;
		else
			return 0;
	} else if (id == 0x14) {
		if (currentRoom() == 0xF3 && object_parent_is(6, 0xF3, 0))
			n = 0x11;
	} else if (id == 0x15)
		n = bitset_test(kFlags, 0x27, 0) ? 0x14 : 0x13;
	if (n <= 0 || n >= 0x33)
		return 0;
	for (int i = 0; i < 49; i++)
		if ((int16_t)rd16(kEntries + 32u * i) == n)
			return kEntries + 32u * i;
	return 0;
}

// play_music_entry?: starts music entry `eax` (0: ask which plays, -1: the playing one); `edx` forces it over what plays. A tune that is not forced waits for the one that plays.
uint32_t Game::play_music_entry_(uint32_t eax, uint32_t edx, uint32_t) {
	int32_t id = (int32_t)eax;
	wr32(kWaiting, 0);
	uint32_t cur = musicRecord((int32_t)rd32(kPlaying));
	if (id == 0)
		return cur ? (uint32_t)(int32_t)(int16_t)rd16(cur + 16) : 0;
	if (id == -1)
		id = (int32_t)rd32(kPlaying);
	uint32_t rec = musicRecord(id);
	if (!rec)
		return 0;
	if (edx || (rd16(rec + 16) & 0x10)) {          // fade out what plays (the original sleeps 1 s for it)
		if (music)
			music->fadeOut();
		if (cur) {
			wr16(cur + 16, (rd16(cur + 16) & 0xF1) | 1);
			wr32(kPlaying, 0);
		}
	}
	int32_t playing = (int32_t)rd32(kPlaying);
	if (id == 0 || id == playing) {
		if (!rd32(kWaiting))
			wr32(kWaiting, (uint32_t)id);
		return cur ? (uint32_t)(int32_t)(int16_t)rd16(cur + 16) : 0;
	}
	if (playing) {
		wr32(kWaiting, (uint32_t)id);
		return 0;
	}
	wr32(kPlaying, (uint32_t)id);
	uint32_t list = rd32(rec + 6), count = rd16(rec + 10);
	if (list)
		for (uint32_t i = 0; i < count; i++)
			wr16(list + 4 * i + 2, rd16(list + 4 * i + 2) & 0x10);
	uint32_t elem = rd32(rec + 2);
	if (!elem && list) {                            // sub_2031C: one of the tunes at random, each once per round
		uint32_t last = list + 4 * count - 4;
		int left = (int16_t)rd16(rec + 22);
		if (left < 1 || left > (int)count)
			left = (int)count;
		wr16(rec + 22, (uint32_t)(left - 1));
		_musicRand = _musicRand * 1103515245u + 12345u;
		uint32_t pick = list + 4u * ((_musicRand >> 8) % (uint32_t)left);
		uint32_t t = rd32(pick);
		wr32(pick, rd32(last));
		wr32(last, t);
		wr16(last + 2, 3);
		elem = last;
	}
	if (!elem) {
		wr32(kPlaying, 0);
		return 0;
	}
	wr8(elem + 2, rd8(elem + 2) | 2);
	wr32(rec + 24, elem);
	if (music && musicOn)
		music->play((int16_t)rd16(elem));
	return (uint32_t)(int32_t)(int16_t)rd16(rec + 16);
}

// set_room_music?: the room's music entry, if the table has one.
uint32_t Game::set_room_music_(uint32_t eax, uint32_t) {
	for (int i = 0; i < 68; i++) {
		uint32_t a = kRoomTable + 6u * i;
		if ((uint16_t)eax != rd16(a))
			continue;
		if (!rd32(a + 2))
			return eax;
		bool force = rd16(0xCD928) == 0x283 || currentRoom() == 0x283;
		return play_music_entry_(rd32(a + 2), force ? 1 : 0, 0);
	}
	return eax;
}

// options_dialog?: the original draws its own window with switches for music, sound and voice and a volume bar; here the same settings are a box of buttons.
uint32_t Game::options_dialog_(uint32_t) {
	const bool wasMusic = musicOn, wasSound = soundOn, wasVoice = voiceOn;
	const int wasVolume = musicVolume;
	bool keep = false;
	while (chooser) {
		std::vector<std::string> items;
		items.push_back(std::string("Music: ") + (musicOn ? "on" : "off"));
		items.push_back(std::string("Sound: ") + (soundOn ? "on" : "off"));
		items.push_back(std::string("Voice: ") + (voiceOn ? "on" : "off"));
		items.push_back("Music volume: " + std::to_string(musicVolume));
		items.push_back("Ok");
		items.push_back("Cancel");
		const int k = chooser("Music/Voice", items);
		if (k == 1)
			musicOn = !musicOn;
		else if (k == 2)
			soundOn = !soundOn;
		else if (k == 3)
			voiceOn = !voiceOn;
		else if (k == 4)
			musicVolume = musicVolume % 10 + 1;
		else {
			keep = k == 5;
			break;
		}
		if (music)
			music->setVolume(musicVolume);
	}
	if (!keep) {
		musicOn = wasMusic;
		soundOn = wasSound;
		voiceOn = wasVoice;
		musicVolume = wasVolume;
	}
	if (music)
		music->setVolume(musicVolume);
	if (!soundOn && wasSound && sound)
		sound->stopSound(-1);
	if (music && !musicOn) {
		music->stop();
		wr32(kPlaying, 0);
		wr32(kWaiting, 0);
	} else if (music && !wasMusic)
		set_room_music_((uint32_t)currentRoom(), 0);
	return 0;
}

void Game::musicTick() {
	if (!music || !musicOn)
		return;
	uint32_t cur = musicRecord((int32_t)rd32(kPlaying));
	if (cur && !music->playing()) {
		wr16(cur + 16, (rd16(cur + 16) & 0xF1) | 1);
		wr32(kPlaying, 0);
	}
	if (!rd32(kPlaying) && rd32(kWaiting) && rd32(kWaiting) != 0xFFFFFFFFu) {
		uint32_t w = rd32(kWaiting);
		wr32(kWaiting, 0);
		play_music_entry_(w, 0, 0);
	}
}

}
