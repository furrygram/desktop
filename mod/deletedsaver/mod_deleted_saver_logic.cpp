/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/deletedsaver/mod_deleted_saver_logic.h"

#include <charconv>
#include <cmath>
#include <cstdlib>
#include <map>
#include <sstream>
#include <utility>

namespace Mod::DeletedSaver::Logic {
namespace {

constexpr auto kSources = std::array{
	Source::Private,
	Source::Bots,
	Source::Groups,
	Source::Channels,
};

constexpr auto kFileTypes = std::array{
	FileType::Photos,
	FileType::Videos,
	FileType::Voice,
	FileType::Gif,
	FileType::Files,
	FileType::Audio,
	FileType::Stickers,
};

struct JsonValue {
	enum class Type {
		Null,
		Bool,
		Number,
		String,
		Array,
		Object,
	};

	Type type = Type::Null;
	bool boolean = false;
	double number = 0.;
	std::string string;
	std::vector<JsonValue> array;
	std::map<std::string, JsonValue, std::less<>> object;

	[[nodiscard]] const JsonValue *find(std::string_view key) const {
		if (type != Type::Object) {
			return nullptr;
		}
		const auto i = object.find(key);
		return (i == object.end()) ? nullptr : &i->second;
	}
};

class JsonParser {
public:
	explicit JsonParser(std::string_view text)
	: _text(text) {
	}

	[[nodiscard]] std::optional<JsonValue> parse() {
		skipSpaces();
		auto result = parseValue(0);
		skipSpaces();
		if (!result || _position != _text.size()) {
			return std::nullopt;
		}
		return result;
	}

private:
	[[nodiscard]] std::optional<JsonValue> parseValue(int depth) {
		if (depth > 64) {
			return std::nullopt;
		}
		skipSpaces();
		if (_position >= _text.size()) {
			return std::nullopt;
		}
		const auto ch = _text[_position];
		if (ch == '{') {
			return parseObject(depth + 1);
		} else if (ch == '[') {
			return parseArray(depth + 1);
		} else if (ch == '"') {
			auto string = parseString();
			if (!string) {
				return std::nullopt;
			}
			auto result = JsonValue();
			result.type = JsonValue::Type::String;
			result.string = std::move(*string);
			return result;
		} else if (ch == 't') {
			return parseLiteral("true", true);
		} else if (ch == 'f') {
			return parseLiteral("false", false);
		} else if (ch == 'n') {
			return parseNull();
		} else if (ch == '-' || (ch >= '0' && ch <= '9')) {
			return parseNumber();
		}
		return std::nullopt;
	}

	[[nodiscard]] std::optional<JsonValue> parseLiteral(
			std::string_view literal,
			bool value) {
		if (_text.substr(_position, literal.size()) != literal) {
			return std::nullopt;
		}
		_position += literal.size();
		auto result = JsonValue();
		result.type = JsonValue::Type::Bool;
		result.boolean = value;
		return result;
	}

	[[nodiscard]] std::optional<JsonValue> parseNull() {
		if (_text.substr(_position, 4) != "null") {
			return std::nullopt;
		}
		_position += 4;
		return JsonValue();
	}

	[[nodiscard]] std::optional<JsonValue> parseNumber() {
		const auto start = _position;
		if (_text[_position] == '-') {
			++_position;
		}
		if (_position >= _text.size()) {
			return std::nullopt;
		}
		if (_text[_position] == '0') {
			++_position;
		} else if (_text[_position] >= '1' && _text[_position] <= '9') {
			while (_position < _text.size()
				&& _text[_position] >= '0'
				&& _text[_position] <= '9') {
				++_position;
			}
		} else {
			return std::nullopt;
		}
		if (_position < _text.size() && _text[_position] == '.') {
			++_position;
			if (_position >= _text.size()
				|| _text[_position] < '0'
				|| _text[_position] > '9') {
				return std::nullopt;
			}
			while (_position < _text.size()
				&& _text[_position] >= '0'
				&& _text[_position] <= '9') {
				++_position;
			}
		}
		if (_position < _text.size()
			&& (_text[_position] == 'e' || _text[_position] == 'E')) {
			++_position;
			if (_position < _text.size()
				&& (_text[_position] == '+' || _text[_position] == '-')) {
				++_position;
			}
			if (_position >= _text.size()
				|| _text[_position] < '0'
				|| _text[_position] > '9') {
				return std::nullopt;
			}
			while (_position < _text.size()
				&& _text[_position] >= '0'
				&& _text[_position] <= '9') {
				++_position;
			}
		}
		const auto part = std::string(_text.substr(start, _position - start));
		char *end = nullptr;
		const auto value = std::strtod(part.c_str(), &end);
		if (!end || end != part.c_str() + part.size() || !std::isfinite(value)) {
			return std::nullopt;
		}
		auto result = JsonValue();
		result.type = JsonValue::Type::Number;
		result.number = value;
		return result;
	}

	[[nodiscard]] std::optional<std::string> parseString() {
		if (_position >= _text.size() || _text[_position] != '"') {
			return std::nullopt;
		}
		++_position;
		auto result = std::string();
		while (_position < _text.size()) {
			const auto ch = _text[_position++];
			if (ch == '"') {
				return result;
			}
			if (static_cast<unsigned char>(ch) < 0x20) {
				return std::nullopt;
			}
			if (ch != '\\') {
				result.push_back(ch);
				continue;
			}
			if (_position >= _text.size()) {
				return std::nullopt;
			}
			const auto escaped = _text[_position++];
			switch (escaped) {
			case '"': result.push_back('"'); break;
			case '\\': result.push_back('\\'); break;
			case '/': result.push_back('/'); break;
			case 'b': result.push_back('\b'); break;
			case 'f': result.push_back('\f'); break;
			case 'n': result.push_back('\n'); break;
			case 'r': result.push_back('\r'); break;
			case 't': result.push_back('\t'); break;
			case 'u': {
				if (_position + 4 > _text.size()) {
					return std::nullopt;
				}
				auto code = unsigned();
				for (auto i = 0; i != 4; ++i) {
					const auto hex = _text[_position++];
					code <<= 4;
					if (hex >= '0' && hex <= '9') {
						code |= unsigned(hex - '0');
					} else if (hex >= 'a' && hex <= 'f') {
						code |= unsigned(hex - 'a' + 10);
					} else if (hex >= 'A' && hex <= 'F') {
						code |= unsigned(hex - 'A' + 10);
					} else {
						return std::nullopt;
					}
				}
				if (code < 0x80) {
					result.push_back(char(code));
				} else if (code < 0x800) {
					result.push_back(char(0xC0 | (code >> 6)));
					result.push_back(char(0x80 | (code & 0x3F)));
				} else {
					result.push_back(char(0xE0 | (code >> 12)));
					result.push_back(char(0x80 | ((code >> 6) & 0x3F)));
					result.push_back(char(0x80 | (code & 0x3F)));
				}
				break;
			}
			default:
				return std::nullopt;
			}
		}
		return std::nullopt;
	}

	[[nodiscard]] std::optional<JsonValue> parseArray(int depth) {
		++_position;
		auto result = JsonValue();
		result.type = JsonValue::Type::Array;
		skipSpaces();
		if (_position < _text.size() && _text[_position] == ']') {
			++_position;
			return result;
		}
		while (_position < _text.size()) {
			auto value = parseValue(depth);
			if (!value) {
				return std::nullopt;
			}
			result.array.push_back(std::move(*value));
			skipSpaces();
			if (_position >= _text.size()) {
				return std::nullopt;
			}
			if (_text[_position] == ']') {
				++_position;
				return result;
			}
			if (_text[_position] != ',') {
				return std::nullopt;
			}
			++_position;
		}
		return std::nullopt;
	}

	[[nodiscard]] std::optional<JsonValue> parseObject(int depth) {
		++_position;
		auto result = JsonValue();
		result.type = JsonValue::Type::Object;
		skipSpaces();
		if (_position < _text.size() && _text[_position] == '}') {
			++_position;
			return result;
		}
		while (_position < _text.size()) {
			skipSpaces();
			auto key = parseString();
			if (!key) {
				return std::nullopt;
			}
			skipSpaces();
			if (_position >= _text.size() || _text[_position] != ':') {
				return std::nullopt;
			}
			++_position;
			auto value = parseValue(depth);
			if (!value) {
				return std::nullopt;
			}
			result.object.insert_or_assign(std::move(*key), std::move(*value));
			skipSpaces();
			if (_position >= _text.size()) {
				return std::nullopt;
			}
			if (_text[_position] == '}') {
				++_position;
				return result;
			}
			if (_text[_position] != ',') {
				return std::nullopt;
			}
			++_position;
		}
		return std::nullopt;
	}

	void skipSpaces() {
		while (_position < _text.size()) {
			const auto ch = _text[_position];
			if (ch != ' ' && ch != '\t' && ch != '\n' && ch != '\r') {
				break;
			}
			++_position;
		}
	}

	std::string_view _text;
	std::size_t _position = 0;
};

[[nodiscard]] std::optional<std::uint64_t> ParseUnsigned(std::string_view value) {
	if (value.empty()) {
		return std::nullopt;
	}
	auto result = std::uint64_t();
	const auto end = value.data() + value.size();
	const auto parsed = std::from_chars(value.data(), end, result);
	if (parsed.ec != std::errc() || parsed.ptr != end) {
		return std::nullopt;
	}
	return result;
}

[[nodiscard]] std::optional<PeerKey> ParsePeerKey(std::string_view text) {
	const auto separator = text.find(':');
	if (separator == std::string_view::npos) {
		return std::nullopt;
	}
	const auto account = ParseUnsigned(text.substr(0, separator));
	const auto peer = ParseUnsigned(text.substr(separator + 1));
	if (!account || !peer) {
		return std::nullopt;
	}
	return PeerKey{ *account, *peer };
}

[[nodiscard]] std::string PeerKeyText(PeerKey key) {
	return std::to_string(key.accountId) + ':' + std::to_string(key.peerId);
}

void WriteStringArray(
		std::ostringstream &out,
		const std::set<PeerKey> &values) {
	out << '[';
	auto first = true;
	for (const auto &key : values) {
		if (!first) {
			out << ',';
		}
		first = false;
		out << '"' << PeerKeyText(key) << '"';
	}
	out << ']';
}

void ReadStringArray(
		const JsonValue *value,
		std::set<PeerKey> &target) {
	if (!value || value->type != JsonValue::Type::Array) {
		return;
	}
	for (const auto &item : value->array) {
		if (item.type != JsonValue::Type::String) {
			continue;
		}
		if (const auto key = ParsePeerKey(item.string)) {
			target.insert(*key);
		}
	}
}

void DecodeRule(const JsonValue *value, Rule &rule) {
	if (!value || value->type != JsonValue::Type::Object) {
		return;
	}
	if (const auto enabled = value->find("enabled")) {
		if (enabled->type == JsonValue::Type::Bool) {
			rule.enabled = enabled->boolean;
		}
	}
	if (const auto mode = value->find("mode")) {
		if (mode->type == JsonValue::Type::String) {
			if (mode->string == "none") {
				rule.mode = SourceMode::None;
			} else if (mode->string == "all") {
				rule.mode = SourceMode::All;
			}
		}
	}
	if (const auto types = value->find("types")) {
		if (types->type == JsonValue::Type::Object) {
			for (const auto type : kFileTypes) {
				if (const auto item = types->find(FileTypeKey(type))) {
					if (item->type == JsonValue::Type::Bool) {
						rule.types[FileTypeIndex(type)] = item->boolean;
					}
				}
			}
		}
	}
	ReadStringArray(value->find("exclude"), rule.excluded);
	ReadStringArray(value->find("include"), rule.included);
	for (const auto &key : rule.excluded) {
		rule.included.erase(key);
	}
}

} // namespace

Rules DefaultRules() {
	return Rules();
}

Rule &RuleFor(Rules &rules, Source source) {
	return rules.sources[SourceIndex(source)];
}

const Rule &RuleFor(const Rules &rules, Source source) {
	return rules.sources[SourceIndex(source)];
}

std::optional<FileType> FileTypeFor(MessageHistory::Logic::MediaKind kind) {
	using MediaKind = MessageHistory::Logic::MediaKind;
	switch (kind) {
	case MediaKind::Photo:
		return FileType::Photos;
	case MediaKind::Video:
		return FileType::Videos;
	case MediaKind::Voice:
	case MediaKind::VideoMessage:
		return FileType::Voice;
	case MediaKind::Gif:
		return FileType::Gif;
	case MediaKind::File:
		return FileType::Files;
	case MediaKind::Audio:
		return FileType::Audio;
	case MediaKind::Sticker:
		return FileType::Stickers;
	case MediaKind::None:
	case MediaKind::Poll:
	case MediaKind::Location:
	case MediaKind::Contact:
	case MediaKind::WebPage:
	case MediaKind::Other:
		return std::nullopt;
	}
	return std::nullopt;
}

void SaveExceptions(
		Rules &rules,
		Source source,
		SourceMode listFor,
		std::vector<PeerKey> peers) {
	auto &rule = RuleFor(rules, source);
	auto selected = std::set<PeerKey>(peers.begin(), peers.end());
	if (listFor == SourceMode::All) {
		rule.excluded = std::move(selected);
		for (const auto &key : rule.excluded) {
			rule.included.erase(key);
		}
	} else {
		rule.included = std::move(selected);
		for (const auto &key : rule.included) {
			rule.excluded.erase(key);
		}
	}
}

void RemoveException(
		Rules &rules,
		Source source,
		SourceMode listFor,
		PeerKey peer) {
	auto &rule = RuleFor(rules, source);
	if (listFor == SourceMode::All) {
		rule.excluded.erase(peer);
	} else {
		rule.included.erase(peer);
	}
}

bool ShouldSave(
		const Rules &rules,
		Source source,
		PeerKey peer,
		FileType type) {
	const auto &rule = RuleFor(rules, source);
	if (!rule.enabled || !rule.types[FileTypeIndex(type)]) {
		return false;
	}
	if (rule.mode == SourceMode::All) {
		return !rule.excluded.contains(peer);
	}
	return rule.included.contains(peer);
}

const char *SourceKey(Source source) {
	switch (source) {
	case Source::Private: return "private";
	case Source::Bots: return "bots";
	case Source::Groups: return "groups";
	case Source::Channels: return "channels";
	}
	return "private";
}

const char *FileTypeKey(FileType type) {
	switch (type) {
	case FileType::Photos: return "photos";
	case FileType::Videos: return "videos";
	case FileType::Voice: return "voice";
	case FileType::Gif: return "gif";
	case FileType::Files: return "files";
	case FileType::Audio: return "audio";
	case FileType::Stickers: return "stickers";
	}
	return "photos";
}

std::string Encode(const Rules &rules) {
	auto out = std::ostringstream();
	out << "{\"version\":1,\"sources\":{";
	auto firstSource = true;
	for (const auto source : kSources) {
		if (!firstSource) {
			out << ',';
		}
		firstSource = false;
		const auto &rule = RuleFor(rules, source);
		out << '"' << SourceKey(source) << "\":{";
		out << "\"enabled\":" << (rule.enabled ? "true" : "false");
		out << ",\"types\":{";
		auto firstType = true;
		for (const auto type : kFileTypes) {
			if (!firstType) {
				out << ',';
			}
			firstType = false;
			out << '"' << FileTypeKey(type) << "\":"
				<< (rule.types[FileTypeIndex(type)] ? "true" : "false");
		}
		out << "},\"mode\":\""
			<< (rule.mode == SourceMode::All ? "all" : "none")
			<< "\",\"exclude\":";
		WriteStringArray(out, rule.excluded);
		out << ",\"include\":";
		WriteStringArray(out, rule.included);
		out << '}';
	}
	out << "}}";
	return out.str();
}

Rules Decode(std::string_view json) {
	auto result = DefaultRules();
	const auto root = JsonParser(json).parse();
	if (!root || root->type != JsonValue::Type::Object) {
		return result;
	}
	if (const auto version = root->find("version")) {
		if (version->type != JsonValue::Type::Number
			|| version->number != 1.) {
			return result;
		}
	}
	const auto sources = root->find("sources");
	if (!sources || sources->type != JsonValue::Type::Object) {
		return result;
	}
	for (const auto source : kSources) {
		DecodeRule(sources->find(SourceKey(source)), RuleFor(result, source));
	}
	return result;
}

} // namespace Mod::DeletedSaver::Logic
