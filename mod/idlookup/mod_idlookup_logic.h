/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace Mod::IdLookup::Logic {

inline constexpr auto kMinIdLength = 5;
inline constexpr auto kMaxIdLength = 11;

struct IdSpan {
	int offset = 0;
	int length = 0;
	std::uint64_t id = 0;

	friend bool operator==(const IdSpan &, const IdSpan &) = default;
};

[[nodiscard]] std::vector<IdSpan> FindUserIdSpans(std::u16string_view text);

} // namespace Mod::IdLookup::Logic
