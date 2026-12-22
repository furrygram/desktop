/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "mod/msghistory/mod_msg_history_logic.h"

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace Mod::DeletedSaver::Logic {

inline constexpr std::size_t kSourceCount = 4;
inline constexpr std::size_t kFileTypeCount = 7;

enum class Source : std::uint8_t {
	Private = 0,
	Bots,
	Groups,
	Channels,
};

enum class FileType : std::uint8_t {
	Photos = 0,
	Videos,
	Voice,
	Gif,
	Files,
	Audio,
	Stickers,
};

enum class SourceMode : std::uint8_t {
	All = 0,
	None,
};

struct PeerKey {
	std::uint64_t accountId = 0;
	std::uint64_t peerId = 0;

	friend bool operator==(const PeerKey &, const PeerKey &) = default;
	friend auto operator<=>(const PeerKey &, const PeerKey &) = default;
};

[[nodiscard]] constexpr std::size_t SourceIndex(Source source) {
	return static_cast<std::size_t>(source);
}

[[nodiscard]] constexpr std::size_t FileTypeIndex(FileType type) {
	return static_cast<std::size_t>(type);
}

struct Rule {
	bool enabled = true;
	std::array<bool, kFileTypeCount> types = {
		true,
		true,
		true,
		true,
		true,
		true,
		true,
	};
	SourceMode mode = SourceMode::All;
	std::set<PeerKey> excluded;
	std::set<PeerKey> included;
};

struct Rules {
	std::array<Rule, kSourceCount> sources{};
};

[[nodiscard]] Rules DefaultRules();
[[nodiscard]] Rule &RuleFor(Rules &rules, Source source);
[[nodiscard]] const Rule &RuleFor(const Rules &rules, Source source);
[[nodiscard]] std::optional<FileType> FileTypeFor(
	MessageHistory::Logic::MediaKind kind);
void SaveExceptions(
	Rules &rules,
	Source source,
	SourceMode listFor,
	std::vector<PeerKey> peers);
void RemoveException(
	Rules &rules,
	Source source,
	SourceMode listFor,
	PeerKey peer);
[[nodiscard]] bool ShouldSave(
	const Rules &rules,
	Source source,
	PeerKey peer,
	FileType type);

[[nodiscard]] const char *SourceKey(Source source);
[[nodiscard]] const char *FileTypeKey(FileType type);
[[nodiscard]] std::string Encode(const Rules &rules);
[[nodiscard]] Rules Decode(std::string_view json);

} // namespace Mod::DeletedSaver::Logic
