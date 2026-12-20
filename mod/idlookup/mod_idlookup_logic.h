/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include <cstdint>
#include <string>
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
[[nodiscard]] std::string ApiUserUrl(std::string_view baseUrl, std::uint64_t id);
[[nodiscard]] bool ResolvedUserMatches(
	std::uint64_t requestedId,
	std::uint64_t resolvedId);

} // namespace Mod::IdLookup::Logic
