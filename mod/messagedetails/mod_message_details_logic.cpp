/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/messagedetails/mod_message_details_logic.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <iomanip>
#include <sstream>
#include <string>

namespace Mod::MessageDetails::Logic {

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

std::string FormatBytes(std::uint64_t bytes) {
	static constexpr auto kUnits = std::array<const char*, 5>{
		"B", "KB", "MB", "GB", "TB",
	};
	if (bytes < 1024) {
		return std::to_string(bytes) + " B";
	}
	auto value = double(bytes);
	auto unit = 0;
	while (value >= 1024. && unit + 1 < int(kUnits.size())) {
		value /= 1024.;
		++unit;
	}
	auto stream = std::ostringstream();
	stream << std::fixed << std::setprecision(1)
		<< value << ' ' << kUnits[unit];
	return stream.str();
}

std::string FormatDuration(std::int64_t seconds) {
	seconds = std::max<std::int64_t>(seconds, 0);
	const auto hours = seconds / 3600;
	const auto minutes = (seconds % 3600) / 60;
	const auto rest = seconds % 60;
	const auto two = [](std::int64_t value) {
		auto stream = std::ostringstream();
		stream << std::setw(2) << std::setfill('0') << value;
		return stream.str();
	};
	if (hours > 0) {
		return std::to_string(hours) + ':' + two(minutes) + ':' + two(rest);
	}
	return std::to_string(minutes) + ':' + two(rest);
}

std::string TruncateText(
		std::string_view text,
		std::size_t limit,
		std::string_view ellipsis) {
	if (text.size() <= limit) {
		return std::string(text);
	}
	if (limit == 0) {
		return {};
	}
	auto result = std::string(text.substr(0, limit));
	if (ellipsis.size() <= limit) {
		result.replace(limit - ellipsis.size(), ellipsis.size(), ellipsis);
	}
	return result;
}

} // namespace Mod::MessageDetails::Logic
