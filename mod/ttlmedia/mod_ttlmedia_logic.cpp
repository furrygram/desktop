/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/ttlmedia/mod_ttlmedia_logic.h"

#include <cctype>
#include <string>

namespace Mod::TtlMedia::Logic {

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

bool KeepUnreadOnMarkRead(
		bool incomingUnreadMedia,
		bool hasTtl) {
	return incomingUnreadMedia && hasTtl;
}

bool CanBurn(
		bool hasMedia,
		bool hasTtl,
		bool outgoing,
		bool unreadMedia) {
	return hasMedia && hasTtl && !outgoing && unreadMedia;
}

} // namespace Mod::TtlMedia::Logic
