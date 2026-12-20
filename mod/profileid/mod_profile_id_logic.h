/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace Mod::ProfileId::Logic {

enum class Language {
	English,
	Russian,
};

enum class ApiMode {
	Telegram,
	Bot,
};

enum class PeerType {
	User,
	Chat,
	Channel,
};

struct State {
	bool enabled = false;
	bool showTelegram = true;
	bool showBot = true;

	friend bool operator==(const State &, const State &) = default;
};

[[nodiscard]] Language ResolveLanguage(std::string_view languageId);
[[nodiscard]] std::string FormatPeerId(
	PeerType type,
	std::uint64_t bareId,
	ApiMode mode);
[[nodiscard]] bool ShouldShow(const State &state, ApiMode mode);
[[nodiscard]] std::string DisplayPeerId(
	const State &state,
	PeerType type,
	std::uint64_t bareId,
	ApiMode mode);
[[nodiscard]] int SelectedCount(const State &state);

} // namespace Mod::ProfileId::Logic
