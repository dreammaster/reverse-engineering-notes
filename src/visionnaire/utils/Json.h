// A reader of JSON text, for the settings of the audio busses (soundengine/audioBus.cpp). The original reads them with
// rapidjson; this is not a reconstruction of it. (In ScummVM it is Common::JSON.)
#pragma once

#include <map>
#include <string>
#include <vector>

namespace Visionnaire {
namespace Shared {

class JsonValue {
public:
	enum class Type {
		kNull,
		kBool,
		kNumber,
		kString,
		kArray,
		kObject
	};

	/** Reads `text` into `out`; false when it is not JSON. */
	static bool parse(const std::string &text, JsonValue &out);

	Type type() const {
		return _type;
	}
	bool isArray() const {
		return _type == Type::kArray;
	}
	bool isObject() const {
		return _type == Type::kObject;
	}

	/** The elements of an array (none for another kind of value). */
	const std::vector<JsonValue> &items() const {
		return _items;
	}
	/** Whether an object has the member. */
	bool has(const char *name) const;
	/** The member of an object, the null value when there is none. */
	const JsonValue &operator[](const char *name) const;

	/** The value as a number (a boolean is 0 or 1), `fallback` when it is neither. */
	double asNumber(double fallback = 0.0) const;
	float asFloat(float fallback = 0.0f) const {
		return static_cast<float>(asNumber(fallback));
	}
	int asInt(int fallback = 0) const {
		return static_cast<int>(asNumber(fallback));
	}
	bool asBool(bool fallback = false) const {
		return asNumber(fallback ? 1.0 : 0.0) != 0.0;
	}
	/** The value of a string, empty for another kind. */
	const std::string &asString() const {
		return _string;
	}

private:
	friend class JsonParser;

	Type _type = Type::kNull;
	double _number = 0.0;
	std::string _string;
	std::vector<JsonValue> _items;
	std::map<std::string, JsonValue> _members;
};

} // End of namespace Shared
} // End of namespace Visionnaire
