/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace Mod::MessageDetails::Logic {

enum class Language {
	English,
	Russian,
};

[[nodiscard]] Language ResolveLanguage(std::string_view languageId);
[[nodiscard]] std::string FormatBytes(std::uint64_t bytes);
[[nodiscard]] std::string FormatDuration(std::int64_t seconds);
[[nodiscard]] std::string TruncateText(
	std::string_view text,
	std::size_t limit,
	std::string_view ellipsis = "...");

} // namespace Mod::MessageDetails::Logic
