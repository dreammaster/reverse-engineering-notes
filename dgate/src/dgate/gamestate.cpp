#include "dgate/gamestate.h"

namespace DGate {

int ObjectRecord::size(int type) {
	static const byte kSizes[5] = {29, 42, 48, 24, 49};
	return type >= 1 && type <= 5 ? kSizes[type - 1] : 0;
}

static const byte *readField(const Tables::SavedField &f, SavedVars &vars, const byte *p) {
	byte *member = (byte *)&vars + f.offset;
	for (int i = 0; i < f.count; i++, member += f.size, p += f.size) {
		if (f.size == 1) {
			*member = *p;
		} else if (f.size == 2) {
			const int16 v = (int16)(p[0] | p[1] << 8);
			memcpy(member, &v, 2);
		} else {
			const int32 v = (int32)(p[0] | p[1] << 8 | p[2] << 16 | (uint32)p[3] << 24);
			memcpy(member, &v, 4);
		}
	}
	return p;
}

static void append(Common::Bytes &out, uint32 v, int size) {
	for (int i = 0; i < size; i++)
		out.push_back((byte)(v >> 8 * i));
}

static void writeField(const Tables::SavedField &f, const SavedVars &vars, Common::Bytes &out) {
	const byte *member = (const byte *)&vars + f.offset;
	for (int i = 0; i < f.count; i++, member += f.size) {
		if (f.size == 1) {
			out.push_back(*member);
		} else if (f.size == 2) {
			int16 v;
			memcpy(&v, member, 2);
			append(out, (uint16)v, 2);
		} else {
			int32 v;
			memcpy(&v, member, 4);
			append(out, (uint32)v, 4);
		}
	}
}

void GameState::reset() {
	memset(_title, 0, sizeof(_title));
	memset(objects, 0, sizeof(objects));
	const byte *p = Tables::kObjectRecords;
	for (int i = 0; i < Tables::kObjectCount; i++) {
		const int size = ObjectRecord::size(Tables::kObjectTypes[i]);
		objects[i].type = Tables::kObjectTypes[i];
		memcpy(objects[i].raw, p, size);
		p += size;
	}
	memset(&vars, 0, sizeof(vars));
	p = Tables::kSavedValues;
	for (int i = 0; i < Tables::kSavedFieldCount; i++)
		p = readField(Tables::kSavedFields[i], vars, p);
	eventCount = 0;
	memset(events, 0, sizeof(events));
}

bool GameState::load(const Common::Bytes &file) {
	if (file.size() != kSaveSize)
		return false;
	const byte *p = &file[0];
	memcpy(_title, p, kTitleSize);
	p += kTitleSize;
	for (int i = 0; i < Tables::kObjectCount; i++) {
		const int size = ObjectRecord::size(objects[i].type);
		memcpy(objects[i].raw, p, size);
		p += size;
	}
	for (int i = 0; i < Tables::kSavedFieldCount; i++)
		p = readField(Tables::kSavedFields[i], vars, p);
	eventCount = (int32)(p[0] | p[1] << 8 | p[2] << 16 | (uint32)p[3] << 24);
	p += 4;
	for (int i = 0; i < kMaxEvents; i++, p += 3) {
		events[i].id = p[0];
		events[i].turns = (int16)(p[1] | p[2] << 8);
	}
	return true;
}

Common::Bytes GameState::save() const {
	Common::Bytes out(_title, _title + kTitleSize);
	out.reserve(kSaveSize);
	for (int i = 0; i < Tables::kObjectCount; i++)
		out.insert(out.end(), objects[i].raw, objects[i].raw + ObjectRecord::size(objects[i].type));
	for (int i = 0; i < Tables::kSavedFieldCount; i++)
		writeField(Tables::kSavedFields[i], vars, out);
	append(out, (uint32)eventCount, 4);
	for (int i = 0; i < kMaxEvents; i++) {
		out.push_back(events[i].id);
		append(out, (uint16)events[i].turns, 2);
	}
	return out;
}

std::string GameState::title() const {
	size_t n = 0;
	while (n < kTitleSize && _title[n])
		n++;
	return std::string((const char *)_title, n);
}

void GameState::setTitle(const std::string &text) {
	memset(_title, 0, sizeof(_title));
	memcpy(_title, text.data(), text.size() < kTitleSize ? text.size() : kTitleSize - 1);
}

bool GameState::eventPending(int id) const {
	for (int i = 0; i < eventCount && i < kMaxEvents; i++)
		if (events[i].id == id)
			return true;
	return false;
}

bool setSavedVar(SavedVars &v, const std::string &name, int index, int value) {
	for (int i = 0; i < Tables::kSavedFieldCount; i++) {
		const Tables::SavedField &f = Tables::kSavedFields[i];
		if (name != f.name)
			continue;
		byte *p = (byte *)&v + f.offset + index * f.size;
		if (f.size == 1)
			*p = (byte)value;
		else if (f.size == 2)
			*(int16 *)p = (int16)value;
		else
			*(int32 *)p = value;
		return true;
	}
	return false;
}

} // namespace DGate
