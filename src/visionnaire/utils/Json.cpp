#include "utils/Json.h"

#include <cstdlib>
#include <cstring>

namespace Visionnaire {
namespace Shared {

namespace {

const int kMaxDepth = 64;

} // End of anonymous namespace

class JsonParser {
public:
	explicit JsonParser(const std::string &text) : _text(text) {
	}

	bool readValue(JsonValue &value, int depth) {
		if (depth > kMaxDepth)
			return false;

		skipSpace();

		if (_at >= _text.size())
			return false;

		const char c = _text[_at];

		if (c == '{')
			return readObject(value, depth);

		if (c == '[')
			return readArray(value, depth);

		if (c == '"') {
			value._type = JsonValue::Type::kString;
			return readString(value._string);
		}

		if (readWord("true")) {
			value._type = JsonValue::Type::kBool;
			value._number = 1.0;
			return true;
		}

		if (readWord("false")) {
			value._type = JsonValue::Type::kBool;
			return true;
		}

		if (readWord("null"))
			return true;

		return readNumber(value);
	}

	/** Whether nothing but space is left. */
	bool atEnd() {
		skipSpace();
		return _at >= _text.size();
	}

private:
	void skipSpace() {
		while (_at < _text.size() && std::strchr(" \t\r\n", _text[_at]) && _text[_at] != 0)
			_at++;
	}

	bool readChar(char c) {
		skipSpace();

		if (_at >= _text.size() || _text[_at] != c)
			return false;

		_at++;
		return true;
	}

	bool readWord(const char *word) {
		const size_t length = std::strlen(word);

		if (_text.compare(_at, length, word) != 0)
			return false;

		_at += length;
		return true;
	}

	bool readNumber(JsonValue &value) {
		const char *start = _text.c_str() + _at;
		char *end = nullptr;

		value._number = std::strtod(start, &end);

		if (end == start)
			return false;

		value._type = JsonValue::Type::kNumber;
		_at += end - start;
		return true;
	}

	bool readString(std::string &out) {
		if (!readChar('"'))
			return false;

		while (_at < _text.size()) {
			char c = _text[_at++];

			if (c == '"')
				return true;

			if (c != '\\') {
				out += c;
				continue;
			}

			if (_at >= _text.size())
				break;

			c = _text[_at++];

			switch (c) {
			case 'n':
				out += '\n';
				break;
			case 't':
				out += '\t';
				break;
			case 'r':
				out += '\r';
				break;
			case 'b':
				out += '\b';
				break;
			case 'f':
				out += '\f';
				break;
			case 'u': {
				if (_at + 4 > _text.size())
					return false;

				const unsigned long code = std::strtoul(_text.substr(_at, 4).c_str(), nullptr, 16);
				_at += 4;

				if (code < 0x80) {
					out += static_cast<char>(code);
				} else if (code < 0x800) {
					out += static_cast<char>(0xC0 | (code >> 6));
					out += static_cast<char>(0x80 | (code & 0x3F));
				} else {
					out += static_cast<char>(0xE0 | (code >> 12));
					out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
					out += static_cast<char>(0x80 | (code & 0x3F));
				}

				break;
			}
			default:
				out += c;
				break;
			}
		}

		return false;
	}

	bool readArray(JsonValue &value, int depth) {
		value._type = JsonValue::Type::kArray;
		readChar('[');

		if (readChar(']'))
			return true;

		do {
			value._items.emplace_back();

			if (!readValue(value._items.back(), depth + 1))
				return false;
		} while (readChar(','));

		return readChar(']');
	}

	bool readObject(JsonValue &value, int depth) {
		value._type = JsonValue::Type::kObject;
		readChar('{');

		if (readChar('}'))
			return true;

		do {
			std::string name;
			skipSpace();

			if (!readString(name) || !readChar(':') || !readValue(value._members[name], depth + 1))
				return false;
		} while (readChar(','));

		return readChar('}');
	}

	const std::string &_text;
	size_t _at = 0;
};

bool JsonValue::parse(const std::string &text, JsonValue &out) {
	JsonParser parser(text);

	out = JsonValue();
	return parser.readValue(out, 0) && parser.atEnd();
}

bool JsonValue::has(const char *name) const {
	return _members.find(name) != _members.end();
}

const JsonValue &JsonValue::operator[](const char *name) const {
	static const JsonValue kNone;
	auto member = _members.find(name);

	return member == _members.end() ? kNone : member->second;
}

double JsonValue::asNumber(double fallback) const {
	return (_type == Type::kNumber || _type == Type::kBool) ? _number : fallback;
}

} // End of namespace Shared
} // End of namespace Visionnaire
