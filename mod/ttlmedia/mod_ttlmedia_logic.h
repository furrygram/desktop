/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include <string_view>

namespace Mod::TtlMedia::Logic {

enum class Language {
	English,
	Russian,
};

[[nodiscard]] Language ResolveLanguage(std::string_view languageId);
[[nodiscard]] bool KeepUnreadOnMarkRead(
	bool incomingUnreadMedia,
	bool hasTtl);
[[nodiscard]] bool CanBurn(
	bool hasMedia,
	bool hasTtl,
	bool outgoing,
	bool unreadMedia);

} // namespace Mod::TtlMedia::Logic
