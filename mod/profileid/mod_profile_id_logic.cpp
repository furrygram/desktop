/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/profileid/mod_profile_id_logic.h"

#include <cctype>

namespace Mod::ProfileId::Logic {
namespace {

constexpr auto kChannelBase = std::uint64_t(1000000000000ULL);

} // namespace

Language ResolveLanguage(std::string_view languageId) {
	auto normalized = std::string();
	normalized.reserve(languageId.size());
	for (const auto ch : languageId) {
		normalized.push_back(static_cast<char>(
			std::tolower(static_cast<unsigned char>(ch))));
	}
	if (normalized == "ru"
		|| normalized.starts_with("ru-")
		|| normalized.starts_with("ru_")) {
		return Language::Russian;
	}
	return Language::English;
}

bool ShowsApi(Mode mode, ApiMode api) {
	return (api == ApiMode::Telegram)
		? (mode == Mode::Telegram || mode == Mode::Both)
		: (mode == Mode::Bot || mode == Mode::Both);
}

std::string FormatPeerId(PeerType type, std::uint64_t bareId, ApiMode mode) {
	if (!bareId) {
		return {};
	}
	if (mode == ApiMode::Telegram) {
		return std::to_string(bareId);
	}
	switch (type) {
	case PeerType::User:
		return std::to_string(bareId);
	case PeerType::Chat:
		return "-" + std::to_string(bareId);
	case PeerType::Channel:
		return "-" + std::to_string(kChannelBase + bareId);
	}
	return {};
}

std::string DisplayPeerId(
		const State &state,
		PeerType type,
		std::uint64_t bareId,
		ApiMode mode) {
	return (state.enabled && ShowsApi(state.mode, mode))
		? FormatPeerId(type, bareId, mode)
		: std::string();
}

} // namespace Mod::ProfileId::Logic
